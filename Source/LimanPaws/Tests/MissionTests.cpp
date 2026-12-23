#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/GameEventSubsystem.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanTags.h"
#include "HAL/PlatformFileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"
#include "Mission/Objective_CountEvent.h"
#include "Mission/Objective_EachOf.h"
#include "Mission/Objective_WinOverPeople.h"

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
	TestEqual(TEXT("The one just accepted has focus"), Missions.GetFocusedMission(), TestMissionB.GetTag());

	Send(Game, LimanTags::World_Event_Pet);
	TestEqual(TEXT("Progress moves the focus"), Missions.GetFocusedMission(), TestMissionA.GetTag());

	Send(Game, LimanTags::World_Event_Trinket_Given);
	TestEqual(TEXT("and moves it back"), Missions.GetFocusedMission(), TestMissionB.GetTag());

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionWaitsTest, "LimanPaws.Mission.WaitsUntilAcceptedAndThenGoesOn", LimanTestFlags)
bool FMissionWaitsTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Mission"));
	UMissionDataAsset* First = MakePetMission(10);
	UMissionDataAsset* Second = MakeMission(TestMissionB, { { LimanTags::World_Event_Pet, 1 } });
	Second->PrerequisiteTags.AddTag(TestMissionA);
	const TArray<TObjectPtr<UMissionDataAsset>> All = { First, nullptr, Second }; // A mission that could not be loaded must not stop the rest.
	const auto Missions = [&Game]() -> UMissionSubsystem& { return Game.Get<UMissionSubsystem>(); };

	Missions().SetMissions(All);
	TestEqual(TEXT("Both are known"), Missions().GetMissions().Num(), 2);
	TestTrue(TEXT("Nothing starts by itself"), Missions().GetStatus(TestMissionA) == EMissionStatus::NotStarted);
	TestTrue(TEXT("The first can be started, the second not yet"), Missions().CanStart(*First) && !Missions().CanStart(*Second));
	Send(Game, LimanTags::World_Event_Pet, 3);
	TestTrue(TEXT("Accepted"), Missions().StartMission(First));
	TestFalse(TEXT("It is no longer on offer"), Missions().CanStart(*First));
	TestEqual(TEXT("Counting starts then"), Progress(Game, TestMissionA), 0);

	Game.Relaunch(); // Right after accepting, before any progress.
	Missions().SetMissions(All);
	TestTrue(TEXT("It goes on without asking again"), Missions().GetStatus(TestMissionA) == EMissionStatus::Active);
	TestTrue(TEXT("The other still waits"), Missions().GetStatus(TestMissionB) == EMissionStatus::NotStarted);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionEachOfTest, "LimanPaws.Mission.EachOfCountsEveryThingOnce", LimanTestFlags)
bool FMissionEachOfTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Mission"));
	const auto Make = []
	{
		UMissionDataAsset* Mission = NewObject<UMissionDataAsset>();
		Mission->MissionTag = TestMissionA;
		UObjective_EachOf* Each = NewObject<UObjective_EachOf>(Mission);
		Each->EventTags = { LimanTags::Cat_Action_Groom, LimanTags::Cat_Action_Loaf, LimanTags::Cat_Action_Swipe };
		Mission->Objectives.Add(Each);
		return Mission;
	};
	const auto Shown = [&Game] { return Game.Get<UMissionSubsystem>().GetCurrentObjective(TestMissionA)->GetProgressText().ToString(); };
	Game.Get<UMissionSubsystem>().StartMission(Make());
	Send(Game, LimanTags::Cat_Action_Loaf, 5);
	TestEqual(TEXT("The same thing again does not count"), Shown(), FString(TEXT("1 / 3")));
	Send(Game, LimanTags::Cat_Action_Swipe);
	Game.Relaunch();
	Game.Get<UMissionSubsystem>().StartMission(Make());
	TestEqual(TEXT("It is remembered"), Shown(), FString(TEXT("2 / 3")));
	Send(Game, LimanTags::Cat_Action_Swipe);
	TestTrue(TEXT("and which ones they were"), Game.Get<UMissionSubsystem>().GetStatus(TestMissionA) == EMissionStatus::Active);
	Send(Game, LimanTags::Cat_Action_Groom);
	TestTrue(TEXT("All three"), Game.Get<UMissionSubsystem>().GetStatus(TestMissionA) == EMissionStatus::Complete);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionWinOverTest, "LimanPaws.Mission.PeopleWonOverEarlierCount", LimanTestFlags)
