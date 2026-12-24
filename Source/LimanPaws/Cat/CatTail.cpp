#include "Cat/CatTail.h"

namespace LimanTail
{
	constexpr float Stiffness = 46.f; // 1/s²: it swings about once a second
	constexpr float Damping = 4.2f;   // 1/s: and once or twice before it hangs still
	constexpr float Furthest = 20.f;  // degrees
	constexpr float HighestMood = 0.6f;

	constexpr float Clear = 2.5f;     // cm it keeps from people: about as thick as its fur
	constexpr float Loose = 2.f;      // cm more before it straightens again
	constexpr float Bending = 26.f;   // degrees a second for every cm too close
	constexpr float Fastest = 260.f;  // degrees a second
}

void FCatTail::Advance(float Seconds, float TurnRate, bool bGreeting)
{
	MoodLeft -= Seconds;
	if (MoodLeft <= 0.f)
	{
		MoodLeft = Dice.FRandRange(2.5f, 7.f);
		Mood = LimanTail::HighestMood * FMath::Square(Dice.FRand()); // Mostly low.
	}
	Raise = FMath::FInterpTo(Raise, bGreeting ? 1.f : Mood, Seconds, bGreeting ? 3.f : 1.3f);

	const float Wanted = FMath::Clamp(TurnRate / 300.f, -1.f, 1.f) * LimanTail::Furthest;
	for (float Left = FMath::Min(Seconds, 0.25f); Left > 0.f; Left -= 1.f / 120.f) // Small steps, so that a slow PC swings it alike.
	{
		const float Step = FMath::Min(Left, 1.f / 120.f);
		SwingSpeed += ((Wanted - Swing) * LimanTail::Stiffness - SwingSpeed * LimanTail::Damping) * Step;
		Swing += SwingSpeed * Step;
	}
}

void FCatTail::Avoid(float Seconds, float Gap, const FVector& Out, float Free)
{
	const float TooClose = LimanTail::Clear - Gap;
	if (TooClose > 0.f)
	{
		// Straight above or behind there is no better side than the free one.
		const float Bend = FMath::Min(TooClose * LimanTail::Bending, LimanTail::Fastest) * Seconds;
		Aside = FMath::Clamp(Aside + Bend * FMath::Clamp(float(Out.Y) + 0.6f * Free, -1.f, 1.f), -80.f, 80.f);
		Lower = FMath::Clamp(Lower + Bend * FMath::Max(0.2f - float(Out.Z), 0.f), 0.f, 60.f);
	}
	else if (TooClose < -LimanTail::Loose)
	{
		Aside = FMath::FInterpTo(Aside, 0.f, Seconds, 1.6f);
		Lower = FMath::FInterpTo(Lower, 0.f, Seconds, 1.6f);
	}
}
