#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatSwimComponent.h"
#include "Components/BoxComponent.h"
#include "Core/LimanTags.h"
#include "Interaction/InteractionComponent.h"
#include "World/Feather.h"
#include "World/HangGlider.h"
#include "World/Updraft.h"
#include "World/WaterReturnVolume.h"

namespace LimanGliderTest
{
	/** A glider on a long field, or on a high ledge over it, with the cat beside it. */
	struct FGliderGame : FCatGame
	{
		AHangGlider* Glider = nullptr;

		explicit FGliderGame(float Ledge = 0.f)
		{
			SpawnBox(FVector(12000.f, 0.f, -50.f), FVector(24000.f, 8000.f, 100.f));
			if (Ledge > 0.f)
			{
				SpawnBox(FVector(0.f, 0.f, Ledge - 50.f), FVector(1600.f, 400.f, 100.f)); // Ends at x = 800.
			}
			Glider = Spawn<AHangGlider>(FVector(-150.f, 0.f, Ledge + 60.f));
			Cat->SetActorLocation(FVector(-220.f, 0.f, Ledge + 20.f));
			Cat->SetActorRotation(FRotator::ZeroRotator);
			Run(0.5f);
		}

		float Height() const { return Glider->GetActorLocation().Z; }

		void Keys(float Right, float Forward, float Seconds)
		{
			Cat->Push(FVector2D(Right, Forward));
			Run(Seconds);
			Cat->Push(FVector2D::ZeroVector);
		}

