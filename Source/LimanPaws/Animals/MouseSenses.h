#pragma once

#include "CoreMinimal.h"

/** What a mouse can tell about the cat right now. */
struct FMouseSenses
{
	float Distance = 0.f; // cm along the ground
	float CatSpeed = 0.f; // cm/s: stalk 60, walk 100, brisk 165, sprint 420

	/** 1 when the cat is straight in front of the mouse's nose, -1 when it is straight behind. */
	float Ahead = 0.f;
};

/**
 * How fast a mouse grows alarmed, per second. It bolts when the sum reaches 1, so 0.5 means two seconds of this
 * and it is gone. 0 means it has not noticed anything.
 */
LIMANPAWS_API float MouseAlarmRate(const FMouseSenses& Senses);
