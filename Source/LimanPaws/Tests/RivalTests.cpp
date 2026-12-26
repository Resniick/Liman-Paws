#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animals/RivalCat.h"
#include "Audio/MusicDirectorSubsystem.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatFightComponent.h"
#include "Cat/CatPose.h"
#include "Cat/CatPoseComponent.h"
#include "Core/LimanTags.h"

namespace
{
	/** A cat, and a rival 150 cm before it. */
	struct FRivalGame : FCatGame
	{
		FRivalGame()
		{
			Rival = Spawn<ARivalCat>(FVector(150.f, 0.f, 18.f), FRotator(0.f, 180.f, 0.f));
			CountEvents(LimanTags::World_Event_Standoff_Won, Won);
			Run(0.1f);
		}

		UCatBehaviorComponent& Does() const { return *Cat->GetBehavior(); }
		UCatFightComponent& Fight() const { return *Cat->GetFight(); }
		float Apart() const { return FVector::Dist2D(Cat->GetActorLocation(), Rival->GetActorLocation()); }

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikePoseTest, "LimanPaws.Cat.Pose.AStrikeReachesTheOtherCatsFace", LimanTestFlags)

bool FStrikePoseTest::RunTest(const FString&)
{
	const FCatPose Calm = CatPose::Compute(FCatPoseInput());
	const FCatBoneRest& Head = CatPose::Rest(CatBone::head);
	const FVector Nose = Calm.Bones[CatBone::head].TransformPosition(Head.End - Head.Joint);

	FCatPoseInput Striking;
	CatPose::Strike(Striking, CatPose::Contact);
	const FVector Paw = CatPose::Compute(Striking).Bones[CatBone::fingers_r].GetLocation();
	// The other cat stands face to face, so its nose is this far ahead of this one.
	const float Face = UCatFightComponent::Gap - Nose.X;
	TestTrue(FString::Printf(TEXT("The paw gets to the face: %.1f of %.1f cm"), Paw.X, Face), Paw.X >= Face && Paw.X <= Face + 12.f);
	TestTrue(FString::Printf(TEXT("at the height of the head: %.1f by %.1f cm"), Paw.Z, Nose.Z), FMath::Abs(Paw.Z - Nose.Z) < 8.f);

	FCatPoseInput Done;
	CatPose::Strike(Done, 1.f);
	TestTrue(TEXT("and it ends where it began"), FMath::IsNearlyZero(Done.Lunge) && FMath::IsNearlyZero(Done.Rear) && FMath::IsNearlyZero(Done.Swipe));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRivalHitsShowTest, "LimanPaws.Animals.Rival.EveryHitShows", LimanTestFlags)

bool FRivalHitsShowTest::RunTest(const FString&)
{
	FRivalGame Game;
	Game.Rival->Challenge(*Game.Cat);
	const UCatPoseComponent& His = *Game.Rival->GetPose();
	const UCatPoseComponent& Mine = *Game.Cat->GetPose();
	const auto Until = [&Game](FStandoff::EBeat Beat, bool bArched)
	{
		for (int32 Frames = 0; Frames < 600 && Game.Rival->GetStandoff().Beat != Beat; ++Frames)
		{
			if (bArched)
			{
				Game.Does().RequestAction(ECatAction::Arch);
			}
			Game.Run(1.f / 60.f);
		}
		Game.Does().StopAction();
	};
	Until(FStandoff::EBeat::Open, true); // The lesson waits for a block.
	Game.Run(0.8f);
	Game.Does().RequestAction(ECatAction::Swipe);
	TestTrue(TEXT("The cat pounces"), Mine.IsAttacking());
	Game.Run(0.3f);
	TestTrue(TEXT("and he reels"), His.IsHurt());

	Game.Run(1.f);
	Until(FStandoff::EBeat::Lifting, false);
	Until(FStandoff::EBeat::Open, false); // Standing there.
	TestTrue(TEXT("He pounces"), His.IsAttacking());
	Game.Run(0.3f);
	TestTrue(TEXT("and the cat reels"), Mine.IsHurt());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRivalChallengeTest, "LimanPaws.Animals.Rival.FightsOnlyWhenAgreed", LimanTestFlags)

bool FRivalChallengeTest::RunTest(const FString&)
{
	FRivalGame Game;
	Game.Does().RequestAction(ECatAction::Arch);
	Game.Run(0.5f);
	TestFalse(TEXT("An arched back alone is no fight"), Game.Rival->GetStandoff().bOn);
	Game.Rival->WhatToSay().OnEnd(false);
	TestFalse(TEXT("Nor is a polite no"), Game.Fight().IsFighting());
	Game.Rival->WhatToSay().OnEnd(true);
	TestTrue(TEXT("Yes is"), Game.Rival->GetStandoff().bOn && Game.Fight().IsFighting());
	TestEqual(TEXT("The cat steps up to him"), Game.Apart(), UCatFightComponent::Gap, 1.f);
	TestFalse(TEXT("No washing in a fight"), Game.Does().RequestAction(ECatAction::Groom));
	const UMusicDirectorSubsystem& Music = *Game.Cat->GetGameInstance()->GetSubsystem<UMusicDirectorSubsystem>();
	TestEqual(TEXT("It sounds like a fight"), Music.GetMood(), LimanTags::Music_Mood_Combat.GetTag());

	Game.Cat->Jump();
	Game.Run(0.3f);
	TestTrue(TEXT("Jumping in a fight is a hop back"), Game.Apart() > 100.f);
	Game.Run(0.5f);
	TestEqual(TEXT("and in again"), Game.Apart(), UCatFightComponent::Gap, 2.f);

	Game.Fight().End();
	Game.Run(0.1f);
	TestFalse(TEXT("Walking away ends it"), Game.Rival->GetStandoff().bOn);
	TestEqual(TEXT("and the music calms"), Music.GetMood(), LimanTags::Music_Mood_Ambient.GetTag());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRivalBeatenTest, "LimanPaws.Animals.Rival.IsBeatenByWellTimedSwipes", LimanTestFlags)

bool FRivalBeatenTest::RunTest(const FString&)
{
	FRivalGame Game;
	Game.Rival->Challenge(*Game.Cat);
	Game.Run(30.f, [&]
	{
		if (Game.Rival->GetStandoff().Beat == FStandoff::EBeat::Open)
		{
			Game.Does().RequestAction(ECatAction::Swipe);
		}
		else if (Game.Fight().IsFighting())
		{
			Game.Does().RequestAction(ECatAction::Arch);
		}
	});
	TestEqual(TEXT("Won, once"), Game.Won, 1);
	TestTrue(TEXT("The fight is over"), !Game.Fight().IsFighting() && !Game.Rival->CanInteract(Game.Cat));
	Game.Run(Game.Rival->BackAfter);
	TestTrue(TEXT("Later he is up for another"), Game.Rival->CanInteract(Game.Cat));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRivalWinsTest, "LimanPaws.Animals.Rival.LosingIsOnlyUntilTheNextGo", LimanTestFlags)

bool FRivalWinsTest::RunTest(const FString&)
{
	FRivalGame Game;
	Game.Rival->Challenge(*Game.Cat);
	Game.Run(5.f, [&] { if (Game.Rival->GetStandoff().Beat == FStandoff::EBeat::Lifting) { Game.Does().RequestAction(ECatAction::Arch); } });
	Game.Does().StopAction();
	Game.Run(0.6f, [&] { Game.Does().RequestAction(ECatAction::Swipe); }); // One swipe ends the lesson.
	Game.Run(30.f);
	TestTrue(TEXT("Standing there loses"), !Game.Fight().IsFighting() && !Game.Rival->IsBeaten() && Game.Won == 0);
	TestTrue(TEXT("He is there for another"), Game.Rival->CanInteract(Game.Cat));
	Game.Rival->Challenge(*Game.Cat);
	TestEqual(TEXT("with nerve to spare"), Game.Rival->GetStandoff().Mine, 1.f);
	return true;
}

#endif
