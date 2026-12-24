#pragma once

#include "CoreMinimal.h"

/**
 * One jump, worked out before the cat leaves the ground. Places are where the feet are, in cm.
 * Going up onto something close, the cat first rises past the edge and only then moves in over it. The further it goes, the
 * higher the arc.
 */
struct LIMANPAWS_API FCatLeap
{
	FVector Start = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector; // flat
	float RiseSpeed = 0.f;                      // cm/s upwards at the start
	float Seconds = 0.f;                        // until it lands
	float Distance = 0.f;                       // cm along the ground
	float EdgeAt = 0.f;                         // cm along the ground that may not be passed before EdgeClear
	float EdgeClear = 0.f;                      // seconds until the feet are above the edge

	/** Onto a place, higher or lower. Edge is how far away the edge in front of it is, and Clearance how far above both ends the feet pass at least. */
	static FCatLeap Onto(const FVector& Feet, const FVector& Landing, float Edge, float Clearance, float Gravity);

	/** To wherever it ends: this high and this fast. */
	static FCatLeap Free(const FVector& Feet, const FVector& Direction, float Height, float Speed, float Gravity);

	/** How far along the ground the cat is after some seconds, in cm. */
	float Along(float Time) const;
};
