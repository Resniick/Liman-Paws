#pragma once

#include "CoreMinimal.h"

/**
 * What the tail is up to. On a stroll it hangs low behind the cat and comes up a little now and then. It goes straight up
 * to greet someone. In turns it lags behind and swings past, like anything long and loose.
 */
struct LIMANPAWS_API FCatTail
{
	float Raise = 0.15f; // 0 is low behind the cat, 1 straight up
	float Swing = 0.f;   // degrees, positive while the cat turns right

	/** Where it meets something, it bends: degrees to the right, and degrees down. */
	float Aside = 0.f;
	float Lower = 0.f;

	/** Moves time forward. Cats with another Seed have other moods. */
	void Advance(float Seconds, float TurnRate, bool bGreeting);

	/**
	 * Bends the tail out of the way. Gap is how far the tail is from the nearest thing, in cm, below zero inside it. Out is the
	 * way out of that, seen from the cat: X forward, Y right. Free is the side with more room, -1 left or 1 right.
	 */
	void Avoid(float Seconds, float Gap, const FVector& Out, float Free);

	explicit FCatTail(int32 Seed = 0) : Dice(Seed) {}

private:
	FRandomStream Dice;
	float Mood = 0.15f;
	float MoodLeft = 2.f; // seconds
	float SwingSpeed = 0.f;
};
