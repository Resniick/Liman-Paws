#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Algo/AnyOf.h"
#include "AssetCompilingManager.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

/**
 * What looks solid has to be solid, and the other way round: a cat jumps onto what the player sees, and stands on what the
 * game bumps into. Compares the two for every piece of the town.
 */
namespace LimanSolid
{
	constexpr float Walkable = 0.64f;
	constexpr float Room = 26.f;     // cm above a place that a cat needs to stand there
	constexpr float Off = 3.f;       // cm that paws may be above or below what one sees
	constexpr float Narrowest = 6.f; // cm: anything narrower is a rope, a wire or a rim, not a place to stand
	constexpr float CatWide = 12.f;  // cm: too little room to get in
	constexpr float Highest = 420.f; // cm: no cat gets further up the houses and trees

	/** Hangs, grows or blows about, or is too small to stand on. */
	const TSet<FString> Soft = { TEXT("SM_Garland"), TEXT("SM_Lights"), TEXT("SM_Umbrella"), TEXT("SM_MosaicLamps"), TEXT("SM_Weeds"), TEXT("SM_FallenLeaves"), TEXT("SM_Vine"), TEXT("SM_Bougainvillea"),
		TEXT("SM_Rug"), TEXT("SM_Rug2"), TEXT("SM_Rug3"), TEXT("SM_Rug4"), TEXT("SM_TeaGlass"), TEXT("SM_TeaGlassPieces"), TEXT("SM_FlowerPotPieces"),
		TEXT("SM_Shrub"), TEXT("SM_Tuft"), TEXT("SM_OakBush"), TEXT("SM_Fern"), TEXT("SM_BeachGrass"), TEXT("SM_TallGrass"), TEXT("SM_Meadow"), TEXT("SM_Poppies"), TEXT("SM_Daisies"), TEXT("SM_Lavender"), TEXT("SM_Reeds"), TEXT("SM_Mushrooms"), TEXT("SM_Shells"), TEXT("SM_PawPrint"), TEXT("SM_SeaGrass"), TEXT("SM_Cascade"), TEXT("SM_PavingQuay"), TEXT("SM_PavingLane"), TEXT("SM_PavingTerrace"), // Paving is its own shape.
		TEXT("SM_Sea"), TEXT("SM_Hill"), TEXT("SM_Lighthouse"), TEXT("SM_SeaBream"), TEXT("SM_Island"), TEXT("SM_Mountain"), TEXT("SM_HangGlider"), TEXT("SM_Feather"), TEXT("SM_Gull"), TEXT("SM_GullWing"), TEXT("SM_Towel"), TEXT("SM_Car"), TEXT("SM_CarWheel"), TEXT("SM_CarHelm"), TEXT("SM_Outboard"), TEXT("SM_TrafficMoped") }; // The cat never stands on any of these, or their shape is checked by walking them.

	/** Leaves from top to bottom, or thin all the way up as far as a cat gets. */
	const TSet<FString> NowhereToStand = { TEXT("SM_Cypress"), TEXT("SM_Palm"), TEXT("SM_FlowerPot"), TEXT("SM_StonePine"), TEXT("SM_CityLamp"), TEXT("SM_BoardMark") };

	/** The land, and what lies along the lines of Tools/liman_layout.py. What one sees of these is itself what one bumps into. */
	bool IsLaid(const FString& Name)
	{
		static const TCHAR* const Laid[] = { TEXT("SM_Land"), TEXT("SM_Road0"), TEXT("SM_Road1"), TEXT("SM_Rails"), TEXT("SM_Viaduct"), TEXT("SM_TramBridge"), TEXT("SM_Tunnel"), TEXT("SM_Boardwalk"), TEXT("SM_CityGround"), TEXT("SM_CityCat") };
		return Algo::AnyOf(Laid, [&](const TCHAR* Each) { return Name.StartsWith(Each); });
	}

	/** Neighboring cells at about the same height. */
	struct FPatch
	{
		TArray<FVector> Cells;

		FBox Bounds() const { return FBox(Cells); }

		/** Whether somewhere in it a square of this many cells fits. */
		bool Fits(int32 Side, float Cell) const
		{
			TSet<FIntPoint> Taken;
			for (const FVector& At : Cells) { Taken.Add(FIntPoint(FMath::RoundToInt(At.X / Cell), FMath::RoundToInt(At.Y / Cell))); }
			for (const FIntPoint& At : Taken)
			{
				bool bAll = true;
				for (int32 X = 0; X < Side && bAll; ++X)
				{
					for (int32 Y = 0; Y < Side && bAll; ++Y) { bAll = Taken.Contains(At + FIntPoint(X, Y)); }
				}
				if (bAll) { return true; }
			}
			return false;
		}
	};

