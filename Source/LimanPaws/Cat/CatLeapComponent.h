#pragma once

#include "CoreMinimal.h"
#include "Cat/CatLeap.h"
#include "Components/ActorComponent.h"
#include "CatLeapComponent.generated.h"

class UCatBehaviorComponent;
class UCatMovementComponent;

/**
 * How the cat jumps: it looks for something ahead to jump onto, gathers itself, and leaps just as high as that is.
 * Without anything to jump onto it is a light hop, longer the faster the cat runs.
 */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatLeapComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** The highest thing a cat jumps onto, in cm. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float HighestRise = 120.f;

	/** How far ahead the cat looks for something to jump onto, in cm: standing or walking, and running. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float Reach = 110.f;

	UPROPERTY(EditAnywhere, Category = "Leap")
	float RunningReach = 200.f;

	/** How far above the edge the paws pass, in cm. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float Clearance = 13.f;

	/** A jump onto nothing in particular, in cm. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float HopHeight = 42.f;

	/** Seconds the cat gathers itself: for a hop, and for the highest thing it can jump onto. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float GatherForHop = 0.16f;

	UPROPERTY(EditAnywhere, Category = "Leap")
	float GatherForHighest = 0.62f;

	/** The same in the middle of a run, where the last stride is the preparation. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float GatherOnTheRun = 0.07f;

	/** Starts a jump the way the cat is going, or facing when it stands. Returns false if it cannot jump now. */
	bool Request();

	/** Jumps at once, without looking for anything to land on. */
	void Spring(const FVector& Direction, float Height, float Speed);

	/** Moves time forward. Called once per frame by the cat's movement, before it moves. */
	void Advance(float Seconds);

	bool IsGathering() const { return Phase == EPhase::Gathering; }
	bool IsLeaping() const { return Phase == EPhase::Leaping; }
	bool IsOnTheRun() const { return bOnTheRun; }
	bool HasTarget() const { return bTarget; }

	/** How far the preparation is, from 0 to 1. */
	float GetGathered() const { return IsGathering() ? FMath::Clamp(Time / GatherSeconds, 0.f, 1.f) : 0.f; }

	/** How high the jump is going to be, from 0 for a hop to 1 for the highest. */
	float GetEffort() const { return Effort; }

	/** The way the jump goes, flat. */
	const FVector& GetDirection() const { return Direction; }

	/** Where the cat lands, if it jumps onto something. */
	const FVector& GetLanding() const { return Landing; }

	/** A step back while gathering, in cm/s, for a cat that stands with its nose against what it wants to jump onto. */
	FVector GetDrift() const;

	virtual void BeginPlay() override;

private:
	enum class EPhase : uint8 { None, Gathering, Leaping };

	/** Looks along a direction for the nearest thing with room for a cat on top. */
	bool FindLanding(const FVector& Along, float Furthest);

	/** Whether a cat fits on a place, and can get there over the edge from where it is. */
	bool CanReach(const FVector& Place) const;

	/** How high the first ground is under a place. Returns false if there is none that a cat can stand on. */
	bool FindTop(const FVector& Place, float From, float To, float& OutHeight) const;

	void Launch(const FCatLeap& Leap);
	FVector GetFeet() const;

	UPROPERTY()
	TObjectPtr<UCatMovementComponent> Movement;

	UPROPERTY()
	TObjectPtr<UCatBehaviorComponent> Behavior;

	EPhase Phase = EPhase::None;
	FCatLeap Plan;
	FVector Direction = FVector::ForwardVector;
	FVector Landing = FVector::ZeroVector;
	FVector Edge = FVector::ZeroVector; // the near edge of what the cat jumps onto
	bool bTarget = false;
	bool bOnTheRun = false;
	float Time = 0.f; // seconds in this phase
	float GatherSeconds = 0.f;
	float Effort = 0.f;
};
