#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animals/Dog.h"
#include "Animals/DogSenses.h"
#include "Animals/Mouse.h"
#include "Cat/CatBehaviorComponent.h"
#include "Core/LimanTags.h"

namespace
{
	/** A cat, and a dog lying 250 cm before it. */
	struct FDogGame : FCatGame
	{
		FDogGame()
		{
			Dog = Spawn<ADog>(FVector(250.f, 0.f, 0.f), FRotator(0.f, 180.f, 0.f));
			CountEvents(LimanTags::World_Event_Dog_Bark, Barks);
		}

		void Meow() const { Cat->GetBehavior()->RequestAction(ECatAction::Meow); }
		bool Is(ADog::EState State) const { return Dog->GetState() == State; }
		float FromHome() const { return FVector::Dist2D(Dog->GetActorLocation(), FVector(250.f, 0.f, 0.f)); }

		ADog* Dog = nullptr;
		int32 Barks = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDogSensesTest, "LimanPaws.Animals.Dog.MindsARunningCatAndNotAWalkingOne", LimanTestFlags)

bool FDogSensesTest::RunTest(const FString&)
{
	TestEqual(TEXT("Walking past is nothing"), DogAlarmRate(60.f, 100.f), 0.f);
	TestEqual(TEXT("nor is a brisk walk"), DogAlarmRate(60.f, 165.f), 0.f);
	TestTrue(TEXT("A sprint close by gets it up in under a second"), DogAlarmRate(200.f, 420.f) > 1.f);
	TestEqual(TEXT("A sprint far off does not"), DogAlarmRate(800.f, 420.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDogComesTest, "LimanPaws.Animals.Dog.ComesStopsShortAndGoesHome", LimanTestFlags)

bool FDogComesTest::RunTest(const FString&)
{
	FDogGame Game;
	Game.Run(0.5f);
	TestTrue(TEXT("It sleeps"), Game.Is(ADog::EState::Asleep));
	Game.Meow();
	TestTrue(TEXT("A meow gets it up"), Game.Is(ADog::EState::Chasing));
	Game.Run(2.f);
	const float Apart = FVector::Dist2D(Game.Dog->GetActorLocation(), Game.Cat->GetActorLocation());
	TestTrue(FString::Printf(TEXT("It comes and stops short of the cat (%.0f cm)"), Apart), Apart < 90.f && Apart > 55.f);
	TestTrue(TEXT("barking"), Game.Barks >= 2);
	Game.Run(12.f);
	TestTrue(TEXT("Then it has had its say and lies down again"), Game.Is(ADog::EState::Asleep));
	TestTrue(FString::Printf(TEXT("where it lay (%.0f cm off)"), Game.FromHome()), Game.FromHome() < 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDogHighTest, "LimanPaws.Animals.Dog.LeavesACatOnSomethingHigh", LimanTestFlags)

bool FDogHighTest::RunTest(const FString&)
{
	FDogGame Game;
	Game.SpawnBox(FVector(0.f, 0.f, 45.f), FVector(80.f, 80.f, 90.f));
	Game.Cat->SetActorLocation(FVector(0.f, 0.f, 112.f));
	Game.Run(0.5f);
	Game.Meow();
	Game.Run(2.f);
	TestTrue(TEXT("It stands below"), Game.Is(ADog::EState::Chasing) && Game.Dog->GetActorLocation().Z < 5.f);
	Game.Run(3.f);
	TestTrue(TEXT("and gives up"), !Game.Is(ADog::EState::Chasing));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDogLowTest, "LimanPaws.Animals.Dog.DoesNotGetUnderWhatIsLow", LimanTestFlags)

bool FDogLowTest::RunTest(const FString&)
{
	FDogGame Game;
	Game.SpawnBox(FVector(0.f, 0.f, 50.f), FVector(150.f, 150.f, 8.f)); // A low table over the cat.
	Game.Run(0.5f);
	Game.Meow();
	Game.Run(2.f);
	TestTrue(FString::Printf(TEXT("It stays outside (%.0f)"), Game.Dog->GetActorLocation().X), Game.Dog->GetActorLocation().X > 80.f);
	Game.Run(3.f);
	TestTrue(TEXT("and gives up"), !Game.Is(ADog::EState::Chasing));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDogLeashTest, "LimanPaws.Animals.Dog.FollowsASprintAndNotTooFar", LimanTestFlags)

bool FDogLeashTest::RunTest(const FString&)
{
	FDogGame Game;
	Game.Dog->Leash = 400.f;
	Game.Cat->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	Game.Run(0.5f);
	Game.Meow();
	Game.Cat->GetCatMovement()->bWantsToSprint = true;
	float Furthest = 0.f;
	Game.Run(3.f, [&]
	{
		Game.Cat->AddMovementInput(-FVector::ForwardVector);
		Furthest = FMath::Max(Furthest, Game.FromHome());
	});
	TestTrue(FString::Printf(TEXT("It ran after the cat (%.0f cm)"), Furthest), Furthest > 250.f);
	TestTrue(TEXT("but not past its leash"), Furthest < 450.f && !Game.Is(ADog::EState::Chasing));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDogMiceTest, "LimanPaws.Animals.Dog.BarkingSendsMiceHome", LimanTestFlags)

bool FDogMiceTest::RunTest(const FString&)
{
	FDogGame Game;
	AMouse* Mouse = Game.Spawn<AMouse>(FVector(450.f, 100.f, 0.f));
	Mouse->Roam = 0.f;
	Mouse->Burrows = { FVector(300.f, 0.f, 0.f) };
	Game.Run(0.2f);
	TestTrue(TEXT("The mouse is out"), Mouse->GetState() == AMouse::EState::Pottering);
	Game.Cat->GetBehavior()->RequestAction(ECatAction::Swipe); // Too far off to disturb either of them.
	Game.Run(0.1f);
	TestTrue(TEXT("still"), Mouse->GetState() == AMouse::EState::Pottering && Game.Is(ADog::EState::Asleep));
	Game.Meow(); // 450 cm from the mouse is further than a meow reaches it, but not further than a bark does.
	Game.Run(0.1f);
	TestTrue(TEXT("A bark sends it off"), Mouse->GetState() != AMouse::EState::Pottering);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDogHissTest, "LimanPaws.Animals.Dog.ThinksTwiceAfterAHiss", LimanTestFlags)

bool FDogHissTest::RunTest(const FString&)
{
	FDogGame Game;
	int32 Hisses = 0;
	Game.CountEvents(LimanTags::Cat_Action_Meow_Hiss, Hisses);
	Game.Run(0.5f);
	Game.Meow();
	Game.Run(0.7f); // Up, and on its way.
	Game.Meow();
	TestEqual(TEXT("A cat meowing at a dog that is up hisses"), Hisses, 1);
	const float Held = Game.Dog->GetActorLocation().X;
	Game.Run(1.f);
	TestTrue(TEXT("It holds back"), FMath::IsNearlyEqual(Game.Dog->GetActorLocation().X, Held, 1.0));
	Game.Run(1.f);
	TestTrue(TEXT("and then comes on"), Game.Dog->GetActorLocation().X < Held - 20.f);
	return true;
}

#endif