	/** Puts cells that touch into patches, and leaves out those too small to matter. */
	TArray<FPatch> Patches(const TArray<FVector>& Cells, float Cell, float Least)
	{
		TMap<FIntPoint, TArray<int32>> At;
		const auto Spot = [&](const FVector& Where) { return FIntPoint(FMath::RoundToInt(Where.X / Cell), FMath::RoundToInt(Where.Y / Cell)); };
		for (int32 Index = 0; Index < Cells.Num(); ++Index) { At.FindOrAdd(Spot(Cells[Index])).Add(Index); }
		TArray<bool> Done;
		Done.Init(false, Cells.Num());
		TArray<FPatch> Found;
		for (int32 First = 0; First < Cells.Num(); ++First)
		{
			if (Done[First]) { continue; }
			FPatch Patch;
			TArray<int32> Open = { First };
			Done[First] = true;
			while (!Open.IsEmpty())
			{
				const int32 Now = Open.Pop();
				Patch.Cells.Add(Cells[Now]);
				for (const FIntPoint& Step : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
				{
					if (const TArray<int32>* Near = At.Find(Spot(Cells[Now]) + Step))
					{
						for (const int32 Other : *Near)
						{
							if (!Done[Other] && FMath::Abs(Cells[Other].Z - Cells[Now].Z) < 4.f)
							{
								Done[Other] = true;
								Open.Add(Other);
							}
						}
					}
				}
			}
			if (Patch.Fits(FMath::Max(FMath::FloorToInt(Least / Cell) + (Least > Narrowest), 2), Cell) && Patch.Cells.Num() * Cell * Cell > 90.f) { Found.Add(MoveTemp(Patch)); }
		}
		Found.Sort([](const FPatch& A, const FPatch& B) { return A.Cells.Num() > B.Cells.Num(); });
		return Found;
	}

	struct FPiece
	{
		const UWorld& World;
		const FBox Box;
		const float Cell;
		TArray<FVector> Missing; // seen, but nothing there
		TArray<FVector> Buried;  // seen, but inside something solid that nobody sees
		TArray<FVector> Air;     // solid, but nothing to see
		int32 Seen = 0;

		FPiece(const UWorld& InWorld, const FBox& InBox)
			: World(InWorld), Box(InBox), Cell(FMath::Max(InBox.GetSize().X, InBox.GetSize().Y) > 2500.f ? 15.f : FMath::Max(InBox.GetSize().X, InBox.GetSize().Y) > 700.f ? 6.f : 3.f) // A tower has no small parts.
		{
			for (float X = FMath::CeilToFloat(Box.Min.X / Cell) * Cell; X <= Box.Max.X; X += Cell)
			{
				for (float Y = FMath::CeilToFloat(Box.Min.Y / Cell) * Cell; Y <= Box.Max.Y; Y += Cell) { Look(X + 0.11f, Y + 0.13f); }
			}
		}

		bool Trace(FHitResult& Hit, const FVector& From, const FVector& To, bool bSeen) const
		{
			FCollisionQueryParams Query(NAME_None, bSeen);
			Query.bReturnFaceIndex = bSeen;
			return World.LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Query);
		}

		/** Whether one sees something between two places, from either end: surfaces have only one side. */
		bool Between(const FVector& A, const FVector& B) const
		{
			FHitResult Hit;
			return Trace(Hit, A, B, true) || Trace(Hit, B, A, true);
		}

		/** Closed in on all sides, like the inside of a crate, or of a house behind its front. */
		bool IsShutIn(const FVector& At) const
		{
			const float Far = Box.GetSize().Size() + 50.f; // All the way through a house.
			int32 Open = 0;
			for (float Angle = 0.f; Angle < 360.f; Angle += 45.f)
			{
				const FVector Eye = At + FVector(0.f, 0.f, 12.f);
				Open += !Between(Eye, Eye + FRotator(0.f, Angle, 0.f).Vector() * Far);
			}
			return Open < 2 && Between(At + FVector(0.f, 0.f, 1.5f), At + FVector(0.f, 0.f, Far));
		}

		static bool IsSoft(const FHitResult& Hit)
		{
			int32 Section;
			const UMaterialInterface* Material = Hit.GetComponent()->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section);
			static const TCHAR* const Kinds[] = { TEXT("Leaf"), TEXT("Wild"), TEXT("Glow"), TEXT("Water"), TEXT("Fall") };
			return Material && Algo::AnyOf(Kinds, [&](const TCHAR* Kind) { return Material->GetName().Contains(Kind); });
		}

