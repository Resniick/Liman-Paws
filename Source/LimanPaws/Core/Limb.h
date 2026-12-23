#pragma once

#include "CoreMinimal.h"

/**
 * Poses a limb made of two rigid halves so it reaches from a joint to a point. The middle bends towards Pole.
 * Meshes hang down from their joint, so their up axis points back at it. A point out of reach is reached towards.
 */
inline void SolveLimb(const FVector& Joint, const FVector& Reach, const FVector& Pole, float Half, FTransform& Upper, FTransform& Lower)
{
	const FVector Direction = (Reach - Joint).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
	const float Length = FMath::Clamp(float(FVector::Dist(Reach, Joint)), 1.f, 2.f * Half - 0.05f);
	const FVector Bend = FVector::VectorPlaneProject(Pole, Direction).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
	const FVector Middle = Joint + Direction * (Length / 2.f) + Bend * FMath::Sqrt(Half * Half - Length * Length / 4.f);
	const FVector End = Joint + Direction * Length;
	Upper = FTransform(FRotationMatrix::MakeFromZX(Joint - Middle, FVector::ForwardVector).ToQuat(), Joint);
	Lower = FTransform(FRotationMatrix::MakeFromZX(Middle - End, FVector::ForwardVector).ToQuat(), Middle);
}
