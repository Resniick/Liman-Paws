#pragma once

#include "CoreMinimal.h"

/** The waves of the sea as Tools/liman_waves.py draws them, for whatever floats on them. The two must agree: the numbers are the same, and a test compares them. */
namespace LimanSwell
{
	/** How far the waves have moved the water that lies at a place when the sea is still, in cm. Time is the world's, in seconds. */
	LIMANPAWS_API FVector Move(const FVector2D& Still, double Time);

	/** How high the water stands above the still sea at a place, in cm. */
	LIMANPAWS_API float HeightAt(const FVector2D& Place, double Time);
}