		void Look(float X, float Y)
		{
			const FVector Up(0.f, 0.f, 1.f);
			FHitResult Hit, Other;
			// What one sees, from the top down.
			const float Top = FMath::Min(float(Box.Max.Z) + 5.f, Highest);
			for (float Z = Top; Z > Box.Min.Z && Trace(Hit, FVector(X, Y, Z), FVector(X, Y, Box.Min.Z - 1.f), true); Z = Hit.ImpactPoint.Z - 0.5f)
			{
				const FVector At = Hit.ImpactPoint;
				if (Hit.ImpactNormal.Z < Walkable || IsSoft(Hit) || Between(At + Up * 1.5f, At + Up * Room)) { continue; }
				++Seen;
				if (At.Z > 0.3f && At.Z < Off + 0.2f) { continue; } // It lies on the ground, and that is solid.
				const bool bThere = Trace(Other, At + Up * 9.f, At - Up * Off, false);
				const bool bUnder = bThere && (Other.bStartPenetrating || Other.ImpactPoint.Z > At.Z + Off);
				if ((!bThere || bUnder) && !IsShutIn(At)) { (bUnder ? Buried : Missing).Add(At); }
			}
			// What is solid. A ray that starts inside a shape sees nothing of it, so feel the way out first.
			for (float Z = Top; Z > Box.Min.Z;)
			{
				if (!Trace(Hit, FVector(X, Y, Z), FVector(X, Y, Box.Min.Z - 1.f), false)) { break; }
				if (Hit.bStartPenetrating) { Z -= 2.f; continue; }
				const FVector At = Hit.ImpactPoint;
				Z = At.Z - 2.f;
				if (Hit.ImpactNormal.Z < Walkable || Trace(Other, At + Up * 1.5f, At + Up * Room, false)) { continue; }
				bool bSeen = false;
				for (const FVector& Aside : { FVector(0.f), FVector(4.f, 0.f, 0.f), FVector(-4.f, 0.f, 0.f), FVector(0.f, 4.f, 0.f), FVector(0.f, -4.f, 0.f) }) // Gaps between boards do not count.
				{
					bSeen = bSeen || Trace(Other, At + Aside + Up * 6.f, At + Aside - Up * Off * 1.5f, true);
				}
				if (!bSeen) { Air.Add(At); }
			}
		}
	};
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FSolidTest, "LimanPaws.World.Solid", LimanTestFlags)
void FSolidTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(FPaths::ProjectContentDir() / TEXT("Town/SM_*.uasset")), true, false);
	for (const FString& File : Files)
	{
		const FString Name = FPaths::GetBaseFilename(File);
		if (!LimanSolid::Soft.Contains(Name) && !LimanSolid::IsLaid(Name))
		{
			OutNames.Add(Name.RightChop(3));
			OutCommands.Add(FString::Printf(TEXT("/Game/Town/%s.%s"), *Name, *Name));
		}
	}
}

bool FSolidTest::RunTest(const FString& Parameters)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Parameters);
	UTEST_NOT_NULL("The piece", Mesh);
	FAssetCompilingManager::Get().FinishAllCompilation(); // Until then it has no size and nothing to bump into.
	FTestGame Game(TEXT("Solid"));
	Game.BeginPlay();
	AStaticMeshActor* Actor = Game.Spawn<AStaticMeshActor>(FVector::ZeroVector);
	Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
	Actor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
	Game.Run(0.05f);
	const LimanSolid::FPiece Piece(*Game.Instance->GetWorld(), Mesh->GetBoundingBox());
	const auto Report = [&](const TCHAR* What, const TArray<FVector>& Cells)
	{
		FString Where;
		const TArray<LimanSolid::FPatch> Found = LimanSolid::Patches(Cells, Piece.Cell, &Cells == &Piece.Buried ? LimanSolid::CatWide : LimanSolid::Narrowest);
		for (int32 Index = 0; Index < FMath::Min(Found.Num(), 10); ++Index)
		{
			const FBox Box = Found[Index].Bounds();
			Where += FString::Printf(TEXT(" | %.0f cm2: x %.0f to %.0f, y %.0f to %.0f, z %.0f to %.0f"), Found[Index].Cells.Num() * Piece.Cell * Piece.Cell, Box.Min.X, Box.Max.X, Box.Min.Y, Box.Max.Y, Box.Min.Z, Box.Max.Z);
		}
		if (!Found.IsEmpty()) { AddError(FString::Printf(TEXT("%d places %s%s"), Found.Num(), What, *Where)); }
	};
	Report(TEXT("one sees but falls through"), Piece.Missing);
	Report(TEXT("one sees but that are inside something invisible"), Piece.Buried);
	Report(TEXT("where one stands on nothing"), Piece.Air);
	return TestTrue(TEXT("It was looked at"), Piece.Seen > 0 || LimanSolid::NowhereToStand.Contains(Mesh->GetName()));
}

#endif
