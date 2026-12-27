#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class ACatCharacter;
class AHumanCharacter;
class UInputAction;
enum class EHumanMood : uint8;

/** Everything the screen shows while playing, worked out apart from how it is drawn. */
struct FHudView
{
	// The mission being played, or where to get one. Empty if there is neither.
	FText MissionTitle;
	FText MissionStep;
	FText MissionProgress;

	/** What the player could do now, and the button for it. The button is null when it is only advice. */
	FText Hint;
	const UInputAction* HintAction = nullptr;

	/** The nearest person who can notice the cat, for the meter above their head. */
	TWeakObjectPtr<const AHumanCharacter> Person;
	float Affection = 0.f; // 0 to 1

	/** Someone with something new to say, for the mark above their head. */
	TWeakObjectPtr<const AActor> Giver;
	FText GiverName;

	/** A fight: who the other is, and what nerve is left, 0 to 1. Empty when there is none. */
	FText Rival;
	float MyNerve = 1.f;
	float HisNerve = 1.f;

	float Stamina = 1.f; // 0 to 1
	float Breath = 1.f;  // 0 to 1, less than 1 only after diving
	int32 Trinkets = 0;
};

LIMANPAWS_API FHudView ReadHud(const ACatCharacter& Cat);

/** In a word or a few, such as "curious". */
LIMANPAWS_API FText DescribeMood(EHumanMood Mood);

/** Where the bottom middle of the meter goes, given where the head is on the screen. Never off the screen. */
LIMANPAWS_API FVector2D PlaceMeter(const FVector2D& Head, const FVector2D& Screen);

/**
 * Where the mark goes that leads to someone. Where is their place on the screen, if they are in front of the camera.
 * When they are not on the screen, it waits at the side the player has to turn to.
 */
LIMANPAWS_API FVector2D PlaceMark(const FVector2D& Where, bool bInFront, bool bToTheRight, const FVector2D& Screen);
