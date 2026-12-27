#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Audio/MusicDirectorSubsystem.h"
#include "Core/LimanTags.h"
#include "World/Car.h"

namespace LimanCarTest
{
	/** A car on flat ground, with the cat in it. */
	struct FCarGame : FCatGame
	{
		ACar* Car = nullptr;

		FCarGame()
		{
			SpawnBox(FVector(5000.f, 0.f, -50.f), FVector(16000.f, 6000.f, 100.f));
			Car = Spawn<ACar>(FVector(0.f, 0.f, 50.f));
			Run(0.5f);
			Car->GetOn(*Cat);
		}

		void Push(const FVector& Way, float Seconds)
		{
			Run(Seconds, [this, Way] { Cat->AddMovementInput(Way); });
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarDriveTest, "LimanPaws.World.Car.ItDrivesTurnsAndStops", LimanTestFlags)
bool FCarDriveTest::RunTest(const FString&)
{
	LimanCarTest::FCarGame Game;
	Game.Push(FVector::ForwardVector, 3.f);
	const FVector Out = Game.Car->GetActorLocation();
	TestTrue(FString::Printf(TEXT("Away it goes (%s)"), *Out.ToCompactString()), Out.X > 1500.f && FMath::Abs(Out.Y) < 20.f);
	TestTrue(TEXT("with the cat"), FVector::Dist(Game.Cat->GetActorLocation(), Out) < 100.f);

	Game.Push(FVector::RightVector, 3.f);
	TestTrue(FString::Printf(TEXT("It turns (%.0f)"), Game.Car->GetActorRotation().Yaw), FMath::Abs(Game.Car->GetActorRotation().Yaw - 90.f) < 15.f);

	Game.Run(5.f);
	TestTrue(TEXT("and rolls to a halt"), FMath::Abs(Game.Car->GetSpeed()) < 1.f);
	const float Halted = Game.Car->GetActorLocation().Y;
	Game.Push(-FVector::RightVector, 2.f);
	TestTrue(TEXT("Pushing backwards reverses, without swinging round"), Game.Car->GetActorLocation().Y < Halted - 100.f && FMath::Abs(Game.Car->GetActorRotation().Yaw - 90.f) < 15.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarWallTest, "LimanPaws.World.Car.AWallStopsIt", LimanTestFlags)
bool FCarWallTest::RunTest(const FString&)
{
	LimanCarTest::FCarGame Game;
	Game.SpawnBox(FVector(800.f, 0.f, 100.f), FVector(50.f, 800.f, 200.f));
	Game.Push(FVector::ForwardVector, 3.f);
	TestTrue(FString::Printf(TEXT("Short of the wall (%s)"), *Game.Car->GetActorLocation().ToCompactString()), Game.Car->GetActorLocation().X < 700.f && Game.Car->GetActorLocation().X > 500.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarRadioTest, "LimanPaws.World.Car.TheRadioTakesOverFromTheTown", LimanTestFlags)
bool FCarRadioTest::RunTest(const FString&)
{
	LimanCarTest::FCarGame Game;
	UMusicDirectorSubsystem& Music = Game.Get<UMusicDirectorSubsystem>();
	TestTrue(TEXT("In the car, the radio"), Music.GetMood() == LimanTags::Music_Mood_Elsewhere);
	Game.Car->GetOff();
	TestTrue(TEXT("Out of it, the town"), Music.GetMood() == LimanTags::Music_Mood_Ambient);
	return true;
}

#endif
