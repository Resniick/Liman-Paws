#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/FileHelper.h"
#include "Tests/Snapshot.h"

/**
 * Pictures of any places in the town, for looking at what has been built. Saved/look.txt has a line for each picture:
 * where the camera is, what it looks at, and how wide it sees: x y z x y z degrees. The picture is Saved/Pictures/Look.png.
 * A line "cat x y z yaw" puts the cat somewhere first, and "cmd ..." is typed into the console.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLookAroundTest, "LimanVisual.Look", LimanTestFlags | EAutomationTestFlags::NonNullRHI)

bool FLookAroundTest::RunTest(const FString&)
{
	TArray<FString> Lines;
	FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectSavedDir() / TEXT("look.txt")));
	if (Lines.IsEmpty())
	{
		AddInfo(TEXT("Saved/look.txt says where to look. There is none, so no pictures."));
		return true;
	}

	FTestGame Game(TEXT("Look"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	// A still camera never gets Nanite's finer levels, so far things would show holes that nobody playing sees.
	IConsoleVariable* Nanite = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite"));
	const int32 Before = Nanite->GetInt();
	Nanite->Set(0);
	ON_SCOPE_EXIT { Nanite->Set(Before); };
	for (const FString& Line : Lines)
	{
		TArray<FString> Words;
		Line.ParseIntoArrayWS(Words);
		if (Line.StartsWith(TEXT("cmd ")))
		{
			GEngine->Exec(Game.Instance->GetWorld(), *Line.RightChop(4));
		}
		if (Words.Num() >= 5 && Words[0] == TEXT("cat"))
		{
			APawn* Cat = Game.Instance->GetFirstLocalPlayerController()->GetPawn();
			Cat->TeleportTo(FVector(FCString::Atof(*Words[1]), FCString::Atof(*Words[2]), FCString::Atof(*Words[3])), FRotator(0.f, FCString::Atof(*Words[4]), 0.f), false, true);
		}
	}
	Game.Run(6.f); // So that people and cats have taken their poses, and things that move are under way.

	const FIntPoint Size(1280, 720);
	TArray<TArray<FColor>> Pictures;
	for (const FString& Line : Lines)
	{
		TArray<FString> Words;
		Line.ParseIntoArrayWS(Words);
		if (Words.Num() < 7 || Words[0] == TEXT("cat"))
		{
			continue;
		}
		const auto Number = [&Words](int32 Index) { return FCString::Atof(*Words[Index]); };
		Pictures.Add(LimanSnapshot::Take(*Game.Instance->GetWorld(), FVector(Number(0), Number(1), Number(2)), FVector(Number(3), Number(4), Number(5)), Size, Number(6), /*bLevelExposure*/ true));
	}
	return TestTrue(TEXT("Saved"), LimanSnapshot::SaveSheet(TEXT("Look"), Pictures, Size, Pictures.Num() > 1 ? 2 : 1));
}

#endif
