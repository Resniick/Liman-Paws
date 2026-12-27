#pragma once

#include "CoreMinimal.h"
#include "Cat/CatPose.h"

struct FCatPaw
{
	FVector Place = FVector::ZeroVector; // in the world as the frame turns it, on the ground when down
	FVector From = FVector::ZeroVector;  // where this step began, relative to the body
	float Air = 0.f;                     // 0 to 1 through the step
	bool bDown = true;
	FVector Shift = FVector::ZeroVector; // from where it would step to where there is something to stand on, in the world

	/** The last place that had no ground, and the closest one that does. Looking for it takes a while. */
	FVector Sought = FVector(UE_BIG_NUMBER);
	FVector Hold = FVector::ZeroVector;
};

/** Gives the height of the ground at a place, if there is any about as high as the cat stands. Both as the frame turns them. */
using FCatGroundAt = TFunctionRef<TOptional<float>(const FVector&)>;

/** Decides when and where each paw steps. A paw that is down stays where it is in the world until it steps again. */
struct LIMANPAWS_API FCatSteps
{
	FCatPaw Paws[4];
	float Stride = 0.f;

	/** The furthest to the side that a paw is put, in cm. Little for a cat on a beam: it puts one paw before the other. */
	float Widest = 100.f;

	/** Steps as one climbs: both front paws, then both hind paws. */
	bool bClimbs = false;

	/** On a wall, the turn from standing on the ground to standing on that. Paws that are down stay where they are. */
	void SetFrame(const FQuat& Turn);
	const FQuat& GetFrame() const { return Frame; }

	/** Where a paw really is. */
	FVector InTheWorld(int32 Paw) const { return Frame.RotateVector(Paws[Paw].Place); }

	/** All paws right under the cat, also while it falls. The next Advance puts them on the ground. */
	void Stand(const FTransform& Body);

	/** Body is the ground under the cat: where it is now, a moment after the last call. */
	void Advance(float DeltaTime, const FTransform& Body, const FVector& Velocity, float TurnRate, FCatGroundAt GroundAt);

	/** What the cat stands on has moved, from one place to another, and the paws on it with it. */
	void Carry(const FTransform& From, const FTransform& To);

	/** Passes the paws on to the pose. */
	void Tell(FCatPoseInput& Input, const FTransform& Body) const;

private:
	void Step(float DeltaTime, const FTransform& Body, const FVector& Velocity, float TurnRate, FCatGroundAt GroundAt);

	/** The place itself if there is ground, or else the closest place where a paw can stand, at the height of the ground. */
	static FVector FindHold(FCatPaw& Paw, const FVector& Place, FCatGroundAt GroundAt);

	FVector Stance(int32 Index) const;

	/** A place in the world as the frame turns it. */
	FTransform Turned(const FTransform& Body) const { return FTransform(Frame.Inverse() * Body.GetRotation(), Frame.UnrotateVector(Body.GetLocation())); }

	FQuat Frame = FQuat::Identity;
	FTransform Last = FTransform::Identity;
	bool bStanding = false; // the paws have been put on the ground once
	bool bLanding = false;  // the paws were placed under the body and have not found the ground yet
};
