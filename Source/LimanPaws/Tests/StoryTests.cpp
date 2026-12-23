#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatControls.h"
#include "Cat/CatPoseComponent.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanTags.h"
#include "Interaction/Conversation.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"
#include "Mission/Objective_CountEvent.h"
#include "NPC/MissionGiver.h"
#include "UI/HudView.h"
#include "World/Breakable.h"
#include "World/ShownAfter.h"
#include "World/SunnySpot.h"

namespace
{
	TArray<FText> Lines(std::initializer_list<const TCHAR*> What)
	{
		TArray<FText> Made;
		for (const TCHAR* Line : What) { Made.Add(FText::FromString(Line)); }
		return Made;
	}

	UMissionDataAsset* MakeOffer(const TCHAR* Tag, const TCHAR* Name)
	{
		UMissionDataAsset* Mission = NewObject<UMissionDataAsset>();
		Mission->MissionTag = FGameplayTag::RequestGameplayTag(Tag);
		Mission->Title = FText::FromString(Name);
		Mission->Offer = Lines({ *FString::Printf(TEXT("offer %s"), Name) });
		Mission->Reminder = Lines({ *FString::Printf(TEXT("remind %s"), Name) });
		Mission->Thanks = Lines({ *FString::Printf(TEXT("thanks %s"), Name) });
		UObjective_CountEvent* Step = NewObject<UObjective_CountEvent>(Mission);
		Step->Description = FText::FromString(TEXT("Step"));
		Step->EventTag = LimanTags::World_Event_Pet;
		Mission->Objectives.Add(Step);
		return Mission;
	}

	/** Two missions on offer, a last one behind them, and an old cat who hands them out. */
	struct FStoryGame : FCatGame
	{
		FStoryGame()
		{
			A = MakeOffer(TEXT("Mission.HarborCharm"), TEXT("A"));
			B = MakeOffer(TEXT("Mission.SomethingShiny"), TEXT("B"));
			Last = MakeOffer(TEXT("Mission.GoodSpots"), TEXT("Last"));
			Last->PrerequisiteTags.AddTag(A->MissionTag);
			Last->PrerequisiteTags.AddTag(B->MissionTag);
			Get<UMissionSubsystem>().SetMissions(TArray<TObjectPtr<UMissionDataAsset>>{ A, B, Last });
			Giver = Spawn<AMissionGiver>(FVector(80.f, 0.f, 14.f));
			Giver->PersonId = TEXT("Old");
			Giver->DisplayName = FText::FromString(TEXT("Old"));
			Giver->Greeting = Lines({ TEXT("hello"), TEXT("who I am") });
			Giver->Resting = Lines({ TEXT("all is well") });
		}

		/** Everything they say now, with the choice at the end. */
		FString Hear(bool bYes)
		{
			FTalk Talk = Giver->WhatToSay();
			FString All = FString::JoinBy(Talk.Lines, TEXT(", "), [](const FText& Line) { return Line.ToString(); });
			All += Talk.Yes.IsEmpty() ? TEXT("") : TEXT("?");
			Talk.OnEnd(bYes);
			return All;
		}

		void Finish(const UMissionDataAsset* Mission) const
		{
			Get<UMissionSubsystem>().StartMission(Mission);
			Get<UGameEventSubsystem>().Broadcast({ LimanTags::World_Event_Pet, nullptr, nullptr });
		}

		EMissionStatus Status(const UMissionDataAsset* Mission) const { return Get<UMissionSubsystem>().GetStatus(Mission->MissionTag); }