		/** Puts it on, runs and jumps. */
		void TakeOff()
		{
			Glider->GetOn(*Cat);
			Cat->GetCatMovement()->bWantsToSprint = true;
			Run(1.f, [this] { Cat->AddMovementInput(FVector::ForwardVector); });
			Cat->Jump();
			Run(0.6f, [this] { Cat->AddMovementInput(FVector::ForwardVector); });
			Cat->GetCatMovement()->bWantsToSprint = false;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGliderWornTest, "LimanPaws.World.Glider.TheCatWearsItAndWalksAbout", LimanTestFlags)
bool FGliderWornTest::RunTest(const FString&)
{
	LimanGliderTest::FGliderGame Game;
	TestTrue(TEXT("The button puts it on"), Game.Cat->GetInteraction()->Interact());
	UTEST_TRUE("The cat wears it", Game.Glider->GetRider() == Game.Cat && !Game.Glider->IsFlying());
	TestFalse(TEXT("and is on its own feet"), Game.Cat->IsSettled());
	const float From = Game.Cat->GetActorLocation().X;
	Game.Run(2.f, [&] { Game.Cat->AddMovementInput(FVector::ForwardVector); });
	TestTrue(TEXT("It walks"), Game.Cat->GetActorLocation().X > From + 120.f);
	TestTrue(TEXT("with the glider"), FVector::Dist(Game.Cat->GetActorLocation(), Game.Glider->GetActorLocation()) < 80.f);

	Game.Run(1.f);
	Game.Cat->Jump();
	bool bFlew = false;
	Game.Run(2.f, [&] { bFlew |= Game.Glider->IsFlying(); });
	TestFalse(TEXT("Hopping on the spot is not enough to fly"), bFlew);

	Game.Run(0.5f);
	TestTrue(TEXT("The button takes it off"), Game.Cat->GetInteraction()->Interact() && Game.Glider->GetRider() == nullptr);
	const FVector Laid = Game.Glider->GetActorLocation();
	Game.Run(3.f);
	TestTrue(TEXT("It lies where it was taken off"), FVector::Dist(Laid, Game.Glider->GetActorLocation()) < 1.f);
	Game.Cat->TeleportTo(FVector(9000.f, 0.f, 20.f), FRotator::ZeroRotator);
	Game.Run(AHangGlider::Waits + 1.f, [] {}, 30.f);
	TestTrue(TEXT("Left behind, it is back at its place"), FVector::Dist(Game.Glider->GetActorLocation(), FVector(-150.f, 0.f, 60.f)) < 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGliderTakeOffTest, "LimanPaws.World.Glider.ARunningJumpTakesOffFromFlatGround", LimanTestFlags)
bool FGliderTakeOffTest::RunTest(const FString&)
{
	LimanGliderTest::FGliderGame Game;
	Game.TakeOff();
	UTEST_TRUE("It flies", Game.Glider->IsFlying() && Game.Cat->IsSettled());
	float Top = 0.f;
	Game.Run(3.f, [&] { Top = FMath::Max(Top, Game.Height()); });
	TestTrue(FString::Printf(TEXT("up to the height of a house's first floor (%.0f)"), Top), Top > 350.f && Top < 1200.f);
	TestTrue(TEXT("with the cat"), FVector::Dist(Game.Cat->GetActorLocation(), Game.Glider->GetActorLocation()) < 80.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGliderFlightTest, "LimanPaws.World.Glider.ItFliesAndSinksSlowly", LimanTestFlags)
bool FGliderFlightTest::RunTest(const FString&)
{
	LimanGliderTest::FGliderGame Game(4000.f);
	Game.TakeOff();
	UTEST_TRUE("It flies", Game.Glider->IsFlying());
	Game.Run(4.f);
	const FVector From = Game.Glider->GetActorLocation();
	Game.Run(3.f);
	const FVector Now = Game.Glider->GetActorLocation();
	TestTrue(FString::Printf(TEXT("Some nine meters a second (%.0f in 3 s)"), Now.X - From.X), Now.X - From.X > 2200.f && Now.X - From.X < 3200.f);
	TestTrue(FString::Printf(TEXT("sinking gently (%.0f in 3 s)"), From.Z - Now.Z), Now.Z < From.Z && Now.Z > From.Z - 600.f);

	const float Before = Game.Height();
	Game.Keys(0.f, 1.f, 2.f);
	TestTrue(FString::Printf(TEXT("W puts the nose down: faster (%.0f)"), Game.Glider->GetSpeed()), Game.Glider->GetSpeed() > 1200.f);
	TestTrue(FString::Printf(TEXT("and lower (%.0f)"), Before - Game.Height()), Before - Game.Height() > 500.f);
	const float Low = Game.Height();
	Game.Keys(0.f, -1.f, 1.2f);
	TestTrue(FString::Printf(TEXT("S pulls out of it, and speed becomes height (%.0f)"), Game.Height() - Low), Game.Height() > Low + 80.f);

	Game.Run(1.f);
	Game.Keys(-1.f, 0.f, 2.f);
	TestTrue(FString::Printf(TEXT("A leans it to the left (%.0f)"), Game.Glider->GetActorRotation().Yaw), Game.Glider->GetActorRotation().Yaw < -25.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGliderUpdraftTest, "LimanPaws.World.Glider.WarmAirLiftsItAndFeathersAreCaught", LimanTestFlags)
bool FGliderUpdraftTest::RunTest(const FString&)
{
	LimanGliderTest::FGliderGame Game(2000.f);
	int32 Caught = 0;
	Game.CountEvents(LimanTags::World_Event_Feather_Quay, Caught);
	Game.TakeOff();
	UTEST_TRUE("It flies", Game.Glider->IsFlying());
	Game.Run(2.5f);
	const FVector Here = Game.Glider->GetActorLocation();
	AUpdraft* Air = Game.Spawn<AUpdraft>(FVector(Here.X + 1200.f, 0.f, 100.f));
	Air->Radius = 1200.f;
	Air->Height = 6000.f;
	AFeather* Feather = Game.Spawn<AFeather>(Here + FVector(400.f, 0.f, 0.f));
	Feather->EventTag = LimanTags::World_Event_Feather_Quay;
	Game.Run(2.f);
	TestEqual(TEXT("Flying through a feather catches it"), Caught, 1);
	TestTrue(TEXT("and it is gone"), Feather->IsTaken());
	TestTrue(FString::Printf(TEXT("Warm air lifts it (%.0f)"), Game.Height() - Here.Z), Game.Height() > Here.Z + 250.f);

	Game.Glider->Interact(Game.Cat);
	Game.Run(0.5f);
	TestTrue(TEXT("Let go in the air, it is back at its place"), FVector::Dist(Game.Glider->GetActorLocation(), FVector(-150.f, 0.f, 2060.f)) < 5.f);
	TestFalse(TEXT("and the feather is there again"), Feather->IsTaken());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGliderLandTest, "LimanPaws.World.Glider.ItTouchesDownSoftlyAtARun", LimanTestFlags)
bool FGliderLandTest::RunTest(const FString&)
{
	LimanGliderTest::FGliderGame Game(900.f);
	Game.TakeOff();
	UTEST_TRUE("It flies", Game.Glider->IsFlying());
	float Sink = 0.f, Speed = 0.f, Last = Game.Height();
	FVector Down = FVector::ZeroVector;
	for (int32 Tick = 0; Tick < 60 * 30 && Game.Glider->IsFlying(); ++Tick)
	{
		Speed = Game.Glider->GetSpeed();
		Game.Run(1.f / 60.f);
		Sink = FMath::Lerp(Sink, (Last - Game.Height()) * 60.f, 0.2f);
		Last = Game.Height();
		Down = Game.Cat->GetActorLocation();
	}
	UTEST_FALSE("It comes down", Game.Glider->IsFlying());
	TestTrue(FString::Printf(TEXT("softly (%.0f cm/s down, %.0f ahead)"), Sink, Speed), Sink < 110.f && Speed < 620.f);
	TestTrue(TEXT("onto its own feet, with the glider still on"), !Game.Cat->IsSettled() && Game.Glider->GetRider() == Game.Cat);
	Game.Run(2.f);
	TestTrue(FString::Printf(TEXT("It runs on for a few steps and stops (%.0f)"), Game.Cat->GetActorLocation().X - Down.X),
		Game.Cat->GetActorLocation().X > Down.X + 80.f && Game.Cat->GetVelocity().Size2D() < 10.f && Game.Cat->GetCatMovement()->IsMovingOnGround());

	Game.Cat->GetCatMovement()->bWantsToSprint = true;
	Game.Run(0.8f, [&] { Game.Cat->AddMovementInput(FVector::ForwardVector); });
	Game.Cat->Jump();
	Game.Run(0.6f, [&] { Game.Cat->AddMovementInput(FVector::ForwardVector); });
	TestTrue(TEXT("and can take off again from there"), Game.Glider->IsFlying());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGliderSplashTest, "LimanPaws.World.Glider.IntoTheSeaMeansASwim", LimanTestFlags)
bool FGliderSplashTest::RunTest(const FString&)
{
	LimanGliderTest::FGliderGame Game(1600.f);
	AWaterReturnVolume* Water = Game.Spawn<AWaterReturnVolume>(FVector(13000.f, 0.f, 700.f));
	Water->FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(12000.f, 4000.f, 200.f)); // Its top at 900.
	Game.TakeOff();
	Game.Keys(0.f, 1.f, 9.f);
	TestTrue(TEXT("It swims"), Game.Cat->GetSwim()->IsSwimming() && Game.Glider->GetRider() == nullptr);
	return true;
}

#endif
