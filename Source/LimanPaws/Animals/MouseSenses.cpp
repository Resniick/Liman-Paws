#include "Animals/MouseSenses.h"

float MouseAlarmRate(const FMouseSenses& Senses)
{
	constexpr float Range = 400.f;    // cm: further off than this, nothing is noticed
	constexpr float WalkSpeed = 100.f; // cm/s
	constexpr float Hearing = 1.3f;   // per second, for a cat walking right beside it
	constexpr float Sight = 0.6f;     // per second, for a cat right before its nose

	const float Near = FMath::Max(0.f, 1.f - Senses.Distance / Range);
	const float Noise = FMath::Square(Senses.CatSpeed / WalkSpeed); // Soft paws are far quieter than quick ones.
	return Near * (Hearing * Noise + Sight * FMath::Max(0.f, Senses.Ahead));
}
