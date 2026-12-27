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

		/** Holds keys down: how far to the right, and how far forward. */
		void Push(float Right, float Forward, float Seconds)
		{
			Cat->Push(FVector2D(Right, Forward));
			Run(Seconds);
			Cat->Push(FVector2D::ZeroVector);
		}

		float Yaw() const { return Car->GetActorRotation().Yaw; }
		FVector At() const { return Car->GetActorLocation(); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarDriveTest, "LimanPaws.World.Car.ThrottleAndBrake", LimanTestFlags)
bool FCarDriveTest::RunTest(const FString&)
{
	LimanCarTest::FCarGame Game;
	Game.Push(0.f, 1.f, 3.f);
	TestTrue(FString::Printf(TEXT("W: away it goes (%s)"), *Game.At().ToCompactString()), Game.At().X > 1500.f && FMath::Abs(Game.At().Y) < 5.f);
	TestTrue(TEXT("with the cat"), FVector::Dist(Game.Cat->GetActorLocation(), Game.At()) < 100.f);

	Game.Run(8.f);
	TestTrue(TEXT("Let go, it rolls to a halt"), FMath::Abs(Game.Car->GetSpeed()) < 1.f);

	Game.Push(0.f, 1.f, 1.5f);
	const float Fast = Game.Car->GetSpeed(), Before = Game.At().X;
	Game.Push(0.f, -1.f, 0.2f);
	TestTrue(TEXT("S brakes first"), Game.Car->GetSpeed() < Fast && Game.Car->GetSpeed() > 0.f && Game.At().X > Before);
	Game.Push(0.f, -1.f, 2.f);
	const float Slow = Game.Car->GetSpeed();
	Game.Push(0.f, -1.f, 0.4f);
	TestTrue(FString::Printf(TEXT("and then reverses, faster and faster (%.0f, %.0f)"), Slow, Game.Car->GetSpeed()), Slow < -50.f && Game.Car->GetSpeed() <= Slow);
	TestTrue(TEXT("in a straight line"), FMath::Abs(Game.Yaw()) < 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarSteerTest, "LimanPaws.World.Car.AAndDOnlyTurnTheWheel", LimanTestFlags)
bool FCarSteerTest::RunTest(const FString&)
{
	LimanCarTest::FCarGame Game;
	const FVector Parked = Game.At();
	Game.Push(1.f, 0.f, 1.f);
	TestTrue(TEXT("D turns the wheel"), Game.Car->GetWheel() > 5.f);
	TestTrue(TEXT("but a car that stands stays where it is"), FMath::Abs(Game.Yaw()) < 0.1f && FVector::Dist2D(Game.At(), Parked) < 1.f);

	Game.Run(1.f);
	TestEqual(TEXT("The wheel comes back"), Game.Car->GetWheel(), 0.f, 0.5f);

	Game.Push(-1.f, 1.f, 2.5f);
	TestTrue(FString::Printf(TEXT("A and W drive to the left (%.0f degrees, %s)"), Game.Yaw(), *Game.At().ToCompactString()), Game.Yaw() < -20.f && Game.At().Y < -50.f);

	Game.Run(8.f);
	const float Halted = Game.Yaw();
	Game.Push(-1.f, -1.f, 2.f);
	TestTrue(FString::Printf(TEXT("A and S: the tail goes left, so the nose goes right (%.0f, %.0f)"), Halted, Game.Yaw()), FMath::FindDeltaAngleDegrees(Halted, Game.Yaw()) > 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarSlopeTest, "LimanPaws.World.Car.ItFollowsTheGroundUpHill", LimanTestFlags)
bool FCarSlopeTest::RunTest(const FString&)
{
	LimanCarTest::FCarGame Game;
	Game.SpawnBox(FVector(2300.f, 0.f, 150.f), FVector(4000.f, 1500.f, 100.f))->SetActorRotation(FRotator(10.f, 0.f, 0.f)); // A slope that comes out of the floor.
	Game.Push(0.f, 1.f, 3.5f);
	TestTrue(FString::Printf(TEXT("Up the slope (%s)"), *Game.At().ToCompactString()), Game.At().X > 1800.f && Game.At().Z > 200.f);
	TestEqual(TEXT("with its nose up"), static_cast<float>(Game.Car->GetActorRotation().Pitch), 10.f, 3.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarWallTest, "LimanPaws.World.Car.AWallStopsIt", LimanTestFlags)
bool FCarWallTest::RunTest(const FString&)
{
	LimanCarTest::FCarGame Game;
	Game.SpawnBox(FVector(800.f, 0.f, 100.f), FVector(50.f, 800.f, 200.f));
	Game.Push(0.f, 1.f, 3.f);
	TestTrue(FString::Printf(TEXT("Short of the wall (%s)"), *Game.At().ToCompactString()), Game.At().X < 700.f && Game.At().X > 500.f);
	Game.Push(0.f, -1.f, 2.f);
	TestTrue(TEXT("and it can back away from it"), Game.At().X < 450.f);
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
