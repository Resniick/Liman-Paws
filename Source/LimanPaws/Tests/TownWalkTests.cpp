#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cat/CatCharacter.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatSwimComponent.h"
#include "Core/LimanPlayerController.h"
#include "EngineUtils.h"
#include "Interaction/InteractionComponent.h"
#include "World/Car.h"
#include "World/HangGlider.h"
#include "World/Traffic.h"
#include "World/Tram.h"

namespace LimanWalk
{
	/** The harbor with its cat, which is led from place to place. */
	struct FWalk : FTestGame
	{
		ACatCharacter* Cat = nullptr;

		FWalk()
			: FTestGame(TEXT("Walk"))
		{
			if (OpenMap(TEXT("/Game/Maps/L_Harbor?Play")))
			{
				Run(0.5f);
				Cat = Cast<ACatCharacter>(Instance->GetFirstLocalPlayerController()->GetPawn());
			}
		}

		void Put(const FVector& At)
		{
			Cat->TeleportTo(At, FRotator::ZeroRotator, false, true);
			Run(0.6f, [] {}, 30.f);
		}

		/** Walks in a straight line towards a place. True if it got within 30 cm of it on the map. */
		bool GoTo(const FVector2D& To, float Seconds = 8.f)
		{
			for (int32 Tick = 0; Tick < Seconds * 30.f; ++Tick)
			{
				const FVector2D Left = To - FVector2D(Cat->GetActorLocation());
				if (Left.Size() < 30.f)
				{
					return true;
				}
				Run(1.f / 30.f, [this, Left] { Cat->AddMovementInput(FVector(Left.GetSafeNormal(), 0.f)); }, 30.f);
			}
			return false;
		}

