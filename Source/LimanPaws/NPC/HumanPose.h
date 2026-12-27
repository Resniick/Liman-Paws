#pragma once

#include "CoreMinimal.h"

/** A person's bones, in the order of HumanSkeleton.inl. Everyone has the same. */
namespace HumanBone
{
	enum Type : int32
	{
#define LIMAN_BONE(Name, ...) Name,
#include "NPC/HumanSkeleton.inl"
#undef LIMAN_BONE
		Count
	};
}

/** A bone as it was modelled: standing, arms held out and down, soles at zero. X is forward, Y is right, in cm. */
struct FHumanBoneRest
{
	FName Name;
	int32 Parent;
	FVector Joint;
	FVector End;
};

/** What a person is doing. Values between 0 and 1 are blended by UHumanPoseComponent. Of two hands or feet, left is 0. */
struct FHumanPoseInput
{
	float Speed = 0.f;  // cm/s
	float Stride = 0.f; // 0 to 1 through two steps; the left heel lands at 0
	float Time = 0.f;   // seconds

	float Pet = 0.f;  // crouched, stroking the cat
	float Huff = 0.f; // annoyed: arms crossed
	float Sit = 0.f;  // on a seat about 46 cm high, hands on the knees
	float Hold = 0.f; // the right hand at Held, as if holding something
	FVector Held = FVector(30.f, 14.f, 100.f);
	float Front = 0.f; // cm the belly and clothes stand out further than usual, for arms to go around

	/** All places are relative to the ground under the person. */
	FVector Cat = FVector(42.f, 6.f, 27.f); // where on the cat to put a hand
	float Reach[2] = {};                    // how much each hand goes there, while petting
	float Twist = 0.f;                      // degrees the upper body turns towards the cat, while petting

	FVector Seen = FVector(100.f, 0.f, 25.f); // what they look at
	float Look = 0.f;                         // how much they do

	float Blink = 0.f;
	float Smile = 0.f; // -1 to 1
	float Brows = 0.f; // -1 drawn together, 1 raised
};

/** Where each bone's joint is, and how far the bone is turned from how it was modelled. X is forward. */
struct FHumanPose
{
	FTransform Bones[HumanBone::Count];
};

namespace HumanPose
{
	const FHumanBoneRest& Rest(int32 Bone);
	TConstArrayView<FName> Names();

	/** How far a person comes with a left and a right step, at a speed in cm/s. */
	float CmPerCycle(float Speed);

	FHumanPose Compute(const FHumanPoseInput& Input);

	/** The middle of a palm: as modelled, and in a pose. */
	FVector PalmAt(int32 Side);
	FVector Palm(const FHumanPose& Pose, int32 Side);

	/** Which way the back of a hand faces, as modelled. */
	FVector BackOfHand(int32 Side);

	/** The hand a crouching person uses for a cat: 0 left, 1 right, or INDEX_NONE out of reach. Prefers the hand already in use. */
	int32 HandFor(const FVector& Cat, int32 InUse, float Twist);

	/** How far a crouching person turns their upper body for a cat, in degrees. */
	float TwistFor(const FVector& Cat);
}
