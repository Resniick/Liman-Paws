#pragma once

#include "CoreMinimal.h"

/** The placeholder cat's rigid parts. Legs are front left, front right, back left, back right. */
namespace CatPart
{
	enum Type : int32
	{
		Front,
		Back,
		Head,
		UpperLeg0, UpperLeg1, UpperLeg2, UpperLeg3,
		LowerLeg0, LowerLeg1, LowerLeg2, LowerLeg3,
		Tail0, Tail1, Tail2, Tail3, Tail4,
		Count
	};
}

/** What the body is doing. Values between 0 and 1 are blended by UCatPoseComponent, so poses never snap. */
struct FCatPoseInput
{
	float Speed = 0.f;         // cm/s along the ground
	float TurnRate = 0.f;      // degrees/s, right is positive
	float VerticalSpeed = 0.f; // cm/s
	float Stride = 0.f;        // 0 to 1 through one full step cycle
	float Time = 0.f;          // seconds, for breathing and the tail

	float Air = 0.f;
	float Crouch = 0.f;
	float Loaf = 0.f;
	float Groom = 0.f;
	float Purr = 0.f;
	float Swipe = 0.f;
};

/** Where each part goes, relative to the ground under the cat. X is forward. */
struct FCatPose
{
	FTransform Parts[CatPart::Count];
};

namespace CatPose
{
	/** Length of each half of a leg, in cm. */
	constexpr float LegLength = 10.f;

	/** Full step cycles per second at a speed. */
	float StridesPerSecond(float Speed);

	FCatPose Compute(const FCatPoseInput& Input);
}
