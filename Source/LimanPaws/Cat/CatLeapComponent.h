#pragma once

#include "CoreMinimal.h"
#include "Cat/CatLeap.h"
#include "Components/ActorComponent.h"
#include "CatLeapComponent.generated.h"

class UCatBehaviorComponent;
class UCatMovementComponent;

/**
 * How the cat jumps: it looks for something ahead to jump onto, gathers itself, and leaps just as high and far as that is.
 * That can be a table, the next roof, or a boat below the pier: anything that stands up from the ground or the water on the way.
 * Without anything to jump onto it is a light hop, longer the faster the cat runs.
 */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatLeapComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** The highest thing a cat jumps onto, in cm. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float HighestRise = 170.f;

	/** How far ahead the cat looks for something to jump onto, in cm: standing or walking, and running. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float Reach = 220.f;

	UPROPERTY(EditAnywhere, Category = "Leap")
	float RunningReach = 260.f;

	/** The same across water, where it cannot walk closer first. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float ReachAcrossWater = 320.f;

	/** How far above the edge the paws pass, in cm. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float Clearance = 13.f;

	/** A jump onto nothing in particular, in cm. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float HopHeight = 42.f;

	/** The same for a jump down, where it only has to get away from the edge. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float ClearanceDown = 5.f;

	/** How fast it goes forward on its way down, in cm/s, and how far that takes it at most, in cm. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float PushDown = 170.f;

	UPROPERTY(EditAnywhere, Category = "Leap")
	float FurthestPushDown = 140.f;

	/** Seconds the cat gathers itself: for a hop, and for the hardest jump it can make. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float GatherForHop = 0.16f;

	UPROPERTY(EditAnywhere, Category = "Leap")
	float GatherForHardest = 0.68f;

	/** The same in the middle of a run, where the last stride is the preparation. */
	UPROPERTY(EditAnywhere, Category = "Leap")
	float GatherOnTheRun = 0.07f;

	/**
	 * Starts a jump the way the cat is going, or facing when it stands. Returns false if it cannot jump now.
	 * A plain one only goes up, also when there is something to land on.
	 */
	bool Request(bool bPlain = false);

	/** The way it would go. */
	FVector GetWay() const;

	/** Looks for something to land on that way, without jumping yet. HasTarget and GetLanding tell what it found. */
	void Consider(const FVector& Way);

	/** Looks for the best place to come down past the end of the ground, that way or else straight Out. */
	void ConsiderDown(const FVector& Way, const FVector& Out);

	/** Jumps at once onto what Consider found, or else out into the open, this high and this fast. */
	void Spring(const FVector& Open, float Height, float Speed);

	/** Moves time forward. Called once per frame by the cat's movement, before it moves. */
	void Advance(float Seconds);

	bool IsGathering() const { return Phase == EPhase::Gathering; }
	bool IsLeaping() const { return Phase == EPhase::Leaping; }
	bool IsOnTheRun() const { return bOnTheRun; }
	bool HasTarget() const { return bTarget; }

	/** How far the preparation is, from 0 to 1. */
	float GetGathered() const { return IsGathering() ? FMath::Clamp(Time / GatherSeconds, 0.f, 1.f) : 0.f; }

	/** How high or far the jump is going to be, from 0 for a hop to 1 for the hardest. */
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

	/** What there is at a place to stand on, from as high as the cat jumps to well below it. */
	enum class ETop : uint8 { Ground, Nothing, Inside };

	/** Looks for something to land on along a direction and, where a miss would end in the water, a little to the sides. Sets Direction. */
	bool Look(const FVector& Way);

	/** Looks along a direction for the nearest thing with room for a cat on top. bOutWater is whether there is water just ahead. */
	bool FindLanding(const FVector& Along, bool& bOutWater);

	/** Looks along a direction for a place to come down: not too far, and rather a crate on the way than all the way to the ground. */
	bool FindWayDown(const FVector& Along);

	/** Whether a cat fits on a place, and through the air on its way there. */
	bool CanReach(const FVector& Place, float EdgeAhead) const;

	ETop FindTop(const FVector& Place, float& OutHeight) const;

	FCatLeap PlanOnto(const FVector& Place, float EdgeAhead) const;
	void LaunchOnto();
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
	bool bDown = false;
	bool bOnTheRun = false;
	float Time = 0.f; // seconds in this phase
	float GatherSeconds = 0.f;
	float Effort = 0.f;
};
