#pragma once

#include "CoreMinimal.h"

/** A person's rigid parts. Left comes before right. */
namespace HumanPart
{
	enum Type : int32
	{
		Torso,
		Head,
		UpperArm0, UpperArm1,
		LowerArm0, LowerArm1,
		UpperLeg0, UpperLeg1,
		LowerLeg0, LowerLeg1,
		Count
	};
}

/** Values between 0 and 1 are blended by UHumanPoseComponent. */
struct FHumanPoseInput
{
	float Speed = 0.f;  // cm/s
	float Stride = 0.f; // 0 to 1 through two steps
	float Time = 0.f;   // seconds

	float Look = 0.f; // looking down at the cat
	float Pet = 0.f;  // crouched, stroking the cat
	float Huff = 0.f; // annoyed: arms crossed

	FVector Cat = FVector(45.f, 6.f, 27.f); // where on the cat to put a hand, relative to the ground under the person
	float Reach[2] = {};                    // how much each hand goes there, while petting
	float Twist = 0.f;                      // degrees the upper body turns towards the cat, while petting
};

/** Relative to the ground under the person. X is forward. */
struct FHumanPose
{
	FTransform Parts[HumanPart::Count];
};

namespace HumanPose
{
	/** Length of each half, in cm. */
	constexpr float LegHalf = 44.f;
	constexpr float ArmHalf = 28.f;

	FHumanPose Compute(const FHumanPoseInput& Input);

	/** The hand a crouching person uses for a cat: 0 left, 1 right, or INDEX_NONE out of reach. Prefers the hand already in use. */
	int32 HandFor(const FVector& Cat, int32 InUse, float Twist);

	/** How far a crouching person turns their upper body for a cat, in degrees. */
	float TwistFor(const FVector& Cat);
}