bool FMissionWinOverTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Mission"));
	UMissionSubsystem& Missions = Game.Get<UMissionSubsystem>();
	const auto Make = []
	{
		UMissionDataAsset* Mission = NewObject<UMissionDataAsset>();
		Mission->MissionTag = TestMissionA;
		UObjective_WinOverPeople* People = NewObject<UObjective_WinOverPeople>(Mission);
		People->RequiredCount = 2;
		Mission->Objectives.Add(People);
		return Mission;
	};
	// Someone who has been given a trinket does not want another, so that person has to count, or the mission could never be finished.
	ULimanSaveGame& Save = Game.Get<ULimanSaveSubsystem>().Get();
	Save.GiftedPeople.Add(TEXT("Kemal"));
	Missions.StartMission(Make());
	TestEqual(TEXT("One was won over before"), Progress(Game, TestMissionA), 1);
	Save.GiftedPeople.Add(TEXT("Osman"));
	Send(Game, LimanTags::World_Event_Trinket_Given);
	TestTrue(TEXT("The second finishes it"), Missions.GetStatus(TestMissionA) == EMissionStatus::Complete);

	Game.Get<ULimanSaveSubsystem>().StartNewGame();
	Game.Get<ULimanSaveSubsystem>().Get().GiftedPeople = { TEXT("Kemal"), TEXT("Osman") };
	int32 Completions = 0;
	Missions.OnMissionChanged.AddLambda([&](FGameplayTag, EMissionStatus Status) { Completions += Status == EMissionStatus::Complete; });
	TestTrue(TEXT("Both already won over"), Missions.StartMission(Make()));
	TestTrue(TEXT("It is finished as soon as it is accepted"), Missions.GetStatus(TestMissionA) == EMissionStatus::Complete && Completions == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFirstVersionSaveTest, "LimanPaws.Save.AGameFromTheFirstVersionGoesOn", LimanTestFlags)
bool FFirstVersionSaveTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Charm = FGameplayTag::RequestGameplayTag(TEXT("Mission.HarborCharm"));
	const TArray<TObjectPtr<UMissionDataAsset>> All = { MakeMission(Charm, { { LimanTags::World_Event_Pet, 10 } }) };

	// A file as 0.1.0 wrote it: the same marker and checksum, and no version among the values.
	FTestGame Game(TEXT("Save"));
	const auto LoadOld = [&](ULimanSaveGame* Old)
	{
		TArray<uint8> Data, File;
		UGameplayStatics::SaveGameToMemory(Old, Data);
		const uint32 Header[2] = { 0x31574150, FCrc::MemCrc32(Data.GetData(), Data.Num()) };
		File.Append(reinterpret_cast<const uint8*>(Header), sizeof(Header));
		File.Append(Data);
		FFileHelper::SaveArrayToFile(File, *Game.SavePath());
		Game.Relaunch();
		Game.Get<UMissionSubsystem>().SetMissions(All);
	};
	ULimanSaveGame* Played = NewObject<ULimanSaveGame>();
	Played->Missions.Add(Charm).Progress = 7;
	Played->TrinketsHeld = 1;
	LoadOld(Played);
	TestEqual(TEXT("The mission goes on where it was"), Progress(Game, Charm), 7);
	TestEqual(TEXT("with what was carried"), Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld, 1);

	// The first version began its only mission by itself, and saved it only once someone had petted the cat.
	ULimanSaveGame* Barely = NewObject<ULimanSaveGame>();
	Barely->TrinketsHeld = 1;
	LoadOld(Barely);
	TestEqual(TEXT("Also without a single pet"), Progress(Game, Charm), 0);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplacedSaveTest, "LimanPaws.Save.StartingOverKeepsTheOldGameAsAFile", LimanTestFlags)