		UMissionDataAsset* A;
		UMissionDataAsset* B;
		UMissionDataAsset* Last;
		AMissionGiver* Giver;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConversationTest, "LimanPaws.Interaction.Conversation.PagesThenAChoice", LimanTestFlags)
bool FConversationTest::RunTest(const FString& Parameters)
{
	FConversation Talk;
	FString Ended;
	const auto Begin = [&](const TCHAR* Yes)
	{
		FTalk What;
		What.Who = FText::FromString(TEXT("Old"));
		What.Lines = Lines({ TEXT("one"), TEXT("two") });
		What.Yes = FText::FromString(Yes);
		What.No = FText::FromString(FCString::Strlen(Yes) ? TEXT("No") : TEXT(""));
		What.OnEnd = [&Ended](bool bYes) { Ended += bYes ? TEXT("yes ") : TEXT("no "); };
		Talk.Start(MoveTemp(What));
	};
	TestFalse(TEXT("Silent at first"), Talk.IsOpen());
	Talk.Handle(EMenuInput::Choose);

	Begin(TEXT("Yes"));
	TestTrue(TEXT("The first line, with nothing to choose yet"), Talk.IsOpen() && Talk.GetLine().ToString() == TEXT("one") && Talk.GetChoices().IsEmpty());
	Talk.Handle(EMenuInput::Choose);
	TestTrue(TEXT("The last line has the choice"), Talk.GetLine().ToString() == TEXT("two") && Talk.GetChoices().Num() == 2 && Talk.GetSelected() == 0);
	Talk.Handle(EMenuInput::Down);
	TestEqual(TEXT("Down"), Talk.GetSelected(), 1);
	Talk.Handle(EMenuInput::Up);
	Talk.Handle(EMenuInput::Choose);
	TestTrue(TEXT("Yes ends it"), !Talk.IsOpen() && Ended == TEXT("yes "));
	Talk.Handle(EMenuInput::Choose);
	TestEqual(TEXT("Pressing on does nothing more"), Ended, FString(TEXT("yes ")));

	Ended.Reset();
	Begin(TEXT("Yes"));
	Talk.Handle(EMenuInput::Back);
	TestTrue(TEXT("Back skips to the choice, so nothing is missed by accident"), Talk.IsOpen() && Talk.GetChoices().Num() == 2);
	Talk.Handle(EMenuInput::Back);
	TestTrue(TEXT("and once more means no"), !Talk.IsOpen() && Ended == TEXT("no "));

	Ended.Reset();
	Begin(TEXT(""));
	Talk.Handle(EMenuInput::Choose);
	TestTrue(TEXT("Without a question there is nothing to choose"), Talk.IsOpen() && Talk.GetChoices().IsEmpty());
	Talk.Handle(EMenuInput::Choose);
	TestTrue(TEXT("and it just ends"), !Talk.IsOpen() && Ended == TEXT("no "));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGiverTest, "LimanPaws.NPC.Giver.OffersRemindsAndThanks", LimanTestFlags)
bool FGiverTest::RunTest(const FString& Parameters)
{
	FStoryGame Game;
	TestTrue(TEXT("Has something to say"), Game.Giver->HasNews() && Game.Giver->CanInteract(Game.Cat));
	TestEqual(TEXT("Introduces himself, then asks"), Game.Hear(false), FString(TEXT("hello, who I am, offer A?")));
	TestTrue(TEXT("Not now: it can still be started"), Game.Status(Game.A) == EMissionStatus::NotStarted && Game.Get<UMissionSubsystem>().CanStart(*Game.A));
	TestEqual(TEXT("The next time he tries the other one"), Game.Hear(false), FString(TEXT("offer B?")));
	TestEqual(TEXT("and then the first again"), Game.Hear(true), FString(TEXT("offer A?")));
	TestTrue(TEXT("I'll do it: it starts"), Game.Status(Game.A) == EMissionStatus::Active);
	TestEqual(TEXT("More can be had"), Game.Hear(true), FString(TEXT("offer B?")));
	TestFalse(TEXT("Nothing new to tell"), Game.Giver->HasNews());
	TestEqual(TEXT("so he reminds of what is being done"), Game.Hear(false), FString(TEXT("remind A, remind B")));

	Game.Get<UGameEventSubsystem>().Broadcast({ LimanTags::World_Event_Pet, nullptr, nullptr }); // Finishes both.
	TestTrue(TEXT("News again"), Game.Giver->HasNews());
	TestEqual(TEXT("Thanks for both, and asks for the last"), Game.Hear(true), FString(TEXT("thanks A, thanks B, offer Last?")));
	Game.Get<UGameEventSubsystem>().Broadcast({ LimanTags::World_Event_Pet, nullptr, nullptr });
	TestEqual(TEXT("Thanks once"), Game.Hear(false), FString(TEXT("thanks Last")));
	TestTrue(TEXT("After that he rests"), !Game.Giver->HasNews() && Game.Hear(false) == TEXT("all is well"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGiverRemembersTest, "LimanPaws.NPC.Giver.RemembersWhatWasSaid", LimanTestFlags)
bool FGiverRemembersTest::RunTest(const FString& Parameters)
{
	FStoryGame Game;
	Game.Hear(false);
	Game.Finish(Game.A);
	Game.Hear(false);
	const ULimanSaveSubsystem& Saves = Game.Get<ULimanSaveSubsystem>();
	TestTrue(TEXT("Met, and thanked"), Saves.Get().MetPeople.Contains(TEXT("Old")) && Saves.Get().Missions.FindRef(Game.A->MissionTag).bThanked);
	Game.Get<ULimanSaveSubsystem>().Get().MetPeople.Reset();
	Game.Relaunch();
	TestTrue(TEXT("It is on disk at once"), Game.Get<ULimanSaveSubsystem>().Get().MetPeople.Contains(TEXT("Old")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudGiverTest, "LimanPaws.UI.Hud.SaysWhereTheNextMissionIs", LimanTestFlags)
bool FHudGiverTest::RunTest(const FString& Parameters)
{
	FStoryGame Game;
	FHudView View = ReadHud(*Game.Cat);
	TestTrue(TEXT("With nothing to do, the next step is to talk"), View.MissionTitle.ToString().Contains(TEXT("Old")) && View.Giver.Get() == Game.Giver);
	Game.Run(0.2f);
	View = ReadHud(*Game.Cat);
	TestTrue(TEXT("Beside him, the button to do so"), View.HintAction == Game.Cat->GetControls().Interact && View.Hint.ToString().Contains(TEXT("Old")));

	Game.Get<UMissionSubsystem>().StartMission(Game.A);
	View = ReadHud(*Game.Cat);
	TestEqual(TEXT("A mission takes that place"), View.MissionTitle.ToString(), FString(TEXT("A")));
	TestTrue(TEXT("Nearby he still shows that he has more"), View.Giver.Get() == Game.Giver);
	Game.Giver->SetActorLocation(FVector(6000.f, 0.f, 14.f));
	TestFalse(TEXT("but not from across the harbor"), ReadHud(*Game.Cat).Giver.IsValid());
	Game.Giver->SetActorLocation(FVector(80.f, 0.f, 14.f));
	Game.Get<UMissionSubsystem>().StartMission(Game.B);
	Game.Hear(false);
	TestFalse(TEXT("With nothing new, no mark"), ReadHud(*Game.Cat).Giver.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarkTest, "LimanPaws.UI.Hud.MarkPointsTheWay", LimanTestFlags)
bool FMarkTest::RunTest(const FString& Parameters)
{
	const FVector2D Screen(1920.f, 1080.f);
	TestEqual(TEXT("Over his head when he is in view"), PlaceMark(FVector2D(900.f, 400.f), true, true, Screen), FVector2D(900.f, 400.f));
	const FVector2D Aside = PlaceMark(FVector2D(2500.f, 500.f), true, true, Screen);
	TestTrue(TEXT("At the edge when he is just outside"), Aside.X < 1890.f && Aside.X > 1780.f && Aside.Y == 500.f);
	const FVector2D Left = PlaceMark(FVector2D(1000.f, 500.f), false, false, Screen), Right = PlaceMark(FVector2D(1000.f, 500.f), false, true, Screen);
	TestTrue(TEXT("Behind the camera: the side to turn to"), Left.X < 140.f && Right.X > 1780.f && Left.Y > 300.f && Left.Y < 800.f);
	const FVector2D Corner = PlaceMark(FVector2D(100.f, 50.f), true, true, Screen);
	TestTrue(TEXT("Not over the mission in the corner"), Corner.Y > 150.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBreakableTest, "LimanPaws.World.Breakable.BreaksOnTheGroundAndIsSetOutAgain", LimanTestFlags)
bool FBreakableTest::RunTest(const FString& Parameters)
{
	int32 Broken = 0;
	FCatGame Game;
	Game.CountEvents(FGameplayTag::RequestGameplayTag(TEXT("World.Event.Broken.Glass")), Broken);
	Game.SpawnBox(FVector(300.f, 0.f, 35.f), FVector(70.f, 70.f, 70.f));
	const FVector Place(300.f, 0.f, 77.f);
	ABreakable* Glass = Game.Spawn<ABreakable>(Place);
	UStaticMeshComponent* Body = Glass->GetStaticMeshComponent();
	Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Glass->SetActorScale3D(FVector(0.05f, 0.05f, 0.12f));
	Glass->EventTag = FGameplayTag::RequestGameplayTag(TEXT("World.Event.Broken.Glass"));
	Glass->SetUp();
	TestTrue(TEXT("It can break"), Glass->GetPossibleEvent() == Glass->EventTag);
	Game.Run(1.f);
	TestTrue(TEXT("It stands on the table"), Broken == 0 && FVector::Dist(Glass->GetActorLocation(), Place) < 4.f);

	Body->AddImpulse(FVector(15.f, 0.f, 0.f), NAME_None, true);
	Game.Run(1.f);
	TestTrue(TEXT("A nudge that leaves it on the table does no harm"), Broken == 0 && !Glass->IsBroken());

	Body->AddImpulse(FVector(220.f, 0.f, 60.f), NAME_None, true);
	Game.Run(1.5f);
	TestTrue(TEXT("Off the edge, it breaks, once"), Broken == 1 && Glass->IsBroken() && Glass->IsBodyHidden());
	TestFalse(TEXT("and cannot break again, so no mission points at it"), Glass->GetPossibleEvent().IsValid());
	Game.Run(Glass->BackAfter + 10.f, [] {}, 10.f);
	TestTrue(TEXT("Nobody sets out a new one under the cat's nose"), Glass->IsBroken());

	Game.Cat->SetActorLocation(FVector(-2500.f, 0.f, 20.f));
	Game.Run(10.f, [] {}, 10.f);
	TestTrue(TEXT("but they do once it is away"), !Glass->IsBroken() && !Glass->IsBodyHidden() && FVector::Dist(Glass->GetActorLocation(), Place) < 4.f);
	Body->AddImpulse(FVector(220.f, 0.f, 60.f), NAME_None, true);
	Game.Run(1.5f);
	TestEqual(TEXT("and that one breaks as well"), Broken, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSunnySpotTest, "LimanPaws.World.SunnySpot.RestingThereIsAnEvent", LimanTestFlags)
bool FSunnySpotTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Quay = FGameplayTag::RequestGameplayTag(TEXT("World.Event.Rest.Quay"));
	int32 Rests = 0;
	FCatGame Game;
	Game.CountEvents(Quay, Rests);
	ASunnySpot* Spot = Game.Spawn<ASunnySpot>(FVector(1000.f, 0.f, 0.f));
	Spot->EventTag = Quay;
	Game.Run(12.f, [] {}, 20.f);
	TestTrue(TEXT("Resting somewhere else is only resting"), Game.Cat->GetBehavior()->GetCurrentAction() == ECatAction::Loaf && Rests == 0);
	TestTrue(TEXT("and gives no advice"), ReadHud(*Game.Cat).Hint.IsEmpty());

	Game.Cat->GetBehavior()->RequestAction(ECatAction::Meow);
	Game.Cat->SetActorLocation(FVector(1030.f, 20.f, 15.f));
	Game.SpeedAfterRunning(0.1f);
	Game.Run(0.5f, [] {}, 20.f);
	TestFalse(TEXT("In the sun, the screen says to sit still"), ReadHud(*Game.Cat).Hint.IsEmpty());
	Game.Run(4.f, [] {}, 20.f);
	TestTrue(TEXT("It gets comfortable sooner there"), Game.Cat->GetBehavior()->GetCurrentAction() == ECatAction::Loaf);
	TestEqual(TEXT("and that is an event, once"), Rests, 1);
	TestTrue(TEXT("No more advice"), ReadHud(*Game.Cat).Hint.IsEmpty());
	Game.SpeedAfterRunning(2.f);
	Game.Run(4.5f, [] {}, 20.f);
	TestTrue(TEXT("Elsewhere it takes its time again"), Game.Cat->GetBehavior()->GetCurrentAction() != ECatAction::Loaf);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShownAfterTest, "LimanPaws.World.ShownAfter.AppearsOnceTheMissionsAreDone", LimanTestFlags)
bool FShownAfterTest::RunTest(const FString& Parameters)
{
	FStoryGame Game;
	AShownAfter* House = Game.Spawn<AShownAfter>(FVector(500.f, 0.f, 0.f));
	House->Missions.AddTag(Game.A->MissionTag);
	House->Missions.AddTag(Game.B->MissionTag);
	House->Refresh();
	TestTrue(TEXT("Not there at first"), House->IsHidden() && !House->GetActorEnableCollision());
	Game.Finish(Game.A);
	TestTrue(TEXT("One of two is not enough"), House->IsHidden());
	Game.Finish(Game.B);
	TestTrue(TEXT("There it is"), !House->IsHidden() && House->GetActorEnableCollision());
	Game.Get<ULimanSaveSubsystem>().StartNewGame();
	TestTrue(TEXT("A new game starts without it"), House->IsHidden());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSitTest, "LimanPaws.Cat.Pose.SitsAndLooks", LimanTestFlags)
bool FSitTest::RunTest(const FString& Parameters)
{
	FCatPoseInput In;
	In.Sit = 1.f;
	const FCatPose Sitting = CatPose::Compute(In);
	const auto Height = [&Sitting](int32 Bone) { return float(Sitting.Bones[Bone].GetLocation().Z); };
	TestTrue(FString::Printf(TEXT("The rump is down (%.1f)"), Height(CatBone::pelvis)), Height(CatBone::pelvis) < 11.f);
	TestTrue(FString::Printf(TEXT("the chest is up (%.1f)"), Height(CatBone::neck1)), Height(CatBone::neck1) > 19.f);
	TestTrue(FString::Printf(TEXT("the head is held high (%.1f)"), Height(CatBone::head)), Height(CatBone::head) > 24.f);
	for (const int32 Paw : { CatBone::fingers_l, CatBone::fingers_r })
	{
		TestTrue(FString::Printf(TEXT("and it stands on its front paws (%.1f)"), Height(Paw)), Height(Paw) < 1.5f);
	}

	// Two cats, one of them only a giver of missions: both can look at each other.
	FStoryGame Game;
	Game.Giver->SetActorLocation(FVector(100.f, 60.f, 18.f));
	Game.Run(1.5f);
	const auto Faces = [](const UCatPoseComponent* Who, const AActor* What)
	{
		const FTransform Head = Who->GetPose().Bones[CatBone::head] * Who->GetComponentTransform();
		return FVector::DotProduct(Head.GetUnitAxis(EAxis::X), (What->GetActorLocation() - Head.GetLocation()).GetSafeNormal2D());
	};
	TestFalse(TEXT("The cat looks where it likes"), Faces(Game.Cat->GetPose(), Game.Giver) > 0.96f);
	Game.Cat->GetPose()->LookAt(Game.Giver);
	Game.Run(1.5f);
	TestTrue(TEXT("until told to look at someone"), Faces(Game.Cat->GetPose(), Game.Giver) > 0.96f);
	return true;
}

#endif
