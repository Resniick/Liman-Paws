#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatEdgeComponent.h"
#include "Cat/CatLeapComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanTags.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerStart.h"
#include "GameMapsSettings.h"
#include "Misc/App.h"
#include "Mission/MissionSubsystem.h"
#include "Core/LimanPlayerController.h"
#include "Core/PosedMeshComponent.h"
#include "Mission/MissionDataAsset.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MissionGiver.h"
#include "NPC/MoodTrustComponent.h"
#include "Animals/Dog.h"
#include "Animals/Mouse.h"
#include "Animals/RivalCat.h"
#include "World/Feather.h"
#include "World/Breakable.h"
#include "World/RecoveryPoint.h"
#include "World/ShownAfter.h"
#include "World/ClimbArea.h"
#include "World/SunnySpot.h"
#include "World/TrinketPickup.h"
#include "Cat/CatSwimComponent.h"
#include "Interaction/Interactable.h"
#include "EngineUtils.h"
#include "World/WaterReturnVolume.h"
#include "UObject/UObjectIterator.h"

namespace
{
	const TCHAR* HarborMap = TEXT("/Game/Maps/L_Harbor");
	constexpr float OnRoofs = 500.f; // cm: anything higher takes climbing

	template <typename T>
	TArray<T*> All(const FTestGame& Game)
	{
		TArray<T*> Found;
		for (TActorIterator<T> It(Game.Instance->GetWorld()); It; ++It)
		{
			Found.Add(*It);
		}
		return Found;
	}

	/** Everywhere a cat can walk to from a point without jumping, on a grid. */
	class FWalkMap
	{
	public:
		static constexpr float Cell = 40.f;      // cm

		/** The old town, its beach and the edge of the wood. The land goes on, and walking all of it would take minutes. */
		inline static const FBox2D Town = FBox2D(FVector2D(-6000., -11500.), FVector2D(7600., 9600.));
		static constexpr float StepUp = 14.f;    // cm, what the cat climbs without jumping
		static constexpr float DropDown = 120.f; // cm, a comfortable hop down
		static constexpr float Wade = -118.f;    // cm: ground any lower lies under the sea, where it swims

		FWalkMap(const UWorld& InWorld, const FVector& Start)
			: World(InWorld)
			, Origin(Start)
		{
			for (TActorIterator<ACharacter> It(&InWorld); It; ++It)
			{
				Ignore.AddIgnoredActor(*It);
			}
			TArray<FIntPoint> Open;
			float Ground = 0.f;
			if (FindGround(Start, Start.Z + 20.f, Ground))
			{
				Reached.Add(FIntPoint::ZeroValue, Ground);
				Open.Add(FIntPoint::ZeroValue);
			}
			while (!Open.IsEmpty() && Reached.Num() < 400000)
			{
				const FIntPoint From = Open.Pop(EAllowShrinking::No);
				const float FromGround = Reached[From];
				for (const FIntPoint Step : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
				{
					const FIntPoint To = From + Step;
					if (!Reached.Contains(To) && Town.IsInside(FVector2D(At(To, 0.f))) && CanWalk(At(From, FromGround), At(To, 0.f), Ground))
					{
						Reached.Add(To, Ground);
						Open.Add(To);
					}
				}
			}
		}

		/** Whether the cat can walk to within a distance of a point, at about its height. */
		bool Reaches(const FVector& Point, float Distance, float MaxHeight) const
		{
			for (const TPair<FIntPoint, float>& Spot : Reached)
			{
				if (FVector::Dist2D(At(Spot.Key, 0.f), Point) <= Distance && FMath::Abs(Spot.Value - Point.Z) <= MaxHeight)
				{
					return true;
				}
			}
			return false;
		}

		/** Up to so many places around a point where the cat can stand, spread out. */
		TArray<FVector> Around(const FVector& Point, float Nearest, float Furthest, int32 Most) const
		{
			TArray<FVector> Found;
			for (const TPair<FIntPoint, float>& Spot : Reached)
			{
				const FVector Place = At(Spot.Key, Spot.Value);
				const float Away = FVector::Dist2D(Place, Point);
				if (Away >= Nearest && Away <= Furthest && FMath::Abs(Place.Z - Point.Z) < 130.f) { Found.Add(Place); }
			}
			Found.Sort([&](const FVector& A, const FVector& B) { return (A - Point).HeadingAngle() < (B - Point).HeadingAngle(); });
			TArray<FVector> Spread;
			for (int32 Index = 0; Index < FMath::Min(Most, Found.Num()); ++Index) { Spread.Add(Found[Index * Found.Num() / FMath::Min(Most, Found.Num())]); }
			return Spread;
		}

		int32 Num() const { return Reached.Num(); }

		/** The box round everywhere the cat can walk to. */
		FBox Extent() const
		{
			FBox Box(ForceInit);
			for (const TPair<FIntPoint, float>& Spot : Reached) { Box += At(Spot.Key, Spot.Value); }
			return Box;
		}

	private:
		FVector At(const FIntPoint& Spot, float Z) const { return FVector(Origin.X + Spot.X * Cell, Origin.Y + Spot.Y * Cell, Z); }

		/** Walks in small strides, so each step of a stair counts on its own. From.Z is the ground there. */
		bool CanWalk(const FVector& From, const FVector& To, float& OutGround) const
		{
			constexpr int32 Strides = 4;
			FVector Last = From;
			for (int32 Stride = 1; Stride <= Strides; ++Stride)
			{
				FVector Next = FMath::Lerp(From, To, float(Stride) / Strides);
				if (!FindGround(Next, Last.Z + StepUp + 30.f, OutGround) || OutGround > Last.Z + StepUp || OutGround < Last.Z - DropDown || OutGround < Wade)
				{
					return false;
				}
				Next.Z = OutGround;
				FHitResult Hit;
				const FVector Lift(0.f, 0.f, FMath::Max(Last.Z, Next.Z) + 14.f + StepUp + 1.f);
				if (World.SweepSingleByChannel(Hit, FVector(Last.X, Last.Y, 0.f) + Lift, FVector(Next.X, Next.Y, 0.f) + Lift,
					FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(12.f, 14.f), Ignore))
				{
					return false;
				}
				Last = Next;
			}
			return true;
		}

		/** Looks at two points 5 cm apart and takes the higher, so gaps between planks do not count. */
		bool FindGround(const FVector& Where, float FromZ, float& OutZ) const
		{
			bool bFound = false;
			for (const float Aside : { 0.f, 5.f })
			{
				FHitResult Hit;
				const FVector Top(Where.X + Aside, Where.Y + Aside, FromZ);
				if (World.LineTraceSingleByChannel(Hit, Top, Top - FVector(0.f, 0.f, 400.f), ECC_Pawn, Ignore)
					&& !Hit.bStartPenetrating && Hit.ImpactNormal.Z >= 0.64f && (!bFound || Hit.ImpactPoint.Z > OutZ))
				{
					OutZ = Hit.ImpactPoint.Z;
					bFound = true;
				}
			}
			return bFound;
		}

		const UWorld& World;
		FVector Origin;
		FCollisionQueryParams Ignore;
		TMap<FIntPoint, float> Reached;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSplashTest, "LimanPaws.World.Water.SplashesWhereTheCatGoesIn", LimanTestFlags)
bool FSplashTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Slipping in splashes a little"), AWaterReturnVolume::SplashSize(0.f) > 0.4f && AWaterReturnVolume::SplashSize(0.f) < 0.7f);
	TestEqual(TEXT("A jump off the quay splashes as drawn"), AWaterReturnVolume::SplashSize(450.f), 1.f, 0.01f);
	TestTrue(TEXT("A long fall splashes more, but not without end"), AWaterReturnVolume::SplashSize(900.f) > 1.2f && AWaterReturnVolume::SplashSize(9000.f) <= 1.5f);

