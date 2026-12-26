#include "Animals/DogSenses.h"

float DogAlarmRate(float Distance, float CatSpeed)
{
	constexpr float Range = 500.f;    // cm
	constexpr float Ignored = 170.f;  // cm/s: a brisk walk is nobody's business
	constexpr float Interest = 0.01f; // per second for each cm/s faster than that, right beside it

	const float Near = FMath::Max(0.f, 1.f - Distance / Range);
	return Near * Interest * FMath::Max(0.f, CatSpeed - Ignored);
}
