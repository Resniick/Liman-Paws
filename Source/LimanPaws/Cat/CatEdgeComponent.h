#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CatEdgeComponent.generated.h"

/**
 * Cats do not fall off things. Where the ground ends, above water or not, the cat stops with its paws on the edge and looks
 * down. Only when it is pushed on for a moment does it jump: soon from a bench, later from a wall, and last of all into water.
 */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatEdgeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Seconds of being pushed on at the edge before the cat jumps into water. */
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

	/** Seconds until it jumps down onto the ground: at least, for every metre, and at most. */
	UPROPERTY(EditAnywhere, Category = "Edge")
	float NerveForDrop = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Edge")
	float NervePerMetre = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Edge")
	float NerveForDeepest = 1.2f;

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

	/** Whether there is water below the edge. */
	bool IsAboveWater() const { return bWater; }

	/** How much of a jump it is to the cat: about half for a small one, 1 for a wall or water. It crouches as deep as that. */
	float GetRespect() const;

	/** At the edge, and asked to go on. */
	bool IsHesitating() const { return bHesitating; }

	/** How close the cat is to jumping, from 0 to 1. */
	float GetNerve() const { return Nerve; }

private:
	/**
	 * Follows the ground along a direction, also down stairs and slopes, to where it ends. Returns how far a small ball rolls
	 * before it drops off, in cm, or a negative number. OutOver is a place in the air just past that.
	 */
	float FindEnd(const FVector& Along, float Furthest, FVector* OutOver = nullptr) const;

	/** Puts a place on the ground there. Returns false if there is none within a step. */
	bool FindGround(FVector& Place) const;

	/** What is below the end of the ground: water, or a drop of how many cm. */
	void LookDown(const FVector& Over);

	/** Whether a push means over the edge, rather than along it or away from it. */
	bool IsOutward(const FVector& Push) const;

	FVector Out = FVector::ZeroVector;
	float Left = 0.f;   // cm until the cat stands at the edge
	float Drop = 0.f;   // cm
	float Nerve = 0.f;
	float Stuck = 0.f;  // seconds that something has kept it from walking along the edge
	bool bWater = false;
	bool bHesitating = false;
};
