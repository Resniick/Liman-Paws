#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class ACatCharacter;
class AHumanCharacter;
class UInputAction;

/** Everything the screen shows while playing, worked out apart from how it is drawn. */
struct FHudView
{
	// The mission being played. Empty if there is none.
	FText MissionTitle;
	FText MissionStep;
	FText MissionProgress;

	/** What the player could do now, and the button for it. The button is null when it is only advice. */
	FText Hint;
	const UInputAction* HintAction = nullptr;

	/** The nearest person who can notice the cat, for the meter above their head. */
	TWeakObjectPtr<const AHumanCharacter> Person;
	float Affection = 0.f; // 0 to 1

	float Stamina = 1.f; // 0 to 1
	int32 Trinkets = 0;
};

LIMANPAWS_API FHudView ReadHud(const ACatCharacter& Cat);

/** Where the bottom middle of the meter goes, given where the head is on the screen. Never off the screen. */
LIMANPAWS_API FVector2D PlaceMeter(const FVector2D& Head, const FVector2D& Screen);