bool FReplacedSaveTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Save"));
	Game.Get<UMissionSubsystem>().StartMission(MakePetMission(10));
	Send(Game, LimanTags::World_Event_Pet, 7);
	TArray<uint8> Before, Kept;
	UTEST_TRUE("There is a save", FFileHelper::LoadFileToArray(Before, *Game.SavePath()));
	Game.Get<ULimanSaveSubsystem>().StartNewGame();
	TestTrue(TEXT("The old game can still be found"), FFileHelper::LoadFileToArray(Kept, *(Game.SavePath() + TEXT(".old"))) && Kept == Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInterruptedSaveTest, "LimanPaws.Save.SurvivesACrashWhileSaving", LimanTestFlags)
bool FInterruptedSaveTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Save"));
	Game.Get<UMissionSubsystem>().StartMission(MakePetMission(10));
	Send(Game, LimanTags::World_Event_Pet, 7);
	// The power went between removing the old file and putting the new one in its place.
	UTEST_TRUE("The new file is still under its temporary name", IFileManager::Get().Move(*(Game.SavePath() + TEXT(".tmp")), *Game.SavePath()));
	Game.Relaunch();
	TestTrue(TEXT("The menu offers to continue"), Game.Get<ULimanSaveSubsystem>().HasSaveFile());
	Game.Get<UMissionSubsystem>().StartMission(MakePetMission(10));
	TestEqual(TEXT("Nothing is lost"), Progress(Game, TestMissionA), 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockedSaveTest, "LimanPaws.Save.NeverOverwritesAFileItCannotRead", LimanTestFlags)
bool FLockedSaveTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Save"));
	Game.Get<UMissionSubsystem>().StartMission(MakePetMission(10));
	Send(Game, LimanTags::World_Event_Pet, 7);
	TArray<uint8> Before, Kept;
	UTEST_TRUE("There is a save", FFileHelper::LoadFileToArray(Before, *Game.SavePath()));
	AddExpectedMessagePlain(TEXT("cannot be read right now"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	AddExpectedMessagePlain(TEXT("Could not save the game"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1);
	AddExpectedMessagePlain(TEXT("LimanPaws"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1); // What Unreal says about the file itself.
	{
		// Another program, such as a backup, holds the file.
		const TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*Game.SavePath(), /*bAppend*/ true, /*bAllowRead*/ false));
		UTEST_TRUE("The file is locked", Lock.IsValid());
		Game.Relaunch();
		TestFalse(TEXT("Saving waits rather than replace it"), Game.Get<ULimanSaveSubsystem>().Write());
	}
	TestTrue(TEXT("Once it is free, saving works"), Game.Get<ULimanSaveSubsystem>().Write());
	TestTrue(TEXT("and the old game is kept"), FFileHelper::LoadFileToArray(Kept, *(Game.SavePath() + TEXT(".bak"))) && Kept == Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaveVersionTest, "LimanPaws.Save.KnowsWhichVersionWroteIt", LimanTestFlags)
bool FSaveVersionTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Save"));
	TestEqual(TEXT("Files from before there were versions count as 0"), GetDefault<ULimanSaveGame>()->Version, 0);
	Game.Get<ULimanSaveSubsystem>().Write();
	Game.Relaunch();
	TestEqual(TEXT("The version is in the file"), Game.Get<ULimanSaveSubsystem>().Get().Version, ULimanSaveGame::CurrentVersion);

	Game.Get<ULimanSaveSubsystem>().Get().Version = 99;
	Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld = 3;
	Game.Get<ULimanSaveSubsystem>().Write();
	AddExpectedMessagePlain(TEXT("newer version of the game"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	Game.Relaunch();
	TestEqual(TEXT("A save from a later game is not guessed at"), Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld, 0);
	TestTrue(TEXT("but kept"), IFileManager::Get().FileExists(*(Game.SavePath() + TEXT(".bak"))));
	return true;
}

#endif
