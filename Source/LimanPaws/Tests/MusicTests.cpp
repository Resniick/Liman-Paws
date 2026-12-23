#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Audio/MusicDirectorSubsystem.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanTags.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"
#include "Mission/Objective_CountEvent.h"

namespace
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TestCombatMission, "Mission.AutomationTest.Combat");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMusicShuffleTest, "LimanPaws.Audio.ShuffleNeverRepeatsATrack", LimanTestFlags)
bool FMusicShuffleTest::RunTest(const FString& Parameters)
{
	FRandomStream Random(1234);
	TSet<int32> Heard;
	int32 Last = INDEX_NONE, Repeats = 0;
	for (int32 Play = 0; Play < 200; ++Play)
	{
		const int32 Next = UMusicDirectorSubsystem::PickNextTrack(3, Last, Random);
		UTEST_TRUE("The pick is one of the three tracks", Next >= 0 && Next < 3);
		Repeats += Next == Last;
		Heard.Add(Next);
		Last = Next;
	}
	TestEqual(TEXT("Back-to-back repeats"), Repeats, 0);
	TestEqual(TEXT("Different tracks heard"), Heard.Num(), 3);
	TestEqual(TEXT("A single track is allowed to repeat"), UMusicDirectorSubsystem::PickNextTrack(1, 0, Random), 0);
	TestEqual(TEXT("No tracks means no pick"), UMusicDirectorSubsystem::PickNextTrack(0, INDEX_NONE, Random), int32(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMusicFallbackTest, "LimanPaws.Audio.CombatWithoutATrackFallsBack", LimanTestFlags)
bool FMusicFallbackTest::RunTest(const FString& Parameters)
{
	const FMusicPlan Calm = UMusicDirectorSubsystem::ResolveMood(LimanTags::Music_Mood_Ambient, 0);
	TestTrue(TEXT("Calm music is clear and at full volume"), Calm.AmbientVolume == 1.f && Calm.AmbientLowPass == 0.f);
	TestFalse(TEXT("Calm music has no extra layers"), Calm.bCombatTrack || Calm.bTensionLayer);

	const FMusicPlan Fallback = UMusicDirectorSubsystem::ResolveMood(LimanTags::Music_Mood_Combat, 0);
	TestFalse(TEXT("No combat track to play"), Fallback.bCombatTrack);
	TestTrue(TEXT("The tension layer stands in"), Fallback.bTensionLayer);
	TestEqual(TEXT("Ambient volume drops"), Fallback.AmbientVolume, 0.4f);
	TestEqual(TEXT("Ambient is muffled"), Fallback.AmbientLowPass, 800.f);

	const FMusicPlan Combat = UMusicDirectorSubsystem::ResolveMood(LimanTags::Music_Mood_Combat, 1);
	TestTrue(TEXT("A combat track is used once there is one"), Combat.bCombatTrack && !Combat.bTensionLayer);
	TestEqual(TEXT("and the ambient track makes way"), Combat.AmbientVolume, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMusicFollowsMissionTest, "LimanPaws.Audio.MoodFollowsTheMissionBeingPlayed", LimanTestFlags)
bool FMusicFollowsMissionTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Music"));
	UMissionDataAsset* Mission = NewObject<UMissionDataAsset>();
	Mission->MissionTag = TestCombatMission;
	Mission->MusicMood = LimanTags::Music_Mood_Combat;
	UObjective_CountEvent* Objective = NewObject<UObjective_CountEvent>(Mission);
	Objective->EventTag = LimanTags::Cat_Action_Swipe;
	Mission->Objectives.Add(Objective);

	UMusicDirectorSubsystem& Music = Game.Get<UMusicDirectorSubsystem>();
	TestEqual(TEXT("Calm at first"), Music.GetMood(), LimanTags::Music_Mood_Ambient.GetTag());
	Game.Get<UMissionSubsystem>().StartMission(Mission);
	TestEqual(TEXT("Tense during the mission"), Music.GetMood(), LimanTags::Music_Mood_Combat.GetTag());

	FLimanGameEvent Event;
	Event.Tag = LimanTags::Cat_Action_Swipe;
	Game.Get<UGameEventSubsystem>().Broadcast(Event);
	TestEqual(TEXT("Calm again when it is over"), Music.GetMood(), LimanTags::Music_Mood_Ambient.GetTag());
	return true;
}

#endif
