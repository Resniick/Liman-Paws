#pragma once

#include "CoreMinimal.h"

/**
 * Two cats staring each other down, apart from how either of them looks. Nerve runs from 1 to 0 and whoever runs out of it
 * first gives way. The rival goes round and round: he watches, lifts a paw, strikes, and is off balance for a moment.
 * Distances are in cm, between the two.
 */
struct LIMANPAWS_API FStandoff
{
	enum class EBeat : uint8 { Watching, Lifting, Open };
	enum class EEnd : uint8 { None, Won, Lost, Left };

	bool bOn = false;
	EBeat Beat = EBeat::Watching;
	float Mine = 1.f; // the player's cat's nerve. It lasts from one standoff to the next.
	float His = 1.f;

	/** Whether the player's cat has the nerve to start one. */
	bool IsReady() const;

	void Begin();

	/** Time goes by. bArched is the player's cat holding its back up. bOutStruck is set when the rival's paw comes down. */
	EEnd Advance(float Seconds, bool bArched, float Distance, bool* bOutStruck = nullptr);

	EEnd Hiss();
	EEnd Swipe(float Distance);

	/** Licking a paw brings nerve back quickly, but not with the rival at hand. */
	void Groom(float Seconds);

private:
	EEnd Judge();

	float BeatLeft = 0.f;  // seconds
	float SinceHiss = 0.f; // seconds
};
