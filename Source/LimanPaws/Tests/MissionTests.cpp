#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/GameEventSubsystem.h"
#include "Core/LimanTags.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"
#include "Mission/Objective_CountEvent.h"

namespace
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TestMissionA, "Mission.AutomationTest.A");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TestMissionB, "Mission.AutomationTest.B");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TestReward, "Mission.AutomationTest.Reward");

	UMissionDataAsset* MakeMission(const FGameplayTag& Tag, TArray<TPair<FGameplayTag, int32>> Steps)
	{
		UMissionDataAsset* Mission = NewObject<UMissionDataAsset>();
		Mission->MissionTag = Tag;
		for (const TPair<FGameplayTag, int32>& Step : Steps)
		{
			UObjective_CountEvent* Objective = NewObject<UObjective_CountEvent>(Mission);
			Objective->EventTag = Step.Key;
			Objective->RequiredCount = Step.Value;
			Mission->Objectives.Add(Objective);
		}
		return Mission;
	}

	UMissionDataAsset* MakePetMission(int32 Pets) { return MakeMission(TestMissionA, { { LimanTags::World_Event_Pet, Pets } }); }

	void Send(const FTestGame& Game, const FGameplayTag& Tag, int32 Times = 1)
	{
		FLimanGameEvent Event;
		Event.Tag = Tag;
		for (int32 Index = 0; Index < Times; ++Index)
		{
			Game.Get<UGameEventSubsystem>().Broadcast(Event);
		}
	}

	int32 Progress(const FTestGame& Game, const FGameplayTag& Mission)
	{
		const UMissionObjectiveBase* Objective = Game.Get<UMissionSubsystem>().GetCurrentObjective(Mission);
		return Objective ? Objective->GetProgress() : -1;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionCompletesTest, "LimanPaws.Mission.CompletesOnTheLastEvent", LimanTestFlags)
bool FMissionCompletesTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Mission"));
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	int32 Completions = 0;
	Missions.OnMissionChanged.AddLambda([&](FGameplayTag, EMissionStatus Status) { Completions += Status == EMissionStatus::Complete; });

	TestTrue(TEXT("Not started at first"), Missions.GetStatus(TestMissionA) == EMissionStatus::NotStarted);
	UTEST_TRUE("Mission starts", Missions.StartMission(MakePetMission(10)));

	Send(Game, LimanTags::World_Event_Pet, 9);
	Send(Game, LimanTags::Cat_Action_Purr, 5);
	TestTrue(TEXT("Still active after 9 of 10"), Missions.GetStatus(TestMissionA) == EMissionStatus::Active);
	TestEqual(TEXT("Only pets are counted"), Progress(Game, TestMissionA), 9);

	Send(Game, LimanTags::World_Event_Pet);
	TestTrue(TEXT("Complete after the 10th"), Missions.GetStatus(TestMissionA) == EMissionStatus::Complete);

	Send(Game, LimanTags::World_Event_Pet);
	TestEqual(TEXT("Completion is announced once"), Completions, 1);
	TestFalse(TEXT("A finished mission does not start again"), Missions.StartMission(MakePetMission(10)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionOrderTest, "LimanPaws.Mission.StepsRunInOrder", LimanTestFlags)
bool FMissionOrderTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Mission"));
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	Missions.StartMission(MakeMission(TestMissionA, { { LimanTags::World_Event_Trinket_Collected, 2 }, { LimanTags::World_Event_Trinket_Given, 1 } }));

	Send(Game, LimanTags::World_Event_Trinket_Given);
	TestEqual(TEXT("An event for a later step is not counted early"), Progress(Game, TestMissionA), 0);

	Send(Game, LimanTags::World_Event_Trinket_Collected, 2);
	TestTrue(TEXT("Finishing the first step is not the end"), Missions.GetStatus(TestMissionA) == EMissionStatus::Active);
	TestEqual(TEXT("The second step starts from zero"), Progress(Game, TestMissionA), 0);

	Send(Game, LimanTags::World_Event_Trinket_Given);
	TestTrue(TEXT("The last step completes the mission"), Missions.GetStatus(TestMissionA) == EMissionStatus::Complete);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionPrerequisiteTest, "LimanPaws.Mission.WaitsForItsPrerequisites", LimanTestFlags)
bool FMissionPrerequisiteTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Mission"));
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	UMissionDataAsset* Second = MakeMission(TestMissionB, { { LimanTags::World_Event_Pet, 1 } });
	Second->PrerequisiteTags.AddTag(TestMissionA);

	TestFalse(TEXT("Refused before the first mission is finished"), Missions.StartMission(Second));
	Missions.StartMission(MakePetMission(1));
	Send(Game, LimanTags::World_Event_Pet);
	TestTrue(TEXT("Allowed afterwards"), Missions.StartMission(Second));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionRewardTest, "LimanPaws.Mission.ARewardCanUnlockAnotherMission", LimanTestFlags)
bool FMissionRewardTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Mission"));
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	UMissionDataAsset* First = MakePetMission(1);
	First->RewardTags.AddTag(TestReward);
	UMissionDataAsset* Second = MakeMission(TestMissionB, { { LimanTags::World_Event_Pet, 1 } });
	Second->PrerequisiteTags.AddTag(TestReward);

	Missions.StartMission(First);
	TestFalse(TEXT("Refused before the reward is earned"), Missions.StartMission(Second));
	Send(Game, LimanTags::World_Event_Pet);
	TestTrue(TEXT("Allowed afterwards"), Missions.StartMission(Second));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionFocusTest, "LimanPaws.Mission.FocusFollowsTheMissionBeingPlayed", LimanTestFlags)
