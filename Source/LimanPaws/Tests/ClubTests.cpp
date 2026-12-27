#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animals/DancingCat.h"
#include "Audio/MusicDirectorSubsystem.h"
#include "Core/LimanTags.h"
#include "World/Club.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClubMusicTest, "LimanPaws.World.Club.ItsMusicTakesOverInside", LimanTestFlags)
bool FClubMusicTest::RunTest(const FString&)
{
	FCatGame Game;
	Game.Spawn<AClub>(FVector(2000.f, 0.f, 0.f));
	UMusicDirectorSubsystem& Music = Game.Get<UMusicDirectorSubsystem>();
	Game.Cat->SetActorLocation(FVector(0.f, 0.f, 20.f));
	Game.Run(0.5f);
	TestFalse(TEXT("Outside, the town plays"), Music.GetMood() == LimanTags::Music_Mood_Elsewhere);

	Game.Cat->SetActorLocation(FVector(1900.f, 100.f, 20.f));
	Game.Run(0.5f);
	TestTrue(TEXT("In at the club, its own music"), Music.GetMood() == LimanTags::Music_Mood_Elsewhere);
	TestTrue(TEXT("and the town's is silent"), UMusicDirectorSubsystem::ResolveMood(Music.GetMood(), 1).AmbientVolume < 0.01f);

	Game.Cat->SetActorLocation(FVector(0.f, 0.f, 20.f));
	Game.Run(0.5f);
	TestTrue(TEXT("Out again"), Music.GetMood() == LimanTags::Music_Mood_Ambient);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDanceTest, "LimanPaws.World.Club.TheCatsDanceInTime", LimanTestFlags)
bool FDanceTest::RunTest(const FString&)
{
	const FCatDance Down = ADancingCat::Move(0.f, 0), Up = ADancingCat::Move(0.5f, 0), Again = ADancingCat::Move(1.f, 0);
	TestTrue(TEXT("It bounces between one beat and the next"), Up.Height > Down.Height + 3.f && FMath::IsNearlyEqual(Again.Height, Down.Height, 0.01f));
	TestTrue(TEXT("The paw goes up on every other beat"), ADancingCat::Move(0.5f, 0).Paw > 0.5f && ADancingCat::Move(1.5f, 0).Paw < 0.1f);
	TestTrue(TEXT("Not all cats at once"), !FMath::IsNearlyEqual(ADancingCat::Move(0.5f, 1).Paw, Up.Paw, 0.1f) || !FMath::IsNearlyEqual(ADancingCat::Move(0.5f, 1).Turn, Up.Turn, 1.f));
	return true;
}

#endif