	FCatGame Game;
	AWaterReturnVolume* Water = Game.Spawn<AWaterReturnVolume>(FVector(5000.f, 0.f, -300.f));
	Water->FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(1500.f, 3000.f, 200.f));
	Water->SplashLook = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Effects/NS_Splash.NS_Splash"));
	Water->PaddleLook = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Effects/NS_Paddle.NS_Paddle"));
	UTEST_TRUE("There are particles for a splash and for paddling", Water->SplashLook && Water->PaddleLook);
	Game.Spawn<ARecoveryPoint>(FVector(2500.f, 100.f, 20.f));
	Game.Run(0.2f);
	Game.Cat->SetActorLocation(FVector(4000.f, 0.f, -60.f));
	const auto Swims = [&Game] { return Game.Cat->GetCharacterMovement()->MovementMode == MOVE_Flying; };
	for (int32 Frame = 0; Frame < 90 && !Swims(); ++Frame) { Game.Run(1.f / 60.f); }
	UTEST_TRUE("The cat has fallen in", Swims());
	const auto Find = [&Game](const UNiagaraSystem* System)
	{
		TArray<UNiagaraComponent*> Found;
		for (TObjectIterator<UNiagaraComponent> It; It; ++It)
		{
			if (It->GetWorld() == Game.Cat->GetWorld() && It->GetAsset() == System) { Found.Add(*It); }
		}
		return Found;
	};
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("Particles are only made where they can be seen. Run this with -Render to check them."));
		return true;
	}
	for (const UNiagaraSystem* System : { Water->SplashLook.Get(), Water->PaddleLook.Get() })
	{
		const TArray<UNiagaraComponent*> Made = Find(System);
		if (TestEqual(System->GetName() + TEXT(" was made once"), Made.Num(), 1))
		{
			TestEqual(System->GetName() + TEXT(" lies on the surface"), float(Made[0]->GetComponentLocation().Z), -100.f, 0.5f);
			TestTrue(System->GetName() + TEXT(" is where the cat is"), FVector::Dist2D(Made[0]->GetComponentLocation(), Game.Cat->GetActorLocation()) < 60.f);
		}
	}
	Game.Run(6.f);
	TestTrue(TEXT("Once the cat is ashore the ripples end"), !Find(Water->PaddleLook).ContainsByPredicate([](const UNiagaraComponent* Left) { return Left->IsActive(); }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFellOutTest, "LimanPaws.World.Water.FallingOutOfTheWorldIsNotTheEnd", LimanTestFlags)
bool FFellOutTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	Game.Spawn<ARecoveryPoint>(FVector(500.f, 0.f, 20.f));
	Game.Cat->SetActorLocation(FVector(0.f, 0.f, -5000.f));
	Game.Cat->FellOutOfWorld(*GetDefault<UDamageType>());
	UTEST_TRUE("The cat still exists", IsValid(Game.Cat));
	TestTrue(TEXT("back on solid ground"), FVector::Dist2D(Game.Cat->GetActorLocation(), FVector(500.f, 0.f, 0.f)) < 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarborTest, "LimanPaws.World.Harbor.IsReadyToPlay", LimanTestFlags)
bool FHarborTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Harbor"));
	UTEST_TRUE("The map exists", FPackageName::DoesPackageExist(HarborMap));
	TestEqual(TEXT("The game starts there"), FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap()), FString(HarborMap));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));

	// Things to knock over must wait for the cat to do it.
	TMap<const AActor*, FVector> Loose;
	for (const AStaticMeshActor* Thing : All<AStaticMeshActor>(Game))
	{
		if (Thing->GetStaticMeshComponent()->IsSimulatingPhysics())
		{
			Loose.Add(Thing, Thing->GetActorLocation());
		}
	}
	TestTrue(TEXT("There are things to knock over"), Loose.Num() >= 10);
	Game.Run(3.f, [] {}, 8.f); // Slow, as on a PC that is still loading.
	Game.Run(1.f);
	for (const TPair<const AActor*, FVector>& Thing : Loose)
	{
		const double Moved = FVector::Dist(Thing.Key->GetActorLocation(), Thing.Value) + (Thing.Key->GetActorUpVector().Z < 0.95 ? 100.0 : 0.0);
		TestTrue(FString::Printf(TEXT("%s stays where it was put (moved %.0f cm, to %s)"), *Thing.Key->GetName(), Moved, *Thing.Key->GetActorLocation().ToString()), Moved < 5.f);
	}

	APlayerController* Player = Game.Instance->GetFirstLocalPlayerController();
	UTEST_NOT_NULL("A player", Player);
	ACatCharacter* Cat = Cast<ACatCharacter>(Player->GetPawn());
	UTEST_NOT_NULL("who is a cat", Cat);
	UTEST_TRUE("standing on the ground", Cat->GetCatMovement()->IsMovingOnGround());
	TestEqual(TEXT("The play screen, the talk, the book, the chess and the menu are up"), Game.Screen->GetNumWidgets(), 5);

	// Who and what is there.
	const TArray<AHumanCharacter*> People = All<AHumanCharacter>(Game);
	const TArray<ATrinketPickup*> Trinkets = All<ATrinketPickup>(Game);
	int32 Grumpy = 0;
	TSet<FName> Ids;
	TestEqual(TEXT("People"), People.Num(), 13);
	TestTrue(TEXT("Enough trinkets for everyone grumpy"), Trinkets.Num() >= 2);
	TestEqual(TEXT("Start points"), All<APlayerStart>(Game).Num(), 1);
	for (const AHumanCharacter* Person : People)
	{
		Grumpy += Person->GetMoodTrust()->bGrumpy;
		Ids.Add(Person->GetMoodTrust()->PersonId);
		TestFalse(TEXT("Everyone has a name"), Person->DisplayName.IsEmpty() || Person->GetMoodTrust()->PersonId.IsNone());
	}
	TestEqual(TEXT("Grumpy people"), Grumpy, 2);
	TestEqual(TEXT("Different save names for people"), Ids.Num(), People.Num());
	Ids.Reset();
	for (const ATrinketPickup* Trinket : Trinkets)
	{
		Ids.Add(Trinket->TrinketId);
	}
	TestTrue(TEXT("Different save names for trinkets"), Ids.Num() == Trinkets.Num() && !Ids.Contains(NAME_None));

	// Where the cat can get to.
	const FWalkMap Walk(*Game.Instance->GetWorld(), Cat->GetActorLocation());
	AddInfo(FString::Printf(TEXT("The cat can walk to %d spots of 40 x 40 cm"), Walk.Num()));
	const FBox Extent = Walk.Extent();
	TestTrue(FString::Printf(TEXT("It cannot walk on the water, and can walk out of the town (%s)"), *Extent.ToString()), Walk.Num() < 400000 && Extent.Min.X > -5200. && Extent.Max.X > 7000.);
	for (const AHumanCharacter* Person : People)
	{
		const bool bAcross = !FWalkMap::Town.IsInside(FVector2D(Person->GetActorLocation())); // in the city: the tram goes there
		TestTrue(FString::Printf(TEXT("%s can be reached on foot"), *Person->DisplayName.ToString()), bAcross || Walk.Reaches(Person->GetActorLocation() - FVector(0.f, 0.f, 90.f), 90.f, 20.f));
		for (const FVector& Point : Person->StrollPoints)
		{
			TestTrue(FString::Printf(TEXT("%s walks where the cat can follow"), *Person->DisplayName.ToString()),
				bAcross || Walk.Reaches(Person->GetActorLocation() + Point - FVector(0.f, 0.f, 90.f), 60.f, 60.f));
		}
		// Nothing lies on their way that they would step onto, above the cat.
		for (int32 Index = 0; Index < Person->StrollPoints.Num(); ++Index)
		{
			const FVector From = Person->StrollPoints[Index], To = Person->StrollPoints[(Index + 1) % Person->StrollPoints.Num()];
			const FVector Aside = (To - From).GetSafeNormal2D().RotateAngleAxis(90.f, FVector::UpVector);
			float Highest = 0.f;
			FString What;
			for (float Along = 0.f; Along <= 1.f; Along += 0.02f)
			{
				for (const float Off : { -30.f, -15.f, 0.f, 15.f, 30.f })
				{
					FHitResult Hit;
					const FVector Foot = Person->GetActorLocation() - FVector(0.f, 0.f, 90.f) + FMath::Lerp(From, To, Along) + Aside * Off;
					if (Game.Instance->GetWorld()->LineTraceSingleByObjectType(Hit, Foot + FVector(0.f, 0.f, 80.f), Foot - FVector(0.f, 0.f, 60.f), FCollisionObjectQueryParams(ECC_WorldStatic)))
					{
						if (const float High = float(Hit.ImpactPoint.Z - Foot.Z); High > Highest)
						{
							Highest = High;
							What = FString::Printf(TEXT("%s at %s"), *GetNameSafe(Hit.GetActor()), *Hit.ImpactPoint.ToCompactString());
						}
					}
				}
			}
			TestTrue(FString::Printf(TEXT("Nothing lies in the way of %s (%.0f cm high: %s)"), *Person->DisplayName.ToString(), Highest, *What), Highest < 6.f);
		}
	}
	for (const ATrinketPickup* Trinket : Trinkets)
	{
		if (Trinket->GetActorLocation().Z > OnRoofs)
		{
			continue; // EveryClimbLeadsSomewhere gets to those.
		}
		TestTrue(FString::Printf(TEXT("The cat can walk up to trinket %s"), *Trinket->TrinketId.ToString()), Walk.Reaches(Trinket->GetActorLocation(), 130.f, 130.f));
	}
	for (const ARecoveryPoint* Point : All<ARecoveryPoint>(Game))
	{
		TestTrue(TEXT("The cat is put back where it can walk on"), Walk.Reaches(Point->GetActorLocation(), 60.f, 60.f));
	}

	// A real key moves the cat, here along the quay.
	Game.Instance->GetFirstLocalPlayerController()->SetControlRotation(FRotator(0.f, 90.f, 0.f));
	const FVector Before = Cat->GetActorLocation();
	Game.Key(EKeys::W, true);
	Game.Run(1.f);
	TestEqual(TEXT("W walks"), float(Cat->GetVelocity().Size2D()), 100.f, 5.f);
	Game.Key(EKeys::LeftShift, true);
	Game.Run(0.7f);
	TestTrue(TEXT("Shift sprints"), Cat->GetVelocity().Size2D() > 380.f);
	Game.Key(EKeys::LeftShift, false);
	Game.Key(EKeys::W, false);
	Game.Run(0.5f);
	TestTrue(TEXT("Letting go stops"), Cat->GetVelocity().Size2D() < 5.f && FVector::Dist2D(Before, Cat->GetActorLocation()) > 300.f);

	// A left click sends a flower pot flying, although it was fast asleep.
	for (const TPair<const AActor*, FVector>& Thing : Loose)
	{
		if (Thing.Value.Z < 50.f)
		{
			Cat->TeleportTo(Thing.Value + FVector(-35.f, 0.f, 20.f), FRotator::ZeroRotator);
			Game.Run(0.3f);
			Game.Key(EKeys::LeftMouseButton, true);
			Game.Run(0.1f);
			Game.Key(EKeys::LeftMouseButton, false);
			Game.Run(0.6f);
			TestTrue(TEXT("The cat can knock over a flower pot"), FVector::Dist(Thing.Key->GetActorLocation(), Thing.Value) > 10.f || Thing.Key->GetActorUpVector().Z < 0.7f);
			break;
		}
	}

	// The way up to the terrace and out on the pier, with the real cat rather than the grid.
	const auto WalkFrom = [&](const FVector& From, float Yaw, float Sprinting, float Walking)
	{
		Cat->TeleportTo(From, FRotator(0.f, Yaw, 0.f));
		Player->SetControlRotation(FRotator(0.f, Yaw, 0.f));
		Game.Key(EKeys::W, true);
		Game.Key(EKeys::LeftShift, true);
		Game.Run(Sprinting);
		Game.Key(EKeys::LeftShift, false);
		Game.Run(Walking);
		Game.Key(EKeys::W, false);
		Game.Run(0.5f);
		return Cat->GetActorLocation() - FVector(0.f, 0.f, Cat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	};
	const FVector Terrace = WalkFrom(FVector(800.f, 1200.f, 30.f), 0.f, 0.f, 12.f);
	TestTrue(FString::Printf(TEXT("The cat walks up the stairs (ended at %s)"), *Terrace.ToString()), Terrace.X > 1850.f && FMath::Abs(Terrace.Z - 300.f) < 5.f);
	const FVector PierEnd = WalkFrom(FVector(-1300.f, -1100.f, 30.f), 180.f, 4.5f, 6.f);
	TestTrue(FString::Printf(TEXT("and runs out on the pier (ended at %s)"), *PierEnd.ToString()), PierEnd.X < -3500.f && FMath::Abs(PierEnd.Z) < 5.f);

	int32 Meows = 0;
	Game.CountEvents(LimanTags::Cat_Action_Meow, Meows);
	Game.Key(EKeys::E, true);
	Game.Run(0.1f);
	Game.Key(EKeys::E, false);
	TestEqual(TEXT("E meows"), Meows, 1);

	// Everything the cat can use can also be found by its button, which looks for things that move.
	for (TActorIterator<AActor> It(Cat->GetWorld()); It; ++It)
	{
		if (!It->Implements<UInteractable>())
		{
			continue;
		}
		TInlineComponentArray<UPrimitiveComponent*> Parts(*It);
		TestTrue(FString::Printf(TEXT("%s can be found"), *It->GetName()), Parts.ContainsByPredicate([](const UPrimitiveComponent* Part)
		{
			return Part->IsQueryCollisionEnabled() && Part->GetCollisionObjectType() != ECC_WorldStatic;
		}));
	}

	// The cat can swim in the real sea.
	const TArray<AWaterReturnVolume*> Waters = All<AWaterReturnVolume>(Game);
	UTEST_TRUE("There is a sea", Waters.Num() > 0);
	TestTrue(TEXT("It splashes"), Waters[0]->Splash && Waters[0]->SplashLook && Waters[0]->PaddleLook);
	const FBox Sea = Waters[0]->GetComponentsBoundingBox(true);
	Cat->SetActorLocation(FVector(Sea.GetCenter().X, Sea.GetCenter().Y, Sea.Max.Z + 20.f));
	Game.Run(2.2f);
	TestTrue(TEXT("The cat swims in the sea"), Cat->GetSwim()->IsSwimming() && FMath::Abs(Cat->GetActorLocation().Z - Sea.Max.Z) < 20.f);
	Cat->TeleportTo(FVector(-1300.f, -1100.f, 30.f), FRotator::ZeroRotator, false, true);
	Game.Run(0.5f);

	// The mission, from its real data.
	const FGameplayTag Mission = FGameplayTag::RequestGameplayTag(TEXT("Mission.HarborCharm"));
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	UTEST_TRUE("The first mission is there to be accepted", Missions.GetMissions().Num() > 0 && Missions.StartMission(Missions.GetMissions()[0]) && Missions.GetStatus(Mission) == EMissionStatus::Active);
	for (int32 Pet = 0; Pet < 10; ++Pet)
	{
		TestTrue(TEXT("Not finished early"), Missions.GetStatus(Mission) == EMissionStatus::Active);
		Game.Get<UGameEventSubsystem>().Broadcast({ LimanTags::World_Event_Pet, People[0], Cat, FVector::ZeroVector, 1.f });
	}
	TestTrue(TEXT("Ten pets finish it"), Missions.GetStatus(Mission) == EMissionStatus::Complete);
	return true;
}

