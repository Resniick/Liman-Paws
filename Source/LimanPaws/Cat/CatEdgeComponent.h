#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CatEdgeComponent.generated.h"

/**
 * Cats do not walk into the sea by accident. Where the ground ends above water, the cat stops with its paws on the edge
 * and looks down. Only when it is pushed on for a while does it jump.
 */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatEdgeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Seconds of being pushed on at the edge before the cat jumps. */
	UPROPERTY(EditAnywhere, Category = "Edge")
	float NerveSeconds = 1.3f;

	/** How far from the edge the middle of the cat stops, in cm: with the front paws on it. */
	UPROPERTY(EditAnywhere, Category = "Edge")
	float StandBack = 13.f;

	/** How hard the cat brakes before an edge, in cm/s². */
	UPROPERTY(EditAnywhere, Category = "Edge")
	float Brake = 1300.f;

	/** Seconds until it jumps when there is something out there to land on, such as a boat. */
	UPROPERTY(EditAnywhere, Category = "Edge")
	float NerveForLanding = 0.8f;

	/**
	 * Keeps a velocity from carrying the cat over the edge. Pushed out over it, the cat stops altogether. Pushed along it,
	 * it walks along. Called by the cat's movement for every step it takes.
	 */
	void Hold(FVector& Velocity, const FVector& Push, float Seconds);

	/**
	 * Moves time forward. bPushed is whether the player, and not the cat's own plans, asks it to go on, and bLanding whether
	 * there is something out there to land on. Returns true when the cat dares to jump.
	 */
	bool Advance(float Seconds, const FVector& Push, bool bPushed, bool bLanding);

	/** Forgets about the edge, for a cat that has left the ground. */
	void Leave();

	/** The way over the edge, flat. Zero when there is none close by. */
	const FVector& GetOut() const { return Out; }

	/** At the edge, and asked to go on. */
	bool IsHesitating() const { return bHesitating; }

	/** How close the cat is to jumping, from 0 to 1. */
	float GetNerve() const { return Nerve; }

private:
	/** Looks along a direction for the end of the ground above water. Returns how far a small ball rolls before it drops off, in cm, or a negative number. */
	float FindEnd(const FVector& Along, float Furthest) const;
	bool HasGround(const FVector& Place) const;

	/** Whether a cat that runs off here as fast as it came would end up in the water, past whatever lies at the foot of the wall. */
	bool FallsIntoWater(const FVector& From, const FVector& Along) const;

	/** Whether a push means over the edge, rather than along it or away from it. */
	bool IsOutward(const FVector& Push) const;

	FVector Out = FVector::ZeroVector;
	float Left = 0.f;   // cm until the cat stands at the edge
	float Rush = 0.f;   // cm/s: how fast it came to this edge. Braking does not make the drop any safer.
	float Nerve = 0.f;
	bool bHesitating = false;
};
