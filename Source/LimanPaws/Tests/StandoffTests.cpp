#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animals/Standoff.h"

namespace
{
	using EBeat = FStandoff::EBeat;
	using EEnd = FStandoff::EEnd;
	constexpr float Frame = 1.f / 60.f;

	/** Waits, arched or not, until the rival is at a beat. */
	void Until(FStandoff& Standoff, EBeat Beat, float Distance, bool bArched = false)
	{
		for (int32 Frames = 0; Frames < 600 && Standoff.bOn && Standoff.Beat != Beat; ++Frames)
		{
			Standoff.Advance(Frame, bArched, Distance);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStandoffWinTest, "LimanPaws.Animals.Standoff.WellTimedSwipesWin", LimanTestFlags)

bool FStandoffWinTest::RunTest(const FString&)
{
	FStandoff Standoff;
	Standoff.Begin();
	EEnd End = EEnd::None;
	for (int32 Turn = 0; Turn < 4 && Standoff.bOn; ++Turn)
	{
		Until(Standoff, EBeat::Lifting, 120.f); // Out of his reach.
		Until(Standoff, EBeat::Open, 120.f);
		End = Standoff.Swipe(60.f); // and in again
	}
	TestTrue(TEXT("Four well timed swipes win"), End == EEnd::Won);
	TestEqual(TEXT("without a scratch"), Standoff.Mine, 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStandoffLoseTest, "LimanPaws.Animals.Standoff.StandingThereLoses", LimanTestFlags)

bool FStandoffLoseTest::RunTest(const FString&)
{
	FStandoff Standoff;
	Standoff.Begin();
	EEnd End = EEnd::None;
	for (int32 Frames = 0; Frames < 3600 && End == EEnd::None; ++Frames)
	{
		End = Standoff.Advance(Frame, false, 60.f);
	}
	TestTrue(TEXT("Standing in reach and doing nothing loses"), End == EEnd::Lost);
	Standoff.Begin();
	TestEqual(TEXT("and the next fight starts fresh"), Standoff.Mine, 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStandoffMovesTest, "LimanPaws.Animals.Standoff.EveryMoveHasItsMoment", LimanTestFlags)

bool FStandoffMovesTest::RunTest(const FString&)
{
	FStandoff Standoff;
	Standoff.Begin();
	Standoff.Swipe(60.f);
	TestTrue(TEXT("A swipe while he watches costs the one who swipes"), Standoff.Mine < 1.f && Standoff.His == 1.f);
	Standoff.Swipe(200.f);
	TestEqual(TEXT("From far off it is only air"), Standoff.Mine, 0.85f, 0.001f);

	const auto Struck = [](bool bBlocks, float Distance)
	{
		FStandoff Other;
		Other.Begin();
		Until(Other, EBeat::Lifting, 60.f);
		Until(Other, EBeat::Open, Distance, bBlocks);
		return 1.f - Other.Mine;
	};
	TestTrue(TEXT("Blocking takes the sting out of his paw"), Struck(true, 60.f) < Struck(false, 60.f) / 2.f);
	TestEqual(TEXT("Jumping back takes all of it"), Struck(false, 120.f), 0.f);

	Standoff.Begin();
	Until(Standoff, EBeat::Lifting, 60.f);
	for (int32 Frames = 0; Frames < 1200; ++Frames)
	{
		Standoff.Advance(Frame, true, 60.f);
		if (Standoff.Beat == EBeat::Watching)
		{
			break;
		}
	}
	TestTrue(TEXT("Blocking for ever never wins"), Standoff.His == 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStandoffLessonTest, "LimanPaws.Animals.Standoff.ALessonWaitsForTheCat", LimanTestFlags)

bool FStandoffLessonTest::RunTest(const FString&)
{
	FStandoff Standoff;
	Standoff.Begin(true);
	const auto Wait = [&Standoff](float Seconds, bool bBlocks)
	{
		for (int32 Frames = 0; Frames < Seconds / Frame; ++Frames)
		{
			Standoff.Advance(Frame, bBlocks, 60.f);
		}
	};
	Wait(10.f, false);
	TestTrue(TEXT("His paw stays up"), Standoff.Beat == EBeat::Lifting && Standoff.Mine == 1.f);
	Wait(0.5f, true);
	TestTrue(TEXT("until the cat blocks"), Standoff.Beat == EBeat::Open);
	Wait(10.f, false);
	TestTrue(TEXT("and he stays off balance"), Standoff.Beat == EBeat::Open);
	Standoff.Swipe(60.f);
	TestTrue(TEXT("until it swipes, which ends the lesson"), Standoff.His < 1.f && !Standoff.bLesson);
	return true;
}

#endif
