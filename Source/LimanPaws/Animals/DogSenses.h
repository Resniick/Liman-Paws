#pragma once

#include "CoreMinimal.h"

/**
 * How fast a lying dog grows interested in a cat that runs about, per second. It gets up when the sum reaches 1.
 * Distance along the ground in cm, speed in cm/s.
 */
LIMANPAWS_API float DogAlarmRate(float Distance, float CatSpeed);
