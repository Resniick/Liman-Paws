#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "AffectionRules.generated.h"

UENUM()
enum class EHumanMood : uint8
{
	Neutral, // minding their own business
	Curious, // has noticed the cat and can be charmed
	Charmed, // has just petted the cat and is content for a while
	Annoyed, // the cat was loud
	Wary     // grumpy: wants a gift before anything else
};

/** One thing the cat did near a person. */
struct FAffectionInput
{
	FGameplayTag Action;
	EHumanMood Mood = EHumanMood::Neutral;

	/** How long it went on. Purring arrives in slices of one frame; a meow counts as 1. */
	float Seconds = 0.f;
};

/** How much a person's affection changes. A pet needs 100. */
LIMANPAWS_API float ScoreAffection(const FAffectionInput& Input);
