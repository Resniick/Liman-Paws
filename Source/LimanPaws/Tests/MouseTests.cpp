#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animals/Mouse.h"
#include "Animals/MouseSenses.h"
#include "Cat/CatBehaviorComponent.h"
#include "Core/LimanTags.h"

namespace
{
	/** The alarm gathered while the cat comes straight at a mouse at one speed, from 250 cm to pouncing distance. */
	float AlarmOnTheWayIn(float Speed, float Ahead)
	{
		constexpr float From = 250.f;  // cm
		constexpr float Pounce = 80.f; // cm
		constexpr float Step = 1.f / 60.f;
		float Alarm = 0.f;
		for (float Distance = From; Distance > Pounce; Distance -= Speed * Step)
		{
			Alarm += MouseAlarmRate({ Distance, Speed, Ahead }) * Step;
		}
		return Alarm;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseStalkTest, "LimanPaws.Animals.Mouse.CanBeStalkedFromBehind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseStalkTest::RunTest(const FString&)
{
	TestTrue(TEXT("Stalking from behind gets within pouncing distance"), AlarmOnTheWayIn(60.f, -1.f) < 1.f);
	TestTrue(TEXT("Walking up does not"), AlarmOnTheWayIn(100.f, -1.f) >= 1.f);
	TestTrue(TEXT("Nor does sprinting"), AlarmOnTheWayIn(420.f, -1.f) >= 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseNoticeTest, "LimanPaws.Animals.Mouse.NoticesWhatIsNearAndInFront",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseNoticeTest::RunTest(const FString&)
{
	TestEqual(TEXT("A cat across the square is nothing"), MouseAlarmRate({ 1000.f, 420.f, 1.f }), 0.f);
	TestTrue(TEXT("A cat sitting before its nose is noticed"), MouseAlarmRate({ 100.f, 0.f, 1.f }) > 0.f);
	TestTrue(TEXT("In front is worse than behind"),
		MouseAlarmRate({ 150.f, 60.f, 1.f }) > MouseAlarmRate({ 150.f, 60.f, -1.f }));
	return true;
}

#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** A cat, and a mouse 200 cm before it that looks away and stays put. Its burrow is further on. */
	struct FMouseGame : FCatGame
	{
		FMouseGame()
		{
			Mouse = Spawn<AMouse>(FVector(200.f, 0.f, 0.f));
			Mouse->Roam = 0.f;
			Mouse->Burrows = { FVector(300.f, 0.f, 0.f) };
			Mouse->BackAfter = 2.f;
			CountEvents(LimanTags::World_Event_Caught_Mouse, Caught);
		}

		void CreepTo(float X) const
		{
			Cat->GetCatMovement()->bWantsToStalk = true;
			for (int32 Frame = 0; Frame < 600 && Cat->GetActorLocation().X < X; ++Frame)
			{
				Run(1.f / 60.f, [this] { Cat->AddMovementInput(FVector::ForwardVector); });
			}
		}

		AMouse* Mouse = nullptr;
		int32 Caught = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMousePounceTest, "LimanPaws.Animals.Mouse.IsCaughtByAPounce", LimanTestFlags)

bool FMousePounceTest::RunTest(const FString&)
{
	FMouseGame Game;
	Game.CreepTo(115.f);
	TestTrue(TEXT("It has not noticed"), Game.Mouse->GetState() == AMouse::EState::Pottering);
	Game.Cat->Jump();
	Game.Run(1.5f, [&] { Game.Cat->AddMovementInput(FVector::ForwardVector); });
	TestEqual(TEXT("Caught"), Game.Caught, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseSwipeTest, "LimanPaws.Animals.Mouse.IsCaughtByASwipeAndLetGo", LimanTestFlags)

bool FMouseSwipeTest::RunTest(const FString&)
{
	FMouseGame Game;
	Game.CreepTo(150.f);
	Game.Cat->GetBehavior()->RequestAction(ECatAction::Swipe);
	TestEqual(TEXT("Caught"), Game.Caught, 1);
	TestTrue(TEXT("and let go"), Game.Mouse->GetState() == AMouse::EState::Fleeing);
	Game.Run(0.6f);
	Game.Cat->GetBehavior()->RequestAction(ECatAction::Swipe);
	TestEqual(TEXT("Not twice on the way home"), Game.Caught, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseHidesTest, "LimanPaws.Animals.Mouse.HidesAndComesBack", LimanTestFlags)

bool FMouseHidesTest::RunTest(const FString&)
{
	FMouseGame Game;
	Game.Run(0.2f);
	Game.Cat->GetBehavior()->RequestAction(ECatAction::Meow);
	TestTrue(TEXT("A meow sends it off"), Game.Mouse->GetState() == AMouse::EState::Fleeing);
	Game.Run(1.5f);
	TestTrue(TEXT("into its burrow"), Game.Mouse->GetState() == AMouse::EState::Hidden && Game.Mouse->IsHidden());
	Game.Run(2.f);
	TestTrue(TEXT("It waits while the cat is near"), Game.Mouse->GetState() == AMouse::EState::Hidden);
	Game.Mouse->BackDistance = 100.f;
	Game.Run(0.1f);
	TestTrue(TEXT("and out again once it is quiet"), Game.Mouse->GetState() == AMouse::EState::Pottering && !Game.Mouse->IsHidden());
	TestEqual(TEXT("Nothing was caught"), Game.Caught, 0);
	return true;
}

#endif
