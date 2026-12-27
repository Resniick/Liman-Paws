#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Interaction/InteractionComponent.h"
#include "World/Tram.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTramTest, "LimanPaws.World.Ride.TheTramStopsAndGoesOn", LimanTestFlags)
bool FTramTest::RunTest(const FString&)
{
	FCatGame Game;
	ATram* Tram = Game.Spawn<ATram>(FVector(0.f, 0.f, 100.f));
	Tram->Route = { FVector(0.f, 0.f, 100.f), FVector(1500.f, 0.f, 100.f), FVector(1500.f, 1500.f, 100.f) };
	Tram->Stops = { 0, 2 };
	Game.Cat->SetActorLocation(FVector(-10.f, -150.f, 20.f));
	Game.Cat->SetActorRotation(FRotator(0.f, 90.f, 0.f));
	Game.Run(1.f);
	TestTrue(TEXT("It waits at its stop"), Tram->IsStopped() && Tram->GetActorLocation().X < 1.f);
	TestTrue(TEXT("The button gets the cat on"), Game.Cat->GetInteraction()->Interact());
	UTEST_TRUE("It rides", Tram->GetRider() == Game.Cat);

	Game.Run(ATram::Wait + 1.5f);
	TestTrue(TEXT("Then it sets off with the cat"), !Tram->IsStopped() && Tram->GetActorLocation().X > 100.f
		&& FVector::Dist(Game.Cat->GetActorLocation(), Tram->GetActorLocation()) < 150.f);
	TestFalse(TEXT("No getting off between stops"), Tram->CanInteract(Game.Cat));

	Game.Run(9.f, [] {}, 30.f);
	TestTrue(FString::Printf(TEXT("Round the corner to the other stop (%s)"), *Tram->GetActorLocation().ToCompactString()),
		Tram->IsStopped() && FVector::Dist(Tram->GetActorLocation(), Tram->Route[2]) < 1.f);
	TestTrue(TEXT("Where one can get off"), Tram->CanInteract(Game.Cat));
	Tram->Interact(Game.Cat);
	Game.Run(1.f);
	TestTrue(TEXT("onto the ground"), !Game.Cat->IsSettled() && Game.Cat->GetCatMovement()->IsMovingOnGround());

	Game.Run(ATram::Wait + 12.f, [] {}, 30.f);
	TestTrue(TEXT("And it goes back"), FVector::Dist(Tram->GetActorLocation(), Tram->Route[2]) > 500.f);
	return true;
}

#endif
