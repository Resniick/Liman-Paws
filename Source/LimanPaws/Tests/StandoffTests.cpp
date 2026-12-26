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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStandoffLoseTest, "LimanPaws.Animals.Standoff.StandingThereLosesAndGroomingRestores", LimanTestFlags)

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
	TestFalse(TEXT("No nerve for another go"), Standoff.IsReady());
	Standoff.Groom(3.f);
	TestTrue(TEXT("until it has groomed"), Standoff.IsReady());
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

	Standoff.Hiss();
	const float After = Standoff.His;
	Standoff.Hiss();
	TestTrue(TEXT("A hiss unsettles him, once"), After < 1.f && Standoff.His == After);

	const auto Struck = [this](bool bArched)
	{
		FStandoff Other;
		Other.Begin();
		Until(Other, EBeat::Open, 60.f, bArched);
		return 1.f - Other.Mine;
	};
	TestTrue(TEXT("An arched back takes the sting out of his paw"), Struck(true) < Struck(false));

	TestTrue(TEXT("Walking away ends it"), Standoff.Advance(Frame, false, 400.f) == EEnd::Left && !Standoff.bOn);
	Standoff.Begin();
	TestEqual(TEXT("and next time he is fresh"), Standoff.His, 1.f);
	return true;
}

#endif
