#pragma once

#include "CoreMinimal.h"

/** What there is at a place, from a little above it to a little below. */
enum class ECatGround : uint8
{
	Ground,
	Nothing,
	Blocked // the inside of something that stands there
};

/** Looks at a place and gives the height of the ground there. */
using FCatProbe = TFunctionRef<ECatGround(const FVector& Place, float& OutHeight)>;

/** How much there is to stand on around a place: more than enough, a beam to balance on, or the top of a post. */
struct LIMANPAWS_API FCatFooting
{
	enum class EKind : uint8 { None, Wide, Beam, Post };

	EKind Kind = EKind::None;
	FVector Middle = FVector::ZeroVector;         // of the beam beside the place, or of the post
	FVector Along = FVector::ForwardVector;       // the way a beam runs, flat. The opposite is as good.
	float Width = 0.f;                            // cm

	bool IsNarrow() const { return Kind == EKind::Beam || Kind == EKind::Post; }

	/** Feels around a place at the height of the ground. */
	static FCatFooting Feel(const FVector& Place, FCatProbe Probe);

	/** Whether a beam goes on this far from a place in its middle, also round a gentle bend. */
	static bool GoesOn(const FVector& Middle, const FVector& Along, float Distance, FCatProbe Probe);

	/** Looks in a world at what stands still there. */
	static ECatGround Look(const AActor& Cat, const FVector& Place, float& OutHeight);
};