		FString Where() const { return Cat->GetActorLocation().ToCompactString(); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLaunchTest, "LimanPaws.World.Town.TheGliderGetsOffTheMountain", LimanTestFlags)
bool FLaunchTest::RunTest(const FString&)
{
	LimanWalk::FWalk Walk;
	UTEST_NOT_NULL("The cat", Walk.Cat);
	TActorIterator<AHangGlider> Glider(Walk.Instance->GetWorld());
	UTEST_TRUE("There is a glider", bool(Glider));
	// Behind it, facing the way it points.
	Walk.Put(Glider->GetActorLocation() + FVector(90.f, 0.f, -20.f));
	Walk.Cat->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	Walk.Run(0.5f);
	TestTrue(TEXT("The button puts it on"), Walk.Cat->GetInteraction()->Interact() && Glider->GetRider() == Walk.Cat && !Glider->IsFlying());
	Walk.Cat->GetCatMovement()->bWantsToSprint = true;
	const auto Ahead = [&] { Walk.Cat->AddMovementInput(FVector(-1.f, 0.f, 0.f)); };
	Walk.Run(0.9f, Ahead);
	Walk.Cat->Jump();
	Walk.Run(0.6f, Ahead);
	Walk.Cat->GetCatMovement()->bWantsToSprint = false;
	TestTrue(FString::Printf(TEXT("A running jump takes off (%s)"), *Walk.Where()), Glider->IsFlying());
	Walk.Run(5.f);
	TestTrue(FString::Printf(TEXT("Five seconds later it still flies, out over the town (%s)"), *Glider->GetActorLocation().ToCompactString()),
		Glider->IsFlying() && Glider->GetActorLocation().X < 9500.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTramLineTest, "LimanPaws.World.Town.TheTramTakesTheCatToEveryStop", LimanTestFlags)
bool FTramLineTest::RunTest(const FString&)
{
	LimanWalk::FWalk Walk;
	UTEST_NOT_NULL("The cat", Walk.Cat);
	TActorIterator<ATram> Tram(Walk.Instance->GetWorld());
	UTEST_TRUE("There is a tram", bool(Tram));
	const auto Aboard = [&] { return Tram->GetActorTransform().InverseTransformPosition(Walk.Cat->GetActorLocation()); };
	Walk.Put(Tram->GetActorTransform().TransformPosition(FVector(0.f, 0.f, ATram::Floor + 18.f)));
	for (int32 Stop = 1; Stop < Tram->Stops.Num(); ++Stop)
	{
		for (int32 Second = 0; Second < 30 && Tram->IsStopped(); ++Second) { Walk.Run(1.f, [] {}, 30.f); }
		for (int32 Second = 0; Second < 150 && !Tram->IsStopped(); ++Second) { Walk.Run(1.f, [] {}, 30.f); }
		UTEST_EQUAL("It gets to every stop", Tram->GetStop(), Stop);
		TestTrue(FString::Printf(TEXT("with the cat standing on its floor (stop %d, %s)"), Stop, *Aboard().ToCompactString()),
			Walk.Cat->GetMovementBase() == Tram->Body && FVector2D(Aboard()).Size() < 60.f);
	}
	const FVector2D Off(Tram->GetActorTransform().TransformPosition(FVector(0.f, 200.f, 0.f)));
	TestTrue(FString::Printf(TEXT("It walks off (%s)"), *Walk.Where()), Walk.GoTo(Off, 4.f) && (Walk.Run(0.6f, [] {}, 30.f), Walk.Cat->GetCatMovement()->IsMovingOnGround()) && Walk.Cat->GetMovementBase() != Tram->Body);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWindowTest, "LimanPaws.World.Town.InAtTheWindowAndOutAgain", LimanTestFlags)
bool FWindowTest::RunTest(const FString&)
{
	LimanWalk::FWalk Walk;
	UTEST_NOT_NULL("The cat", Walk.Cat);
	APlayerController* Player = Walk.Instance->GetFirstLocalPlayerController();
	const FVector2D House(7800.f, 5500.f);
	// Forward held, and a jump whenever it stands still in front of something.
	const auto Jump = [&](float Yaw, int32 Times, TFunctionRef<bool()> There)
	{
		Player->SetControlRotation(FRotator(0.f, Yaw, 0.f));
		const auto Hold = [&](float Seconds) { Walk.Key(EKeys::W, true); Walk.Run(Seconds, [] {}, 30.f); Walk.Key(EKeys::W, false); };
		for (int32 Jumped = 0; Jumped < Times && !There(); ++Jumped)
		{
			Hold(0.35f);
			Walk.Key(EKeys::SpaceBar, true);
			Hold(0.1f);
			Walk.Key(EKeys::SpaceBar, false);
			Walk.Run(1.7f, [] {}, 30.f);
		}
		return There();
	};
	const auto Inside = [&] { const FVector At = Walk.Cat->GetActorLocation(); return At.Y > House.Y - 225.f && At.Y < House.Y + 225.f && FMath::Abs(At.X - House.X) < 280.f; };

	Walk.Put(FVector(House.X, House.Y - 420.f, 330.f));
	TestFalse(TEXT("It starts outside"), Inside());
	TestTrue(FString::Printf(TEXT("Up by the crate and in at the window (%s)"), *Walk.Where()), Jump(90.f, 6, Inside));
	Walk.Run(1.f, [] {}, 30.f);
	TestTrue(FString::Printf(TEXT("and it can get out again (%s)"), *Walk.Where()), Jump(-90.f, 8, [&] { return Walk.Cat->GetActorLocation().Y < House.Y - 280.f; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrackTest, "LimanPaws.World.Town.ThroughTheCrackToTheClub", LimanTestFlags)
bool FCrackTest::RunTest(const FString&)
{
	LimanWalk::FWalk Walk;
	UTEST_NOT_NULL("The cat", Walk.Cat);
	const FVector2D Peak(12500.f, 3500.f), Way(-0.7071f, 0.7071f); // towards the crack
	const FVector2D Outside = Peak + Way * 3050.f;
	Walk.Put(FVector(Outside.X, Outside.Y, 330.f));
	TestTrue(FString::Printf(TEXT("In between the bushes and down the tunnel (%s)"), *Walk.Where()), Walk.GoTo(Peak + Way * 1500.f, 20.f) && Walk.GoTo(Peak + Way * 400.f, 20.f));
	TestTrue(TEXT("onto the dance floor"), FVector2D::Distance(FVector2D(Walk.Cat->GetActorLocation()), Peak) < 450.f);
	TestTrue(FString::Printf(TEXT("and out again (%s)"), *Walk.Where()), Walk.GoTo(Peak + Way * 1500.f, 20.f) && Walk.GoTo(Outside, 25.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoadTest, "LimanPaws.World.Town.ByCarToTheCity", LimanTestFlags)
bool FRoadTest::RunTest(const FString&)
{
	LimanWalk::FWalk Walk;
	UTEST_NOT_NULL("The cat", Walk.Cat);
	TActorIterator<ACar> Car(Walk.Instance->GetWorld());
	UTEST_TRUE("There is a car", bool(Car));
	const auto Beside = [&] { return Car->GetActorTransform().InverseTransformPosition(Walk.Cat->GetActorLocation()); };
	const auto Tap = [&](const FKey& Key) { Walk.Key(Key, true); Walk.Run(0.1f, [] {}, 30.f); Walk.Key(Key, false); Walk.Run(0.3f, [] {}, 30.f); };
	Walk.Put(Car->GetActorTransform().TransformPosition(FVector(0.f, -110.f, 0.f)));
	Walk.Cat->SetActorRotation(FRotator(0.f, Car->GetActorRotation().Yaw + 90.f, 0.f));
	Walk.Run(0.3f, [] {}, 30.f);
	Tap(EKeys::T);
	UTEST_TRUE(FString::Printf(TEXT("The button beside it gets the cat in (%s)"), *Beside().ToCompactString()), Car->GetRider() == Walk.Cat);
	Tap(EKeys::T);
	TestTrue(FString::Printf(TEXT("and out, beside it rather than under it (%s)"), *Beside().ToCompactString()), Car->GetRider() == nullptr && (FMath::Abs(Beside().Y) > 80.f || FMath::Abs(Beside().X) > 175.f));
	Tap(EKeys::T);
	UTEST_TRUE("and in again", Car->GetRider() == Walk.Cat);

	// Along the road with the real keys, as a player steers: a tap to the left, a tap to the right.
	TActorIterator<ATraffic> Traffic(Walk.Instance->GetWorld());
	UTEST_TRUE("There is a road", bool(Traffic) && Traffic->Route.Num() > 10);
	const TArray<FVector>& Road = Traffic->Route;
	int32 Next = 0, Steering = 0;
	for (int32 Index = 1; Index < Road.Num(); ++Index)
	{
		if (FVector::Dist2D(Road[Index], Car->GetActorLocation()) < FVector::Dist2D(Road[Next], Car->GetActorLocation())) { Next = Index; }
	}
	float Furthest = 0.f; // cm from the middle of the road
	Walk.Key(EKeys::W, true);
	for (int32 Tick = 0; Tick < 60 * 30 && Car->GetActorLocation().Y < 27500.f; ++Tick)
	{
		const FVector Here = Car->GetActorLocation();
		while (Next + 2 < Road.Num() && FVector::Dist2D(Road[Next], Here) < 1100.f) { ++Next; }
		const FVector Along = (Road[Next + 1] - Road[Next]).GetSafeNormal2D(), Lane = Road[Next] + FVector(-Along.Y, Along.X, 0.f) * Traffic->Lanes.Y;
		const float Off = FRotator::NormalizeAxis((Lane - Here).Rotation().Yaw - Car->GetActorRotation().Yaw);
		const int32 Wanted = Off > 3.f ? 1 : Off < -3.f ? -1 : 0;
		if (Wanted != Steering)
		{
			if (Steering) { Walk.Key(Steering > 0 ? EKeys::D : EKeys::A, false); }
			if (Wanted) { Walk.Key(Wanted > 0 ? EKeys::D : EKeys::A, true); }
			Steering = Wanted;
		}
		Walk.Run(1.f / 30.f, [] {}, 30.f);
		if (Tick > 90) { Furthest = FMath::Max(Furthest, FMath::Abs(float(FVector::DotProduct(Here - Road[Next], FVector(-Along.Y, Along.X, 0.f))))); }
	}
	Walk.Key(EKeys::W, false);
	TestTrue(FString::Printf(TEXT("Up the road to the city (%s)"), *Car->GetActorLocation().ToCompactString()), Car->GetActorLocation().Y >= 27500.f);
	TestTrue(FString::Printf(TEXT("without leaving it (%.0f cm from its middle)"), Furthest), Furthest < 1100.f);
	Car->GetOff();
	Walk.Run(1.f, [] {}, 30.f);
	TestTrue(FString::Printf(TEXT("where the cat gets out (%s)"), *Walk.Where()), Walk.Cat->GetCatMovement()->IsMovingOnGround() && Walk.Cat->GetActorLocation().Y > 26000.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLighthouseTest, "LimanPaws.World.Town.TheCatSwimsToTheLighthouseAndClimbsIt", LimanTestFlags)
bool FLighthouseTest::RunTest(const FString&)
{
	LimanWalk::FWalk Walk;
	UTEST_NOT_NULL("The cat", Walk.Cat);
	const FVector2D Isle(-9500.f, -4000.f), Tower = Isle + FVector2D(-150.f, 0.f);

	Walk.Put(FVector(Isle.X + 1500.f, Isle.Y, -80.f));
	TestTrue(TEXT("It swims off the island"), Walk.Cat->GetSwim()->IsSwimming());
	TestTrue(TEXT("It gets to the island"), Walk.GoTo(Isle + FVector2D(700.f, 0.f), 12.f));
	TestTrue(FString::Printf(TEXT("and walks ashore (%s)"), *Walk.Where()), !Walk.Cat->GetSwim()->IsSwimming() && Walk.Cat->GetCatMovement()->IsMovingOnGround());

	TestTrue(FString::Printf(TEXT("In at the door (%s)"), *Walk.Where()), Walk.GoTo(Tower + FVector2D(330.f, 0.f)) && Walk.GoTo(Tower + FVector2D(150.f, 0.f)));
	for (int32 Step = 0; Step <= 60; Step += 2)
	{
		const float Angle = FMath::DegreesToRadians(30.f + Step * 9.f);
		if (!Walk.GoTo(Tower + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 145.f, 3.f))
		{
			AddError(FString::Printf(TEXT("Stuck on the stair at step %d (%s)"), Step, *Walk.Where()));
			return true;
		}
	}
	const float Out = FMath::DegreesToRadians(235.f);
	Walk.GoTo(Tower + FVector2D(FMath::Cos(Out), FMath::Sin(Out)) * 200.f, 4.f);
	TestTrue(FString::Printf(TEXT("Up on the gallery (%s)"), *Walk.Where()), Walk.Cat->GetActorLocation().Z > 680.f && Walk.Cat->GetCatMovement()->IsMovingOnGround());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBeachTest, "LimanPaws.World.Town.OverTheBridgeToTheBeach", LimanTestFlags)
bool FBeachTest::RunTest(const FString&)
{
	LimanWalk::FWalk Walk;
	UTEST_NOT_NULL("The cat", Walk.Cat);
	Walk.Put(FVector(-800.f, -5850.f, 30.f));
	TestTrue(FString::Printf(TEXT("Over the river (%s)"), *Walk.Where()), Walk.GoTo(FVector2D(-800.f, -7100.f), 20.f));
	TestTrue(TEXT("on dry feet"), !Walk.Cat->GetSwim()->IsSwimming() && Walk.Cat->GetActorLocation().Z > 0.f);
	TestTrue(FString::Printf(TEXT("Across the sand (%s)"), *Walk.Where()), Walk.GoTo(FVector2D(-600.f, -8500.f), 30.f));
	TestTrue(TEXT("Into the sea"), Walk.GoTo(FVector2D(-2400.f, -8500.f), 30.f));
	TestTrue(TEXT("where it swims"), Walk.Cat->GetSwim()->IsSwimming());
	TestTrue(TEXT("and back"), Walk.GoTo(FVector2D(-600.f, -8500.f), 30.f));
	TestTrue(FString::Printf(TEXT("onto the sand (%s)"), *Walk.Where()), !Walk.Cat->GetSwim()->IsSwimming() && Walk.Cat->GetCatMovement()->IsMovingOnGround());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMountainTest, "LimanPaws.World.Town.ThePathGoesUpTheMountain", LimanTestFlags)
bool FMountainTest::RunTest(const FString&)
{
	LimanWalk::FWalk Walk;
	UTEST_NOT_NULL("The cat", Walk.Cat);
	Walk.Put(FVector(4900.f, 700.f, 330.f));
	Walk.Cat->GetCatMovement()->bWantsToHurry = true;
	TestTrue(FString::Printf(TEXT("Out between the houses (%s)"), *Walk.Where()), Walk.GoTo(FVector2D(6600.f, 700.f), 20.f));
	TestTrue(FString::Printf(TEXT("along the upper quarter (%s)"), *Walk.Where()), Walk.GoTo(FVector2D(7800.f, 1900.f), 20.f) && Walk.GoTo(FVector2D(7800.f, 3500.f), 20.f));
	TestTrue(FString::Printf(TEXT("to the foot of the path (%s)"), *Walk.Where()), Walk.GoTo(FVector2D(7600.f, 3500.f), 20.f) && Walk.GoTo(FVector2D(7600.f, 1900.f), 20.f) && Walk.GoTo(FVector2D(9450.f, 1900.f), 25.f) && Walk.GoTo(FVector2D(9450.f, 3500.f), 25.f));
	for (int32 Part = 0; Part <= 50; ++Part)
	{
		const float Share = Part / 50.f, Angle = UE_PI + 4.f * UE_PI * Share, Radius = 2800.f - 2300.f * Share;
		if (!Walk.GoTo(FVector2D(12500.f, 3500.f) + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius, 25.f))
		{
			AddError(FString::Printf(TEXT("Stuck on the path at %d of 50 (%s)"), Part, *Walk.Where()));
			return true;
		}
	}
	TestTrue(FString::Printf(TEXT("On top, at the glider (%s)"), *Walk.Where()), Walk.GoTo(FVector2D(12150.f, 3500.f), 15.f) && Walk.Cat->GetActorLocation().Z > 2600.f);
	return true;
}

#endif
