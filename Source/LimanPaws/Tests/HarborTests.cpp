#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBehaviorComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanTags.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerStart.h"
#include "GameMapsSettings.h"
#include "Mission/MissionSubsystem.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MoodTrustComponent.h"
#include "World/RecoveryPoint.h"
#include "World/TrinketPickup.h"
#include "World/WaterReturnVolume.h"

namespace
{
	const TCHAR* HarborMap = TEXT("/Game/Maps/L_Harbor");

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
		static constexpr float StepUp = 14.f;    // cm, what the cat climbs without jumping
		static constexpr float DropDown = 120.f; // cm, a comfortable hop down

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
			while (!Open.IsEmpty() && Reached.Num() < 200000)
			{
				const FIntPoint From = Open.Pop(EAllowShrinking::No);
				const float FromGround = Reached[From];
				for (const FIntPoint Step : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
				{
					const FIntPoint To = From + Step;
					if (!Reached.Contains(To) && CanWalk(At(From, FromGround), At(To, 0.f), Ground))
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

		int32 Num() const { return Reached.Num(); }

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
				if (!FindGround(Next, Last.Z + StepUp + 30.f, OutGround) || OutGround > Last.Z + StepUp || OutGround < Last.Z - DropDown)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaterTest, "LimanPaws.World.Water.CatIsBackOnShoreInTwoSeconds", LimanTestFlags)
bool FWaterTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld = 2;
	AWaterReturnVolume* Water = Game.Spawn<AWaterReturnVolume>(FVector(5000.f, 0.f, -300.f));
	Water->FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(1500.f, 3000.f, 200.f));
	const FVector NearShore(2500.f, 100.f, 20.f);
	Game.Spawn<ARecoveryPoint>(FVector(-2500.f, 0.f, 20.f));
	Game.Spawn<ARecoveryPoint>(NearShore);
	Game.Run(0.2f);

	Game.Cat->SetActorLocation(FVector(4000.f, 0.f, -60.f)); // Just above the surface, past the edge of the floor.
	float InWater = 0.f, Lowest = 0.f;
	while (InWater < 5.f && Game.Cat->GetActorLocation().X > 3000.f)
	{
		Game.Run(1.f / 60.f);
		InWater += 1.f / 60.f;
		Lowest = FMath::Min(Lowest, float(Game.Cat->GetActorLocation().Z));
	}
	TestTrue(FString::Printf(TEXT("Back within 2 s (took %.2f)"), InWater), InWater <= 2.f);
	TestTrue(TEXT("at the nearest shore"), FVector::Dist2D(Game.Cat->GetActorLocation(), NearShore) < 5.f);
	TestTrue(FString::Printf(TEXT("having stayed near the surface (lowest %.0f)"), Lowest), Lowest > -160.f && Lowest < -90.f);
	Game.Run(0.5f);
	TestTrue(TEXT("It stands on dry land"), Game.Cat->GetCatMovement()->IsMovingOnGround());
	TestEqual(TEXT("and can walk again"), Game.SpeedAfterRunning(0.5f), 100.f, 5.f);
	TestEqual(TEXT("It keeps what it carried"), Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld, 2);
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
	TestEqual(TEXT("The play screen and the menu are up"), Game.Screen->GetNumWidgets(), 2);

	// Who and what is there.
	const TArray<AHumanCharacter*> People = All<AHumanCharacter>(Game);
	const TArray<ATrinketPickup*> Trinkets = All<ATrinketPickup>(Game);
	int32 Grumpy = 0;
	TSet<FName> Ids;
	TestEqual(TEXT("People"), People.Num(), 6);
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
	TestTrue(TEXT("It cannot walk off the map or on the water"), Walk.Num() < 100000);
	for (const AHumanCharacter* Person : People)
	{
		TestTrue(FString::Printf(TEXT("%s can be reached on foot"), *Person->DisplayName.ToString()), Walk.Reaches(Person->GetActorLocation() - FVector(0.f, 0.f, 90.f), 90.f, 20.f));
		for (const FVector& Point : Person->StrollPoints)
		{
			TestTrue(FString::Printf(TEXT("%s walks where the cat can follow"), *Person->DisplayName.ToString()),
				Walk.Reaches(Person->GetActorLocation() + Point - FVector(0.f, 0.f, 90.f), 60.f, 60.f));
		}
	}
	for (const ATrinketPickup* Trinket : Trinkets)
	{
		TestTrue(FString::Printf(TEXT("Trinket %s is a jump away at most"), *Trinket->TrinketId.ToString()), Walk.Reaches(Trinket->GetActorLocation(), 130.f, 130.f));
	}
	for (const ARecoveryPoint* Point : All<ARecoveryPoint>(Game))
	{
		TestTrue(TEXT("The cat is put back where it can walk on"), Walk.Reaches(Point->GetActorLocation(), 60.f, 60.f));
	}

	// A real key moves the cat.
	const FVector Before = Cat->GetActorLocation();
	Game.Key(EKeys::W, true);
	Game.Run(1.f);
	TestEqual(TEXT("W walks"), float(Cat->GetVelocity().Size2D()), 100.f, 5.f);
	Game.Key(EKeys::LeftShift, true);
	Game.Run(0.7f);
	TestTrue(TEXT("Shift sprints"), Cat->GetVelocity().Size2D() > 500.f);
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
	const FVector PierEnd = WalkFrom(FVector(-1300.f, -1100.f, 30.f), 180.f, 2.5f, 6.f);
	TestTrue(FString::Printf(TEXT("and runs out on the pier (ended at %s)"), *PierEnd.ToString()), PierEnd.X < -3500.f && FMath::Abs(PierEnd.Z) < 5.f);

	int32 Meows = 0;
	Game.CountEvents(LimanTags::Cat_Action_Meow, Meows);
	Game.Key(EKeys::E, true);
	Game.Run(0.1f);
	Game.Key(EKeys::E, false);
	TestEqual(TEXT("E meows"), Meows, 1);

	// The real sea gives the cat back.
	const TArray<AWaterReturnVolume*> Waters = All<AWaterReturnVolume>(Game);
	UTEST_TRUE("There is a sea", Waters.Num() > 0);
	const FBox Sea = Waters[0]->GetComponentsBoundingBox(true);
	Cat->SetActorLocation(FVector(Sea.GetCenter().X, Sea.GetCenter().Y, Sea.Max.Z + 20.f));
	Game.Run(2.2f);
	TestTrue(TEXT("The cat is out of the sea after 2 s"), Cat->GetActorLocation().Z > Sea.Max.Z && Cat->GetCatMovement()->IsMovingOnGround());

	// The mission, from its real data.
	const FGameplayTag Mission = FGameplayTag::RequestGameplayTag(TEXT("Mission.HarborCharm"));
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	UTEST_TRUE("The first mission is offered", Missions.GetStatus(Mission) == EMissionStatus::Active);
	for (int32 Pet = 0; Pet < 10; ++Pet)
	{
		TestTrue(TEXT("Not finished early"), Missions.GetStatus(Mission) == EMissionStatus::Active);
		Game.Get<UGameEventSubsystem>().Broadcast({ LimanTags::World_Event_Pet, People[0], Cat, FVector::ZeroVector, 1.f });
	}
	TestTrue(TEXT("Ten pets finish it"), Missions.GetStatus(Mission) == EMissionStatus::Complete);
	return true;
}

#endif
