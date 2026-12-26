#pragma once

#include "CoreMinimal.h"

/**
 * A fight between two cats, apart from how either of them looks. It is a duel of nerve, from 1 to 0, and whoever runs out
 * first gives way. The rival goes round and round: he watches, lifts a paw, strikes, and is off balance for a moment.
 * Distances are in cm, between the two.
 */
struct LIMANPAWS_API FStandoff
{
	enum class EBeat : uint8 { Watching, Lifting, Open };
	enum class EEnd : uint8 { None, Won, Lost };

	bool bOn = false;
	EBeat Beat = EBeat::Watching;
	float Mine = 1.f; // the player's cat's nerve
	float His = 1.f;

	/** A first fight: he waits with his paw up until the cat defends, and stays off balance until it swipes. */
	bool bLesson = false;

	/** Both start fresh. */
	void Begin(bool bAsLesson = false);

	/** Time goes by. bBlocks is the player's cat holding its back up. bOutStruck is set when the rival's paw comes down. */
	EEnd Advance(float Seconds, bool bBlocks, float Distance, bool* bOutStruck = nullptr);

	EEnd Swipe(float Distance);

private:
	EEnd Judge();

	float BeatLeft = 0.f; // seconds
};
