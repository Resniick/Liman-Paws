#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animals/Seagull.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGullTest, "LimanPaws.Animals.Seagull.TakesOffAndComesBack", LimanTestFlags)
bool FGullTest::RunTest(const FString&)
{
	FCatGame Game;
	const FVector Home(600.f, 0.f, 12.f);
	ASeagull* Gull = Game.Spawn<ASeagull>(Home);
	Game.Cat->SetActorLocation(FVector(0.f, 0.f, 20.f));
	Game.Run(3.f);
	TestTrue(TEXT("Left alone it potters about its place"), !Gull->IsFlying() && FVector::Dist2D(Gull->GetActorLocation(), Home) < ASeagull::Roam + 1.f);

	Game.Cat->SetActorLocation(Gull->GetActorLocation() + FVector(-180.f, 0.f, 8.f));
	Game.Run(2.f);
	TestTrue(FString::Printf(TEXT("The cat comes near and it is off (%s)"), *Gull->GetActorLocation().ToCompactString()),
		Gull->IsFlying() && Gull->GetActorLocation().Z > 150.f);

	Game.Cat->SetActorLocation(FVector(-2000.f, 0.f, 20.f));
	Game.Run(30.f, [] {}, 30.f);
	TestTrue(FString::Printf(TEXT("When the cat has gone it lands where it was (%s)"), *Gull->GetActorLocation().ToCompactString()),
		!Gull->IsFlying() && FVector::Dist(Gull->GetActorLocation(), Home) < ASeagull::Roam + 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSneakTest, "LimanPaws.Animals.Seagull.ACreepingCatGetsCloser", LimanTestFlags)
bool FSneakTest::RunTest(const FString&)
{
	FCatGame Game;
	ASeagull* Gull = Game.Spawn<ASeagull>(FVector(600.f, 0.f, 12.f));
	Game.Cat->GetCatMovement()->bWantsToStalk = true;
	Game.Cat->SetActorLocation(FVector(600.f - ASeagull::Roam - 160.f, 0.f, 20.f));
	Game.Run(1.f);
	TestFalse(TEXT("Low and slow, it is not seen yet"), Gull->IsFlying());
	return true;
}

#endif
