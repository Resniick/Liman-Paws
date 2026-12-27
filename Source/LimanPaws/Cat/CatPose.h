#pragma once

#include "CoreMinimal.h"

/** The cat's bones, in the order of CatSkeleton.inl. */
namespace CatBone
{
	enum Type : int32
	{
#define LIMAN_BONE(Name, ...) Name,
#include "Cat/CatSkeleton.inl"
#undef LIMAN_BONE
		Count
	};
}

/** A bone of the cat as it was modelled: standing, with the ground at zero. X is forward, Y is right, in cm. */
struct FCatBoneRest
{
	FName Name;
	int32 Parent;
	FVector Joint;
	FVector End;
};

/** What the body is doing. Values between 0 and 1 are blended by UCatPoseComponent, so poses never snap. */
struct FCatPoseInput
{
	FCatPoseInput();

	float Speed = 0.f;         // cm/s along the ground
	float TurnRate = 0.f;      // degrees/s, right is positive
	float VerticalSpeed = 0.f; // cm/s
	float Stride = 0.f;        // 0 to 1 through one full step cycle; the left hind paw lands at 0
	float Time = 0.f;          // seconds, for breathing, ears and the tail

	/** Where each paw is, relative to the ground under the cat, and how far it is through a step (0 is on the ground). */
	FVector Paws[4];
	float PawAir[4] = {};

	float Air = 0.f;
	float Swim = 0.f;          // held up by water: long strokes, and the tail streaming behind
	float Dive = 0.f;          // under it: a wave through the whole body, like an otter
	float Stroke = 0.f;        // radians through one stroke
	float Effort = 0.f;        // 0 drifting, 1 swimming, more when it darts
	float Tilt = 0.f;          // degrees the nose points up, in water
	float Bank = 0.f;          // degrees the right side goes down, in water
	float Crouch = 0.f;
	float Loaf = 0.f;
	float Groom = 0.f;
	float Sit = 0.f;
	float Purr = 0.f;
	float Swipe = 0.f;
	float Arch = 0.f;          // back up and tail bristling, at another cat
	float Lunge = 0.f;         // cm the whole cat springs forward, in a pounce
	float Rear = 0.f;          // the front of it off the ground
	float Recoil = 0.f;        // just hit: head knocked aside, ears flat, thrown back
	float Squash = 0.f;        // landing after a jump
	float Gather = 0.f;        // getting ready to jump: low, with the weight on the hind legs
	float Balance = 0.f;       // on something narrow
	float Climb = 0.f;         // up a wall or a trunk; the ground is then that
	float Bunch = 0.f;         // the paws stand closer together than usual, for want of room
	FVector2D Over = FVector2D::ZeroVector; // cm the body moves to stay above them
	float TailRaise = 0.15f;   // see FCatTail
	float TailSwing = 0.f;     // degrees
	float TailAside = 0.f;     // degrees to the right, out of the way of something
	float TailLower = 0.f;     // degrees down, for the same reason
	float HeadAside = 0.f;     // degrees to the right, out of the way of a leg
	float HeadLower = 0.f;     // degrees down, out of the way of an arm
	float RubSide = 0.f;       // -1 to 1: leaning against someone to the left or right
	bool bLeftEyeShut = false; // for good, as its material shows. The lids leave it alone.
	FRotator Look = FRotator::ZeroRotator; // where the head points, relative to the body
};

/** Where each bone's joint is, and how far the bone is turned from how it was modelled. */
struct FCatPose
{
	FTransform Bones[CatBone::Count];
	float Lids = 0.f; // 0 is wide open, 1 closed
};

/** How a cat steps at a speed. Paws are front left, front right, back left, back right. */
struct FCatGait
{
	float Strides;   // full step cycles per second
	float Down;      // share of the cycle a paw is on the ground
	float Lands[4];  // when in the cycle each paw lands
	float Lift;      // cm
	float Width[2];  // sideways distance from the middle to a front and a hind paw, in cm
	float Walk, Trot, Gallop; // how much of each, together 1; all 0 when standing still
};

namespace CatPose
{
	const FCatBoneRest& Rest(int32 Bone);
	TConstArrayView<FName> Names();

	FCatGait GaitAt(float Speed);

	/** Up, down or along something steep: a pull with the front paws, a push with the hind paws. */
	FCatGait ClimbGait(float Speed);

	/** Where a paw is on a cat that stands still. */
	FVector StandingPaw(int32 Paw);

	/** How far the eyes are closed. Content cats half close them and blink slowly. Others only blink now and then. */
	float LidsAt(const FCatPoseInput& Input);

	FCatPose Compute(const FCatPoseInput& Input);

	/** The share of a pounce at which the paw lands. */
	constexpr float Contact = 0.45f;

	/** A pounce at another cat, from 0 to 1: draws back, springs up and at its face, and drops back where it was. */
	void Strike(FCatPoseInput& Input, float Share);
}