// With real jumps and the real key. A jump is only as high as what the cat jumps onto, so there has to be a way up.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrinketJumpTest, "LimanPaws.World.Harbor.TheCatCanJumpToEveryTrinket", LimanTestFlags)
bool FTrinketJumpTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Trinkets"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(0.5f);
	APlayerController* Player = Game.Instance->GetFirstLocalPlayerController();
	ACatCharacter* Cat = Cast<ACatCharacter>(Player->GetPawn());
	const FWalkMap Walk(*Game.Instance->GetWorld(), Cat->GetActorLocation());
	for (ATrinketPickup* Trinket : All<ATrinketPickup>(Game))
	{
		if (Trinket->GetActorLocation().Z > OnRoofs)
		{
			continue;
		}
		int32 Tried = 0;
		for (const FVector& From : Walk.Around(Trinket->GetActorLocation(), 50.f, 130.f, 12))
		{
			++Tried;
			const FRotator Facing(0.f, (Trinket->GetActorLocation() - From).Rotation().Yaw, 0.f);
			Cat->TeleportTo(From + FVector(0.f, 0.f, 16.f), Facing);
			Player->SetControlRotation(Facing);
			for (int32 Jump = 0; Jump < 2 && Trinket->CanInteract(Cat); ++Jump)
			{
				Game.Run(0.2f, [] {}, 30.f);
				Game.Key(EKeys::T, true);
				Game.Run(0.1f, [] {}, 30.f);
				Game.Key(EKeys::T, false);
				Game.Key(EKeys::SpaceBar, true);
				Game.Run(0.1f, [] {}, 30.f);
				Game.Key(EKeys::SpaceBar, false);
				Game.Run(1.4f, [] {}, 30.f);
				Game.Key(EKeys::T, true);
				Game.Run(0.1f, [] {}, 30.f);
				Game.Key(EKeys::T, false);
			}
			if (!Trinket->CanInteract(Cat))
			{
				break;
			}
		}
		TestFalse(FString::Printf(TEXT("Trinket %s was taken (%d tries)"), *Trinket->TrinketId.ToString(), Tried), Trinket->CanInteract(Cat));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarborClimbTest, "LimanPaws.World.Harbor.EveryClimbLeadsSomewhere", LimanTestFlags)
