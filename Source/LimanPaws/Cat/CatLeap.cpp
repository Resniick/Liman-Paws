#include "Cat/CatLeap.h"

FCatLeap FCatLeap::Onto(const FVector& Feet, const FVector& Landing, float Edge, float Clearance, float Gravity)
{
	const FVector Way = Landing - Feet;
	const float Top = FMath::Max(float(Way.Z), 0.f) + FMath::Max(Clearance, 0.14f * float(Way.Size2D()));
	const float ToTop = FMath::Sqrt(2.f * Top / Gravity);
	const float FromTop = FMath::Sqrt(2.f * (Top - float(Way.Z)) / Gravity);

	FCatLeap Leap;
	Leap.Start = Feet;
	Leap.Direction = Way.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	Leap.RiseSpeed = Gravity * ToTop;
	Leap.Seconds = ToTop + FromTop;
	Leap.Distance = Way.Size2D();
	Leap.EdgeAt = FMath::Clamp(Edge, 0.f, Leap.Distance);
	Leap.EdgeClear = FMath::Max(ToTop - FromTop, 0.f); // Falling back to the edge takes as long as rising from it to the top.
	return Leap;
}

FCatLeap FCatLeap::Free(const FVector& Feet, const FVector& Direction, float Height, float Speed, float Gravity)
{
	FCatLeap Leap;
	Leap.Start = Feet;
	Leap.Direction = Direction.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	Leap.RiseSpeed = FMath::Sqrt(2.f * Height * Gravity);
	Leap.Seconds = 2.f * Leap.RiseSpeed / Gravity;
	Leap.Distance = Speed * Leap.Seconds;
	Leap.EdgeAt = Leap.Distance;
	return Leap;
}

float FCatLeap::Along(float Time) const
{
	if (Seconds <= 0.f)
	{
		return Distance;
	}
	const float Even = Distance * FMath::Clamp(Time / Seconds, 0.f, 1.f);
	if (Distance * EdgeClear / Seconds <= EdgeAt)
	{
		return Even; // From far enough away, one smooth arc passes over the edge.
	}
	return Time < EdgeClear ? EdgeAt * Time / EdgeClear : FMath::Lerp(EdgeAt, Distance, FMath::Clamp((Time - EdgeClear) / (Seconds - EdgeClear), 0.f, 1.f));
}
