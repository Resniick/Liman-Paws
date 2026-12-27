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
	/** A glider on a high ledge over flat ground, with the cat beside it. */
	struct FGliderGame : FCatGame
	{
		AHangGlider* Glider = nullptr;

		FGliderGame()
		{
			SpawnBox(FVector(0.f, 0.f, 1950.f), FVector(400.f, 400.f, 100.f)); // The ledge, with its top at 2000.
			Glider = Spawn<AHangGlider>(FVector(150.f, 0.f, 2060.f));
			Cat->SetActorLocation(FVector(80.f, 0.f, 2020.f));
			Cat->SetActorRotation(FRotator::ZeroRotator);
			Run(0.5f);
		}

		float Height() const { return Glider->GetActorLocation().Z; }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGliderFlightTest, "LimanPaws.World.Glider.ItFliesAndSinksSlowly", LimanTestFlags)
bool FGliderFlightTest::RunTest(const FString&)
{
	LimanGliderTest::FGliderGame Game;
	const FVector Home = Game.Glider->GetActorLocation();
	TestTrue(TEXT("The button takes it"), Game.Cat->GetInteraction()->Interact());
	UTEST_TRUE("The cat hangs on", Game.Glider->GetRider() == Game.Cat);
	Game.Run(3.f);
	const FVector Now = Game.Glider->GetActorLocation();
	TestTrue(FString::Printf(TEXT("Some nine meters a second (%s)"), *Now.ToCompactString()), Now.X > Home.X + 2200.f && Now.X < Home.X + 3200.f);
	TestTrue(TEXT("sinking gently"), Now.Z < Home.Z && Now.Z > Home.Z - 500.f);
	TestTrue(TEXT("with the cat"), FVector::Dist(Game.Cat->GetActorLocation(), Now) < 80.f);

	const float Before = Game.Height();
	Game.Cat->GetCatMovement()->bWantsToStalk = true;
	Game.Run(2.f);
	TestTrue(TEXT("The stalk button dives: faster"), Game.Glider->GetSpeed() > 1200.f);
	TestTrue(TEXT("and lower"), Before - Game.Height() > 700.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGliderUpdraftTest, "LimanPaws.World.Glider.WarmAirLiftsItAndFeathersAreCaught", LimanTestFlags)
bool FGliderUpdraftTest::RunTest(const FString&)
{
	LimanGliderTest::FGliderGame Game;
	AUpdraft* Air = Game.Spawn<AUpdraft>(FVector(900.f, 0.f, 1000.f));
	Air->Radius = 600.f;
	Air->Height = 3000.f;
	AFeather* Feather = Game.Spawn<AFeather>(FVector(500.f, 0.f, 2090.f));
	Feather->EventTag = LimanTags::World_Event_Feather_Quay;
	int32 Caught = 0;
	Game.CountEvents(LimanTags::World_Event_Feather_Quay, Caught);

	Game.Glider->GetOn(*Game.Cat);
	Game.Run(1.4f);
	TestEqual(TEXT("Flying through a feather catches it"), Caught, 1);
	TestTrue(TEXT("and it is gone"), Feather->IsTaken());
	TestTrue(FString::Printf(TEXT("Warm air lifts it (%.0f)"), Game.Height()), Game.Height() > 2250.f);

	Game.Glider->GetOff();
	Game.Run(0.5f);
	TestTrue(TEXT("Back on its ledge"), FVector::Dist(Game.Glider->GetActorLocation(), FVector(150.f, 0.f, 2060.f)) < 5.f);
	TestFalse(TEXT("and the feather is there again"), Feather->IsTaken());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGliderLandTest, "LimanPaws.World.Glider.LandingPutsItBack", LimanTestFlags)
bool FGliderLandTest::RunTest(const FString&)
{
	LimanGliderTest::FGliderGame Game;
	Game.SpawnBox(FVector(10000.f, 0.f, -50.f), FVector(20000.f, 4000.f, 100.f)); // A long field below, its top at 0.
	Game.Glider->GetOn(*Game.Cat);
	Game.Cat->GetCatMovement()->bWantsToStalk = true;
	Game.Run(9.f);
	TestTrue(TEXT("Down on the ground it lets go"), Game.Glider->GetRider() == nullptr && !Game.Cat->IsSettled());
	TestTrue(TEXT("and is back on its ledge"), FVector::Dist(Game.Glider->GetActorLocation(), FVector(150.f, 0.f, 2060.f)) < 5.f);
	TestTrue(FString::Printf(TEXT("with the cat standing where it came down (%s)"), *Game.Cat->GetActorLocation().ToCompactString()),
		Game.Cat->GetCatMovement()->IsMovingOnGround() && Game.Cat->GetActorLocation().Z < 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGliderSplashTest, "LimanPaws.World.Glider.IntoTheSeaMeansASwim", LimanTestFlags)
bool FGliderSplashTest::RunTest(const FString&)
{
	LimanGliderTest::FGliderGame Game;
	AWaterReturnVolume* Water = Game.Spawn<AWaterReturnVolume>(FVector(10000.f, 0.f, 700.f));
	Water->FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(9000.f, 3000.f, 200.f)); // Its top at 900.
	Game.Glider->GetOn(*Game.Cat);
	Game.Cat->GetCatMovement()->bWantsToStalk = true;
	Game.Run(5.f);
	TestTrue(TEXT("It swims"), Game.Cat->GetSwim()->IsSwimming() && Game.Glider->GetRider() == nullptr);
	return true;
}

#endif