bool FHarborClimbTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Climbs"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(0.5f);
	APlayerController* Player = Game.Instance->GetFirstLocalPlayerController();
	ACatCharacter* Cat = Cast<ACatCharacter>(Player->GetPawn());
	const auto Feet = [&] { return float(Cat->GetActorLocation().Z) - Cat->GetSimpleCollisionHalfHeight(); };
	const auto Press = [&](const FKey& Key) { Game.Key(Key, true); Game.Run(0.05f); Game.Key(Key, false); };
	TArray<ATrinketPickup*> High = All<ATrinketPickup>(Game).FilterByPredicate([](const ATrinketPickup* Trinket) { return Trinket->GetActorLocation().Z > OnRoofs; });
	TArray<ASunnySpot*> Spots = All<ASunnySpot>(Game).FilterByPredicate([](const ASunnySpot* Spot) { return Spot->GetActorLocation().Z > OnRoofs; });
	int32 LeadsUp = 0, Climbs = 0;
	for (const AClimbArea* Area : All<AClimbArea>(Game))
	{
		++Climbs;
		LeadsUp += Area->bLeadsUp;
		const FVector Foot = Area->GetActorLocation(), In = Area->GetActorForwardVector();
		const FString Name = FString::Printf(TEXT("The one at %.0f, %.0f"), Foot.X, Foot.Y);
		bool bUp = false, bHeld = false;
		float Highest = 0.f, Strength = 0.f;
		for (const float Aside : { 0.f, 0.5f, -0.5f, 0.8f, -0.8f }) // There may be a pot or a planter in front of it.
		{
			const float Away = Area->IsRound() ? Area->Radius + 45.f : 75.f;
			Cat->TeleportTo(Foot - In * Away + Area->GetActorRightVector() * (Area->IsRound() ? 0.f : Aside * Area->HalfWidth) + FVector(0.f, 0.f, 60.f), In.Rotation());
			Player->SetControlRotation(In.Rotation());
			Game.Run(2.5f); // Gets its strength back, too.
			Cat->GetStamina()->Spend(-100.f);
			Game.Key(EKeys::W, true);
			Game.Run(0.4f);
			Press(EKeys::SpaceBar);
			Game.Run(0.7f);
			bHeld |= Cat->GetClimb()->IsClimbing();
			for (float Time = 0.f; Time < 12.f && Cat->GetClimb()->IsClimbing(); Time += 0.1f)
			{
				Game.Run(0.1f);
				Highest = FMath::Max(Highest, Feet() - float(Foot.Z));
				Strength = Cat->GetStamina()->Get();
			}
			Game.Run(0.6f);
			Game.Key(EKeys::W, false);
			Game.Run(0.5f);
			bUp = bHeld && !Cat->GetClimb()->IsClimbing() && Feet() - Foot.Z > Area->Height - 60.f;
			if (bUp || (bHeld && !Area->bLeadsUp))
			{
				break;
			}
		}
		AddInfo(FString::Printf(TEXT("%s: up to %.0f of %.0f cm, %s, strength left %.0f"), *Name, Highest, Area->Height, bUp ? TEXT("and over") : TEXT("not over"), Strength));
		TestTrue(Name + TEXT(" can be climbed"), bHeld && Highest > Area->Height * 0.8f);
		if (!Area->bLeadsUp)
		{
			continue;
		}
		TestTrue(Name + TEXT(" leads to somewhere to stand"), bUp && Cat->GetCatMovement()->IsMovingOnGround());
		TestTrue(Name + TEXT(" leaves a third of its strength"), Strength > 30.f);
		if (!bUp)
		{
			continue;
		}
		const FVector Top = Cat->GetActorLocation();
		if (Foot.Z < 100.f && Top.Z > OnRoofs)
		{
			const FWalkMap Roof(*Game.Instance->GetWorld(), Top + In * 60.f); // From behind the parapet, which the grid is too coarse for.
			AddInfo(FString::Printf(TEXT("From %s it can walk to %d spots"), *Top.ToCompactString(), Roof.Num()));
			High.RemoveAll([&](const ATrinketPickup* Trinket) { return Roof.Reaches(Trinket->GetActorLocation(), 60.f, 60.f); });
			Spots.RemoveAll([&](const ASunnySpot* Spot) { return Roof.Reaches(Spot->GetActorLocation(), 60.f, 30.f); });
		}
		// And down again, the way it came.
		Cat->TeleportTo(Top, (-In).Rotation());
		Player->SetControlRotation((-In).Rotation());
		Game.Key(EKeys::W, true);
		bool bClimbsDown = false;
		for (float Time = 0.f; Time < 5.f && !bClimbsDown; Time += 0.1f)
		{
			Game.Run(0.1f);
			bClimbsDown = Cat->GetClimb()->IsClimbing();
		}
		for (float Time = 0.f; Time < 14.f && Cat->GetClimb()->IsClimbing(); Time += 0.1f) { Game.Run(0.1f); }
		Game.Run(0.4f);
		Game.Key(EKeys::W, false);
		TestTrue(FString::Printf(TEXT("%s is also the way down (%.0f)"), *Name, Feet() - Foot.Z), bClimbsDown && Feet() - Foot.Z < 90.f);
	}
	AddInfo(FString::Printf(TEXT("%d climbs, %d lead somewhere"), Climbs, LeadsUp));
	TestTrue(TEXT("There are several that lead somewhere"), LeadsUp >= 6);
	for (const ATrinketPickup* Trinket : High) { AddError(FString::Printf(TEXT("No way to trinket %s"), *Trinket->TrinketId.ToString())); }
	for (const ASunnySpot* Spot : Spots) { AddError(FString::Printf(TEXT("No way to the cushion on %s"), *Spot->DisplayName.ToString())); }
	return true;
}