bool FMissionFocusTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Mission"));
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	Missions.StartMission(MakePetMission(5));
	Missions.StartMission(MakeMission(TestMissionB, { { LimanTags::World_Event_Trinket_Given, 2 } }));
	TestEqual(TEXT("The first one started has focus"), Missions.GetFocusedMission(), TestMissionA.GetTag());

	Send(Game, LimanTags::World_Event_Trinket_Given);
	TestEqual(TEXT("Progress moves the focus"), Missions.GetFocusedMission(), TestMissionB.GetTag());

	Send(Game, LimanTags::World_Event_Trinket_Given);
	TestEqual(TEXT("Finishing hands it to a mission still open"), Missions.GetFocusedMission(), TestMissionA.GetTag());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionBadDataTest, "LimanPaws.Mission.RefusesUnfinishedData", LimanTestFlags)
bool FMissionBadDataTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Mission"));
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	AddExpectedMessagePlain(TEXT("cannot be started"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 4);

	TestFalse(TEXT("No mission"), Missions.StartMission(nullptr));
	TestFalse(TEXT("No steps, which would otherwise be finished at once"), Missions.StartMission(MakeMission(TestMissionA, {})));
	TestFalse(TEXT("No name"), Missions.StartMission(MakeMission(FGameplayTag(), { { LimanTags::World_Event_Pet, 1 } })));
	UMissionDataAsset* EmptyStep = MakePetMission(1);
	EmptyStep->Objectives.Add(nullptr);
	TestFalse(TEXT("A step left empty in the editor"), Missions.StartMission(EmptyStep));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionDataUntouchedTest, "LimanPaws.Mission.PlayingDoesNotChangeTheData", LimanTestFlags)
bool FMissionDataUntouchedTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Mission"));
	UMissionDataAsset* Mission = MakePetMission(3);
	Game.Get<UMissionSubsystem>().StartMission(Mission);
	Send(Game, LimanTags::World_Event_Pet, 2);
	TestEqual(TEXT("The copy being played advanced"), Progress(Game, TestMissionA), 2);
	TestEqual(TEXT("The data asset did not"), Mission->Objectives[0]->GetProgress(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionSurvivesRelaunchTest, "LimanPaws.Save.ProgressSurvivesARelaunch", LimanTestFlags)
bool FMissionSurvivesRelaunchTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Save"));
	Game.Get<UMissionSubsystem>().StartMission(MakePetMission(10));
	Send(Game, LimanTags::World_Event_Pet, 7);

	Game.Relaunch();
	TestTrue(TEXT("The mission picks up again"), Game.Get<UMissionSubsystem>().StartMission(MakePetMission(10)));
	TestEqual(TEXT("7 pets are remembered"), Progress(Game, TestMissionA), 7);

	Send(Game, LimanTags::World_Event_Pet, 3);
	Game.Relaunch();
	TestTrue(TEXT("A finished mission stays finished"), Game.Get<UMissionSubsystem>().GetStatus(TestMissionA) == EMissionStatus::Complete);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionNewGameTest, "LimanPaws.Save.NewGameForgetsEverything", LimanTestFlags)
bool FMissionNewGameTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Save"));
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	Missions.StartMission(MakePetMission(10));
	Send(Game, LimanTags::World_Event_Pet, 4);

	Game.Get<ULimanSaveSubsystem>().StartNewGame();
	TestTrue(TEXT("The running mission is dropped"), Missions.GetStatus(TestMissionA) == EMissionStatus::NotStarted);
	Missions.StartMission(MakePetMission(10));
	TestEqual(TEXT("It starts from zero"), Progress(Game, TestMissionA), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDamagedSaveTest, "LimanPaws.Save.DamagedFileStartsANewGameAndIsKept", LimanTestFlags)
bool FDamagedSaveTest::RunTest(const FString& Parameters)
{
	// Hand-made damage: cut short, one byte changed, empty, and not a save at all.
	const TArray<TPair<const TCHAR*, TFunction<void(TArray<uint8>&)>>> Damage = {
		{ TEXT("cut short"), [](TArray<uint8>& Bytes) { Bytes.SetNum(Bytes.Num() / 2); } },
		{ TEXT("one byte changed"), [](TArray<uint8>& Bytes) { Bytes[Bytes.Num() - 5] ^= 0xFF; } },
		{ TEXT("empty"), [](TArray<uint8>& Bytes) { Bytes.Reset(); } },
		{ TEXT("not a save"), [](TArray<uint8>& Bytes) { Bytes.Init(0x41, 64); } },
	};
	AddExpectedMessagePlain(TEXT("save file is damaged"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, Damage.Num());

	for (const auto& Case : Damage)
	{
		FTestGame Game(TEXT("Damaged"));
		Game.Get<UMissionSubsystem>().StartMission(MakePetMission(10));
		Send(Game, LimanTags::World_Event_Pet, 7);

		TArray<uint8> Bytes;
		UTEST_TRUE("There is a save to damage", FFileHelper::LoadFileToArray(Bytes, *Game.SavePath()) && Bytes.Num() > 16);
		Case.Value(Bytes);
		FFileHelper::SaveArrayToFile(Bytes, *Game.SavePath());

		Game.Relaunch();
		Game.Get<UMissionSubsystem>().StartMission(MakePetMission(10));
		TestEqual(FString::Printf(TEXT("%s: a new game starts"), Case.Key), Progress(Game, TestMissionA), 0);

		TArray<uint8> Kept;
		TestTrue(FString::Printf(TEXT("%s: the damaged file is kept"), Case.Key),
			FFileHelper::LoadFileToArray(Kept, *(Game.SavePath() + TEXT(".bak"))) && Kept == Bytes);
	}
	return true;
}

#endif
