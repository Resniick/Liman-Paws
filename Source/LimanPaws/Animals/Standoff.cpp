#include "Animals/Standoff.h"

namespace LimanStandoff
{
	constexpr float Watches = 1.6f;    // seconds
	constexpr float Lifts = 0.7f;      // seconds of warning before the paw comes down
	constexpr float StaysOpen = 1.1f;  // seconds
	constexpr float HisReach = 85.f;   // cm
	constexpr float MyReach = 75.f;    // cm
	constexpr float Escape = 350.f;    // cm
	constexpr float Struck = 0.25f;    // nerve the player loses to his paw
	constexpr float StruckArched = 0.1f;
	constexpr float Countered = 0.15f; // for swiping while he is ready for it
	constexpr float Hit = 0.25f;       // nerve he loses to a swipe in his opening
	constexpr float Stared = 0.05f;    // per second of an arched back
	constexpr float Hissed = 0.1f;
	constexpr float HissAgain = 3.f;   // seconds before another hiss means anything
	constexpr float Ready = 0.6f;
	constexpr float Recovers = 0.02f;  // per second, by itself
	constexpr float Groomed = 0.25f;   // per second
}

bool FStandoff::IsReady() const
{
	return Mine >= LimanStandoff::Ready;
}

void FStandoff::Begin()
{
	bOn = true;
	Beat = EBeat::Watching;
	BeatLeft = LimanStandoff::Watches;
	His = 1.f;
	SinceHiss = LimanStandoff::HissAgain;
}

FStandoff::EEnd FStandoff::Advance(float Seconds, bool bArched, float Distance, bool* bOutStruck)
{
	using namespace LimanStandoff;
	SinceHiss += Seconds;
	if (!bOn)
	{
		Mine = FMath::Min(Mine + Recovers * Seconds, 1.f);
		return EEnd::None;
	}
	if (Distance > Escape)
	{
		bOn = false;
		return EEnd::Left;
	}
	if (bArched)
	{
		His -= Stared * Seconds;
	}
	BeatLeft -= Seconds;
	if (BeatLeft <= 0.f)
	{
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
				Mine -= bArched ? StruckArched : Struck;
			}
			Beat = EBeat::Open;
			BeatLeft = StaysOpen;
			break;

		case EBeat::Open:
			Beat = EBeat::Watching;
			BeatLeft = Watches;
			break;
		}
	}
	return Judge();
}

FStandoff::EEnd FStandoff::Hiss()
{
	if (!bOn || SinceHiss < LimanStandoff::HissAgain)
	{
		return EEnd::None;
	}
	SinceHiss = 0.f;
	His -= LimanStandoff::Hissed;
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
		Beat = EBeat::Watching; // One to an opening.
		BeatLeft = LimanStandoff::Watches;
	}
	else
	{
		Mine -= LimanStandoff::Countered;
	}
	return Judge();
}

void FStandoff::Groom(float Seconds)
{
	if (!bOn)
	{
		Mine = FMath::Min(Mine + LimanStandoff::Groomed * Seconds, 1.f);
	}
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