// Balconies, awnings and lamps stick out of the walls among the leaves. There is a way past them from wherever the cat begins.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarborClimbPastTest, "LimanPaws.World.Harbor.NothingStopsAClimbHalfway", LimanTestFlags)
bool FHarborClimbPastTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("ClimbPast"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(0.5f);
	APlayerController* Player = Game.Instance->GetFirstLocalPlayerController();
	ACatCharacter* Cat = Cast<ACatCharacter>(Player->GetPawn());
	for (const AClimbArea* Area : All<AClimbArea>(Game))
	{
		if (Area->IsRound()) { continue; }
		const FVector Foot = Area->GetActorLocation(), In = Area->GetActorForwardVector();
		FString Heights;
		bool bStuck = false;
		int32 Held = 0;
		for (const float Aside : { -0.8f, -0.5f, -0.25f, 0.f, 0.25f, 0.5f, 0.8f })
		{
			Cat->GetClimb()->LetGo(); // of the last one
			Cat->TeleportTo(Foot - In * 75.f + Area->GetActorRightVector() * Aside * Area->HalfWidth + FVector(0.f, 0.f, 60.f), In.Rotation());
			Player->SetControlRotation(In.Rotation());
			Game.Run(0.6f);
			Cat->GetStamina()->Spend(-100.f);
			Game.Key(EKeys::W, true);
			Game.Run(0.4f);
			Game.Key(EKeys::SpaceBar, true);
			Game.Run(0.05f);
			Game.Key(EKeys::SpaceBar, false);
			Game.Run(0.7f);
			const bool bHeld = Cat->GetClimb()->IsClimbing();
			float Highest = 0.f;
			for (float Time = 0.f; Time < 9.f && Cat->GetClimb()->IsClimbing(); Time += 0.1f)
			{
				Game.Run(0.1f);
				Cat->GetStamina()->Spend(-100.f); // This is about the way, not about strength.
				Highest = FMath::Max(Highest, float(Cat->GetActorLocation().Z - Foot.Z));
			}
			Game.Key(EKeys::W, false);
			Held += bHeld;
			bStuck |= bHeld && Highest < Area->Height - 40.f;
			Heights += bHeld ? FString::Printf(TEXT(" %.0f"), Highest) : TEXT(" -");
		}
		AddInfo(FString::Printf(TEXT("%.0f, %.0f, %.0f cm high:%s"), Foot.X, Foot.Y, Area->Height, *Heights));
		TestTrue(FString::Printf(TEXT("The one at %.0f, %.0f can be climbed from several places"), Foot.X, Foot.Y), Held >= 3);
		TestFalse(FString::Printf(TEXT("The one at %.0f, %.0f stops the cat halfway"), Foot.X, Foot.Y), bStuck);
	}
	return true;
}

// Along the whole quay and on both sides of the pier, with its planks, ropes and boats.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarborEdgeTest, "LimanPaws.World.Harbor.TheCatStopsAtTheRealWater", LimanTestFlags)
bool FHarborEdgeTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Edge"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(0.5f);
	UWorld& World = *Game.Instance->GetWorld();
	APlayerController* Player = Game.Instance->GetFirstLocalPlayerController();
	ACatCharacter* Cat = Cast<ACatCharacter>(Player->GetPawn());
	struct FSpot { FVector From; float Yaw; };
	TArray<FSpot> Spots;
	for (float Y = -4900.f; Y < 4900.f; Y += 700.f) { Spots.Add({ FVector(-1420.f, Y, 20.f), 180.f }); }
	for (float X = -4500.f; X < -1800.f; X += 700.f) { Spots.Add({ FVector(X, -1100.f, 20.f), 90.f }); Spots.Add({ FVector(X, -1100.f, 20.f), -90.f }); }
	int32 Stopped = 0, Jumped = 0, Index = 0;
	FString Fell, Slid;
	const auto IsAshore = [&] { return Cat->GetCatMovement()->IsMovingOnGround() && Cat->GetActorLocation().Z > 0.f; };
	for (const FSpot& Spot : Spots)
	{
		if (!Cat->TeleportTo(Spot.From, FRotator(0.f, Spot.Yaw, 0.f))) { continue; } // Something stands there.
		constexpr float Aslant[] = { 0.f, 25.f, -45.f, 12.f }; // Nobody holds the camera straight at the water.
		Player->SetControlRotation(FRotator(0.f, Spot.Yaw + Aslant[Index++ % 4], 0.f));
		Game.Run(0.4f, [] {}, 30.f);
		if (!IsAshore()) { continue; }
		Game.Key(EKeys::LeftShift, true);
		Game.Key(EKeys::W, true);
		for (int32 Frame = 0; Frame < 75 && !Cat->GetEdge()->IsHesitating() && IsAshore(); ++Frame) { Game.Run(1.f / 30.f, [] {}, 30.f); }
		const bool bAtEdge = Cat->GetEdge()->IsHesitating();
		const bool bWater = Cat->GetEdge()->IsAboveWater(); // Onto a boulder it jumps sooner.
		Game.Run(0.2f, [] {}, 30.f);
		const FVector Here = Cat->GetActorLocation();
		Game.Run(0.4f, [] {}, 30.f);
		if (bAtEdge && bWater && FVector::Dist2D(Here, Cat->GetActorLocation()) > 2.f) { Slid += Here.ToCompactString() + TEXT(" "); }
		if (Cat->GetActorLocation().Z < 0.f && AWaterReturnVolume::IsBelow(World, Cat->GetActorLocation() + FVector(0.f, 0.f, 60.f), Cat)) { Fell += Cat->GetActorLocation().ToCompactString() + TEXT(" "); }
		Stopped += bAtEdge && (IsAshore() || !bWater);
		if (bAtEdge && bWater && Jumped < 3) // Held on, it jumps. Three times is enough to know.
		{
			Game.Run(1.3f, [] {}, 30.f);
			Jumped += !IsAshore();
		}
		Game.Key(EKeys::W, false);
		Game.Key(EKeys::LeftShift, false);
		Game.Run(0.2f, [] {}, 30.f);
	}
	AddInfo(FString::Printf(TEXT("%d places tried, stopped at the water at %d"), Spots.Num(), Stopped));
	TestEqual(TEXT("Places where it ran into the water without stopping"), Fell, FString());
	TestEqual(TEXT("Places where it did not stand still at the edge"), Slid, FString());
	TestTrue(FString::Printf(TEXT("It stopped at the water in most places (%d)"), Stopped), Stopped >= Spots.Num() / 2);
	return TestEqual(TEXT("and jumped when pushed on"), Jumped, 3);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarborBenchTest, "LimanPaws.World.Harbor.TheCatGetsOffABenchWithoutFuss", LimanTestFlags)
