#include "Animals/Standoff.h"

namespace LimanStandoff
{
	constexpr float Watches = 1.6f;    // seconds
	constexpr float Lifts = 0.8f;      // seconds of warning before the paw comes down
	constexpr float StaysOpen = 1.2f;  // seconds
	constexpr float Seen = 0.3f;       // seconds: in a lesson, how long the paw still hangs once the cat defends
	constexpr float HisReach = 85.f;   // cm
	constexpr float MyReach = 75.f;    // cm
	constexpr float Struck = 0.25f;    // nerve the player loses to his paw
	constexpr float Blocked = 0.05f;   // or with its back up
	constexpr float Countered = 0.15f; // for swiping while he is ready for it
	constexpr float Hit = 0.25f;       // nerve he loses to a swipe in his opening
}

void FStandoff::Begin(bool bAsLesson)
{
	bOn = true;
	bLesson = bAsLesson;
	Beat = EBeat::Watching;
	BeatLeft = LimanStandoff::Watches;
	Mine = 1.f;
	His = 1.f;
}

FStandoff::EEnd FStandoff::Advance(float Seconds, bool bBlocks, float Distance, bool* bOutStruck)
{
	using namespace LimanStandoff;
	if (!bOn)
	{
		return EEnd::None;
	}
	BeatLeft -= Seconds;
	if (bLesson && Beat == EBeat::Lifting && !bBlocks && Distance <= HisReach)
	{
		BeatLeft = FMath::Max(BeatLeft, Seen);
	}
	if (BeatLeft > 0.f || (bLesson && Beat == EBeat::Open))
	{
		return EEnd::None;
	}
	switch (Beat)
	{
	case EBeat::Watching:
		Beat = EBeat::Lifting;
		BeatLeft = Lifts;
		break;

	case EBeat::Lifting:
		if (bOutStruck)
		{
			*bOutStruck = true;
		}
		if (Distance <= HisReach)
		{
			Mine -= bBlocks ? Blocked : Struck;
		}
		Beat = EBeat::Open;
		BeatLeft = StaysOpen;
		break;

	case EBeat::Open:
		Beat = EBeat::Watching;
		BeatLeft = Watches;
		break;
	}
	return Judge();
}

FStandoff::EEnd FStandoff::Swipe(float Distance)
{
	if (!bOn || Distance > LimanStandoff::MyReach)
	{
		return EEnd::None;
	}
	if (Beat == EBeat::Open)
	{
		His -= LimanStandoff::Hit;
		bLesson = false;
		Beat = EBeat::Watching; // One to an opening.
		BeatLeft = LimanStandoff::Watches;
	}
	else if (!bLesson)
	{
		Mine -= LimanStandoff::Countered;
	}
	return Judge();
}

FStandoff::EEnd FStandoff::Judge()
{
	constexpr float Nothing = 0.001f;
	if (His <= Nothing)
	{
		bOn = false;
		His = 0.f;
		return EEnd::Won;
	}
	if (Mine <= Nothing)
	{
		bOn = false;
		Mine = 0.f;
		return EEnd::Lost;
	}
	return EEnd::None;
}
