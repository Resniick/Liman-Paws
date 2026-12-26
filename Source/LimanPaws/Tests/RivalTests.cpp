#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animals/RivalCat.h"
#include "Audio/MusicDirectorSubsystem.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatPose.h"
#include "Core/LimanTags.h"

namespace
{
	/** A cat, and a rival 200 cm before it that looks at it. */
	struct FRivalGame : FCatGame
	{
		FRivalGame()
		{
			Rival = Spawn<ARivalCat>(FVector(200.f, 0.f, 18.f), FRotator(0.f, 180.f, 0.f));
			CountEvents(LimanTags::World_Event_Standoff_Won, Won);
		}

		UCatBehaviorComponent& Does() const { return *Cat->GetBehavior(); }

		ARivalCat* Rival = nullptr;
		int32 Won = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArchPoseTest, "LimanPaws.Cat.Pose.AnArchedBackStandsHigher", LimanTestFlags)

bool FArchPoseTest::RunTest(const FString&)
{
	FCatPoseInput Calm, Angry;
	Angry.Arch = 1.f;
	const auto Height = [](const FCatPoseInput& Input, int32 Bone) { return CatPose::Compute(Input).Bones[Bone].GetLocation().Z; };
	TestTrue(TEXT("The middle of the back comes up"), Height(Angry, CatBone::spine2) > Height(Calm, CatBone::spine2) + 2.f);
	TestTrue(TEXT("The tail goes up"), Height(Angry, CatBone::tail5) > Height(Calm, CatBone::tail5));
	TestTrue(TEXT("The head comes down"), Height(Angry, CatBone::head) < Height(Calm, CatBone::head));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRivalChallengeTest, "LimanPaws.Animals.Rival.TakesUpAnArchedBack", LimanTestFlags)

bool FRivalChallengeTest::RunTest(const FString&)
{
	FRivalGame Game;
	Game.Cat->SetActorRotation(FRotator(0.f, 90.f, 0.f));
	Game.Run(1.f);
	TestFalse(TEXT("Looking on is no quarrel"), Game.Rival->GetStandoff().bOn);
	TestTrue(TEXT("The cat can arch"), Game.Does().RequestAction(ECatAction::Arch));
	TestTrue(TEXT("and turns to him as it does"), FMath::Abs(Game.Cat->GetActorRotation().Yaw) < 1.f);
	Game.Run(0.1f);
	TestTrue(TEXT("He takes it up"), Game.Rival->GetStandoff().bOn);
	const UMusicDirectorSubsystem& Music = *Game.Cat->GetGameInstance()->GetSubsystem<UMusicDirectorSubsystem>();
	TestEqual(TEXT("It sounds like a fight"), Music.GetMood(), LimanTags::Music_Mood_Combat.GetTag());
	Game.Cat->SetActorLocation(FVector(-400.f, 0.f, Game.Cat->GetActorLocation().Z));
	Game.Run(0.2f);
	TestEqual(TEXT("Calm again once the cat walks off"), Music.GetMood(), LimanTags::Music_Mood_Ambient.GetTag());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRivalBeatenTest, "LimanPaws.Animals.Rival.IsBeatenByWellTimedSwipes", LimanTestFlags)

bool FRivalBeatenTest::RunTest(const FString&)
{
	FRivalGame Game;
	Game.Cat->SetActorLocation(FVector(140.f, 0.f, Game.Cat->GetActorLocation().Z));
	Game.Run(30.f, [&]
	{
		if (Game.Rival->GetStandoff().bOn && Game.Rival->GetStandoff().Beat == FStandoff::EBeat::Open)
		{
			Game.Does().RequestAction(ECatAction::Swipe);
		}
		else if (!Game.Rival->IsBeaten())
		{
			Game.Does().RequestAction(ECatAction::Arch);
		}
	});
	TestEqual(TEXT("Won, once"), Game.Won, 1);
	TestTrue(TEXT("He knows it"), Game.Rival->IsBeaten() && Game.Rival->GetPossibleEvent() == FGameplayTag());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRivalRetreatTest, "LimanPaws.Animals.Rival.ABeatenCatHasToStepBackAndGroom", LimanTestFlags)

bool FRivalRetreatTest::RunTest(const FString&)
{
	FRivalGame Game;
	Game.Cat->SetActorLocation(FVector(140.f, 0.f, Game.Cat->GetActorLocation().Z));
	Game.Run(20.f);
	TestTrue(TEXT("Standing there loses"), !Game.Rival->GetStandoff().bOn && !Game.Rival->GetStandoff().IsReady());
	Game.Does().RequestAction(ECatAction::Arch);
	Game.Run(0.2f);
	TestFalse(TEXT("No nerve for another go"), Game.Rival->GetStandoff().bOn);
	Game.Cat->SetActorLocation(FVector(-200.f, 0.f, Game.Cat->GetActorLocation().Z));
	Game.Does().StopAction();
	Game.Run(0.5f);
	Game.Does().RequestAction(ECatAction::Groom);
	Game.Run(3.f);
	TestTrue(TEXT("Grooming well away brings it back"), Game.Rival->GetStandoff().IsReady());
	return true;
}

#endif