bool FHarborBenchTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Bench"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(0.5f);
	APlayerController* Player = Game.Instance->GetFirstLocalPlayerController();
	ACatCharacter* Cat = Cast<ACatCharacter>(Player->GetPawn());
	const AStaticMeshActor* Bench = nullptr;
	for (const AStaticMeshActor* Thing : All<AStaticMeshActor>(Game))
	{
		const UStaticMesh* Mesh = Thing->GetStaticMeshComponent()->GetStaticMesh();
		if (Mesh && Mesh->GetName() == TEXT("SM_Bench")) { Bench = Thing; break; }
	}
	UTEST_NOT_NULL("There is a bench", Bench);
	const FTransform& There = Bench->GetActorTransform();
	struct FSpot { const TCHAR* Name; FVector At; float Way; };
	for (const FSpot& Spot : { FSpot{ TEXT("Off the seat"), FVector(10.f, 0.f, 48.f), 180.f }, FSpot{ TEXT("Off the seat near its end"), FVector(10.f, 50.f, 48.f), 180.f }, FSpot{ TEXT("Off the back"), FVector(37.5f, 0.f, 95.f), 0.f } })
	{
		for (const float Aslant : { 0.f, 25.f, -50.f, 70.f })
		{
			for (const FKey& Also : { EKeys::Invalid, EKeys::LeftShift })
			{
				Game.Run(0.4f); // Out of its last jump.
				Cat->GetCatMovement()->StopMovementImmediately();
				Cat->TeleportTo(There.TransformPosition(Spot.At + FVector(0.f, 0.f, 16.f)), FRotator(0.f, There.Rotator().Yaw + Spot.Way, 0.f));
				Player->SetControlRotation(FRotator(0.f, There.Rotator().Yaw + Spot.Way + Aslant, 0.f));
				Game.Run(0.4f);
				const FString What = FString::Printf(TEXT("%s, %.0f degrees aslant, %s: "), Spot.Name, Aslant, Also.IsValid() ? TEXT("sprinting") : TEXT("walking"));
				const FVector Start = There.InverseTransformPosition(Cat->GetActorLocation());
				TestTrue(What + FString::Printf(TEXT("it starts up there (%s)"), *Start.ToCompactString()), FVector::Dist(Start, Spot.At + FVector(0.f, 0.f, 16.f)) < 8.f);
				if (Also.IsValid()) { Game.Key(Also, true); }
				Game.Key(EKeys::W, true);
				float Waited = 0.f, Took = 0.f;
				FVector From = Cat->GetActorLocation();
				for (; Took < 4.f && Cat->GetCatMovement()->IsMovingOnGround(); Took += 1.f / 60.f)
				{
					Game.Run(1.f / 60.f);
					Waited += Cat->GetVelocity().Size2D() < 10.f || Cat->GetEdge()->IsHesitating() ? 1.f / 60.f : 0.f;
					From = Cat->GetActorLocation();
				}
				for (float Time = 0.f; Time < 2.f && !Cat->GetCatMovement()->IsMovingOnGround(); Time += 1.f / 60.f) { Game.Run(1.f / 60.f); }
				const float Far = FVector::Dist2D(From, Cat->GetActorLocation());
				Game.Key(EKeys::W, false);
				if (Also.IsValid()) { Game.Key(Also, false); }
				AddInfo(What + FString::Printf(TEXT("off after %.2f s, stood %.2f s, landed %.0f cm away"), Took, Waited, Far));
				TestTrue(What + FString::Printf(TEXT("it does not make a drama of it (%.2f s)"), Waited), Waited > 0.1f && Waited < 0.45f);
				TestTrue(What + FString::Printf(TEXT("it leaps well away from it (%.0f cm)"), Far), Far > 75.f && Far < 170.f);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarborBoatTest, "LimanPaws.World.Harbor.TheCatCanJumpToEveryBoatAndBack", LimanTestFlags)
bool FHarborBoatTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Boats"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(0.5f);
	const UWorld& World = *Game.Instance->GetWorld();
	APlayerController* Player = Game.Instance->GetFirstLocalPlayerController();
	ACatCharacter* Cat = Cast<ACatCharacter>(Player->GetPawn());
	int32 Boats = 0;
	for (const AStaticMeshActor* Boat : All<AStaticMeshActor>(Game))
	{
		const FVector Place = Boat->GetActorLocation();
		const UStaticMesh* Mesh = Boat->GetStaticMeshComponent()->GetStaticMesh();
		if (!Mesh || Mesh->GetName() != TEXT("SM_Boat") || Place.Z > -50.f) { continue; } // One is hauled out.
		++Boats;
		// From the quay, or from the pier if it lies beside that.
		const bool bPier = Place.X < -2100.f;
		const FVector From = bPier ? FVector(Place.X, -1100.f, 20.f) : FVector(-1440.f, Place.Y, 20.f);
		const float Yaw = (Place - From).GetSafeNormal2D().Rotation().Yaw;
		const auto Hold = [&](float Seconds) { Game.Key(EKeys::W, true); Game.Run(Seconds, [] {}, 30.f); Game.Key(EKeys::W, false); };
		TestTrue(TEXT("There is room to start from"), Cat->TeleportTo(From, FRotator(0.f, Yaw, 0.f)));
		Player->SetControlRotation(FRotator(0.f, Yaw, 0.f));
		Game.Run(0.3f, [] {}, 30.f);
		Game.Key(EKeys::W, true);
		for (int32 Frame = 0; Frame < 150 && Cat->GetActorLocation().Z > 0.f && !Cat->GetLeap()->IsLeaping(); ++Frame) { Game.Run(1.f / 30.f, [] {}, 30.f); }
		Game.Key(EKeys::W, false);
		Game.Run(1.5f, [] {}, 30.f);
		const auto IsDry = [&] { return Cat->GetCatMovement()->IsMovingOnGround() && !AWaterReturnVolume::Covers(World, Cat->GetActorLocation()); };
		const FString What = FString::Printf(TEXT("The boat at %s: "), *Place.ToCompactString());
		TestTrue(What + FString::Printf(TEXT("held on, the cat jumps aboard (it is at %s)"), *Cat->GetActorLocation().ToCompactString()),
			IsDry() && Cat->GetActorLocation().Z < 0.f && Boat->GetComponentsBoundingBox().ExpandBy(10.f).IsInsideXY(Cat->GetActorLocation()));

		Player->SetControlRotation(FRotator(0.f, Yaw + 180.f, 0.f));
		int32 Jumps = 0;
		for (; Jumps < 5 && Cat->GetActorLocation().Z < 0.f; ++Jumps) // First up on the rail, then ashore.
		{
			Hold(0.35f);
			Game.Key(EKeys::SpaceBar, true);
			Hold(0.1f);
			Game.Key(EKeys::SpaceBar, false);
			Game.Run(1.7f, [] {}, 30.f);
		}
		TestTrue(What + FString::Printf(TEXT("and back ashore in %d jumps (%s)"), Jumps, *Cat->GetActorLocation().ToCompactString()), IsDry() && Cat->GetActorLocation().Z > 0.f);
	}
	return TestEqual(TEXT("Boats in the water"), Boats, 5);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryTest, "LimanPaws.World.Harbor.StoryFromTheFirstLineToTheCatHouse", LimanTestFlags)
bool FStoryTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Story"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(0.5f);
	ALimanPlayerController* Player = Cast<ALimanPlayerController>(Game.Instance->GetFirstLocalPlayerController());
	ACatCharacter* Cat = Cast<ACatCharacter>(Player->GetPawn());
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	ULimanSaveSubsystem& Saves = Game.Get<ULimanSaveSubsystem>();

	// Everything a mission says is there.
	TestEqual(TEXT("Missions"), Missions.GetMissions().Num(), 8);
	for (const UMissionDataAsset* Mission : Missions.GetMissions())
	{
		TestTrue(FString::Printf(TEXT("%s has all its texts"), *Mission->GetName()), !Mission->Title.IsEmpty() && !Mission->Description.IsEmpty() && !Mission->Purpose.IsEmpty()
			&& Mission->Offer.Num() > 0 && Mission->Reminder.Num() > 0 && Mission->Thanks.Num() > 0);
	}

	// He sits near where the game starts, and the cat can walk up to him.
	const TArray<AMissionGiver*> Givers = All<AMissionGiver>(Game);
	UTEST_EQUAL("Someone gives missions", Givers.Num(), 1);
	AMissionGiver* Kaptan = Givers[0];
	const FVector Feet = Kaptan->GetActorLocation() - FVector(0.f, 0.f, 18.f);
	TestTrue(TEXT("close to the start"), FVector::Dist2D(Feet, Cat->GetActorLocation()) < 1200.f);
	const FWalkMap Walk(*Game.Instance->GetWorld(), Cat->GetActorLocation());
	TestTrue(TEXT("where the cat can go"), Walk.Reaches(Feet, 60.f, 20.f));
	for (const ASunnySpot* Spot : All<ASunnySpot>(Game))
	{
		TestTrue(FString::Printf(TEXT("%s can be reached"), *Spot->GetName()), Spot->GetActorLocation().Z > OnRoofs || Walk.Reaches(Spot->GetActorLocation(), 45.f, 30.f));
	}

	// Its paws are on the cushion as they are on the stones.
	const auto PawOverGround = [&]
	{
		Game.Run(0.5f);
		Cat->GetBehavior()->StopAction(); // On a cushion it lies down at once if it has been idle.
		Game.Run(1.5f);
		const FVector Paw = Cat->FindComponentByClass<UPosedMeshComponent>()->GetBoneLocation(TEXT("toes_l"));
		FHitResult Below;
		FCollisionQueryParams Exact(NAME_None, true, Cat);
		Game.Instance->GetWorld()->LineTraceSingleByChannel(Below, Paw + FVector(0.f, 0.f, 20.f), Paw - FVector(0.f, 0.f, 40.f), ECC_Visibility, Exact);
		return float(Paw.Z - Below.ImpactPoint.Z);
	};
	const FVector Start = Cat->GetActorLocation();
	const float OnStones = PawOverGround();
	const ASunnySpot* Cushion = All<ASunnySpot>(Game)[0];
	Cat->TeleportTo(Cushion->GetActorLocation() + FVector(0.f, 0.f, 24.f), FRotator::ZeroRotator);
	const float OnCushion = PawOverGround();
	TestTrue(FString::Printf(TEXT("A paw is %.1f cm over the stones and %.1f over the cushion"), OnStones, OnCushion), FMath::Abs(OnStones - OnCushion) < 1.5f);
	Cat->TeleportTo(Start, FRotator::ZeroRotator);

	const auto Visit = [&]
	{
		const FVector ToMe = (Cat->GetActorLocation() - Feet).GetSafeNormal2D();
		Cat->TeleportTo(Feet + ToMe * 75.f + FVector(0.f, 0.f, 20.f), (-ToMe).Rotation());
		Game.Run(0.4f);
		Game.Key(EKeys::T, true);
		Game.Run(0.1f);
		Game.Key(EKeys::T, false);
	};
	const auto Finish = [&](bool bYes)
	{
		FConversation& Talk = Player->GetConversation();
		for (int32 Page = 0; Page < 20 && Talk.IsOpen() && Talk.GetChoices().IsEmpty(); ++Page) { Talk.Handle(EMenuInput::Choose); }
		Talk.Handle(bYes ? EMenuInput::Choose : EMenuInput::Back);
	};
	const auto Active = [&](const TCHAR* Mission) { return Missions.GetStatus(FGameplayTag::RequestGameplayTag(Mission)) == EMissionStatus::Active; };

	Visit();
	UTEST_TRUE("T talks to him", Player->GetConversation().IsOpen());
	TestEqual(TEXT("It is him"), Player->GetConversation().GetWho().ToString(), Kaptan->DisplayName.ToString());
	TestFalse(TEXT("The harbor goes on around them"), Game.Instance->GetWorld()->IsPaused());
	const FVector Before = Cat->GetActorLocation();
	Game.Key(EKeys::W, true);
	Game.Run(1.f);
	Game.Key(EKeys::W, false);
	TestTrue(TEXT("The cat stays while he talks"), FVector::Dist2D(Before, Cat->GetActorLocation()) < 5.f);
	TestTrue(TEXT("The camera shows the two of them"), Player->GetViewTarget() != Cat);
	const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
	FHitResult Hit;
	FCollisionQueryParams Ignore;
	Ignore.AddIgnoredActor(Cat);
	Ignore.AddIgnoredActor(Kaptan);
	TestFalse(TEXT("with nothing in between"), Game.Instance->GetWorld()->LineTraceSingleByChannel(Hit, Eye, Kaptan->GetActorLocation(), ECC_Camera, Ignore));
	Finish(true);
	TestTrue(TEXT("The first mission starts"), Active(TEXT("Mission.HarborCharm")) && !Player->GetConversation().IsOpen());
	Game.Run(1.5f);
	TestTrue(TEXT("and the camera is back"), Player->GetViewTarget() == Cat);
	Game.Key(EKeys::W, true);
	Game.Run(0.5f);
	Game.Key(EKeys::W, false);
	TestTrue(TEXT("The cat can walk again"), FVector::Dist2D(Before, Cat->GetActorLocation()) > 20.f);

	const auto Tell = [&](const TCHAR* What, int32 Times)
	{
		for (int32 Time = 0; Time < Times; ++Time) { Game.Get<UGameEventSubsystem>().Broadcast({ FGameplayTag::RequestGameplayTag(What), nullptr, nullptr }); }
	};
	Visit();
	Finish(true);
	TestTrue(TEXT("There is a second one at once"), Active(TEXT("Mission.SomethingShiny")));
	Tell(TEXT("World.Event.Pet"), 10);
	Visit();
	Finish(true);
	TestTrue(TEXT("After the pets, the glasses"), Active(TEXT("Mission.Gravity")));

	// The harbor has what they ask for.
	int32 Glasses = 0, Grumpy = 0;
	for (const ABreakable* Thing : All<ABreakable>(Game)) { Glasses += Thing->EventTag == FGameplayTag::RequestGameplayTag(TEXT("World.Event.Broken.Glass")); }
	for (const AHumanCharacter* Person : All<AHumanCharacter>(Game)) { Grumpy += Person->GetMoodTrust()->bGrumpy; }
	TestTrue(FString::Printf(TEXT("Enough glasses on the tables (%d)"), Glasses), Glasses >= 8);
	Tell(TEXT("World.Event.Broken.Glass"), 8);
	Saves.Get().GiftedPeople = { TEXT("Kemal") };
	Tell(TEXT("World.Event.Trinket.Given"), 1);
	TestTrue(TEXT("One grumpy person is not enough"), Active(TEXT("Mission.SomethingShiny")) && Grumpy == 2);
	Saves.Get().GiftedPeople = { TEXT("Kemal"), TEXT("Osman") };
	Tell(TEXT("World.Event.Trinket.Given"), 1);
	Visit();
	Finish(true);
	TestTrue(TEXT("Then the last one"), Active(TEXT("Mission.GoodSpots")));

	const TArray<AShownAfter*> Houses = All<AShownAfter>(Game);
	UTEST_TRUE("There is a cat house to come", Houses.Num() > 0);
	TestTrue(TEXT("but not yet"), Houses[0]->IsHidden());
	for (const ASunnySpot* Spot : All<ASunnySpot>(Game))
	{
		Tell(*Spot->EventTag.ToString(), 1);
	}
	TestTrue(TEXT("Every spot tried: the mission is done"), Missions.GetStatus(FGameplayTag::RequestGameplayTag(TEXT("Mission.GoodSpots"))) == EMissionStatus::Complete);
	TestFalse(TEXT("and the cat house stands"), Houses[0]->IsHidden());
	Visit();
	Finish(true);
	TestTrue(TEXT("The house brings work: mice"), Active(TEXT("Mission.BazaarBandit")));

	const TArray<AMouse*> Mice = All<AMouse>(Game);
	TestTrue(FString::Printf(TEXT("Enough mice in the bazaar (%d)"), Mice.Num()), Mice.Num() >= 4);
	for (const AMouse* Mouse : Mice)
	{
		TestTrue(FString::Printf(TEXT("The cat can get to %s"), *Mouse->GetName()), Walk.Reaches(Mouse->GetActorLocation(), 60.f, 20.f));
		TestTrue(TEXT("and it has somewhere to hide"), Mouse->GetBurrowPlaces().Num() > 0);
		for (const FVector& Burrow : Mouse->GetBurrowPlaces())
		{
			TestTrue(FString::Printf(TEXT("Hiding places are along the ground (%s)"), *Burrow.ToCompactString()), FMath::IsNearlyEqual(Burrow.Z, Mouse->GetActorLocation().Z, 1.0));
		}
	}
	Tell(TEXT("World.Event.Caught.Mouse"), 4);
	Visit();
	Finish(true);
	TestTrue(TEXT("Then fish"), Active(TEXT("Mission.DeepTurquoise")));
	Tell(TEXT("World.Event.Caught.Fish"), 3);
	Visit();
	Finish(true);
	TestTrue(TEXT("and at last the feathers"), Active(TEXT("Mission.CliffsideAviator")));
	TArray<FGameplayTag> Feathers;
	for (const AFeather* Feather : All<AFeather>(Game)) { Feathers.AddUnique(Feather->EventTag); }
	TestEqual(TEXT("Five feathers hang over the town"), Feathers.Num(), 5);
	for (const FGameplayTag& Feather : Feathers)
	{
		Tell(*Feather.ToString(), 1);
	}
	Visit();
	Finish(true);
	TestFalse(TEXT("He has nothing more to ask"), Kaptan->HasNews());

	const TArray<ARivalCat*> Rivals = All<ARivalCat>(Game);
	UTEST_EQUAL("One rival", Rivals.Num(), 1);
	TestTrue(TEXT("The cat can get to him"), Walk.Reaches(Rivals[0]->GetActorLocation(), 100.f, 30.f));
	TestTrue(TEXT("Pasha has a mission of his own"), Rivals[0]->HasNews());
	Rivals[0]->WhatToSay().OnEnd(true);
	TestTrue(TEXT("Accepted"), Active(TEXT("Mission.TerritorialDispute")));
	Tell(TEXT("World.Event.Standoff.Won"), 1);
	TestFalse(TEXT("and done"), Active(TEXT("Mission.TerritorialDispute")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarborDogTest, "LimanPaws.World.Harbor.TheDogComesDownTheLaneAndGoesHome", LimanTestFlags)
bool FHarborDogTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Dog"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(0.5f);
	ACatCharacter* Cat = Cast<ACatCharacter>(Game.Instance->GetFirstLocalPlayerController()->GetPawn());
	const TArray<ADog*> Dogs = All<ADog>(Game);
	UTEST_EQUAL("A dog lies in the bazaar", Dogs.Num(), 1);
	ADog* Dog = Dogs[0];
	const FVector Home = Dog->GetActorLocation();
	Game.Run(3.f);
	TestTrue(TEXT("Nothing disturbs it at the start"), Dog->GetState() == ADog::EState::Asleep);

	Cat->SetActorLocation(Home + FVector(0.f, -320.f, 20.f));
	Game.Run(0.5f);
	Cat->GetBehavior()->RequestAction(ECatAction::Meow);
	Game.Run(2.5f);
	const float Apart = FVector::Dist2D(Dog->GetActorLocation(), Cat->GetActorLocation());
	TestTrue(FString::Printf(TEXT("It comes down the lane (%.0f cm from the cat)"), Apart), Apart < 100.f);
	Game.Run(16.f);
	TestTrue(TEXT("and goes back to sleep"), Dog->GetState() == ADog::EState::Asleep);
	TestTrue(TEXT("where it lay"), FVector::Dist2D(Home, Dog->GetActorLocation()) < 10.f);
	return true;
}

#endif
