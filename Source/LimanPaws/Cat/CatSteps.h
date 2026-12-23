#pragma once

#include "CoreMinimal.h"
#include "Cat/CatPose.h"

struct FCatPaw
{
	FVector Place = FVector::ZeroVector; // in the world, on the ground when down
	FVector From = FVector::ZeroVector;  // where this step began, relative to the body
	float Air = 0.f;                     // 0 to 1 through the step
	bool bDown = true;
};

/** Decides when and where each paw steps. A paw that is down stays where it is in the world until it steps again. */
struct LIMANPAWS_API FCatSteps
{
	FCatPaw Paws[4];
	float Stride = 0.f;

	/** All paws on the ground, right under the cat. */
	void Stand(const FTransform& Body);

	/** Body is the ground under the cat: where it is now, a moment after the last call. GroundAt gives the height of the ground at a place in the world. */
	void Advance(float DeltaTime, const FTransform& Body, const FVector& Velocity, float TurnRate, TFunctionRef<float(const FVector&)> GroundAt);

	/** Passes the paws on to the pose. */
	void Tell(FCatPoseInput& Input, const FTransform& Body) const;

private:
	void Step(float DeltaTime, const FTransform& Body, const FVector& Velocity, float TurnRate, TFunctionRef<float(const FVector&)> GroundAt);

	FTransform Last = FTransform::Identity;
	bool bStanding = false; // the paws have been put on the ground once
};
