#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "World/ClimbArea.h"
#include "CatClimbComponent.generated.h"

class UCatLeapComponent;
class UCatMovementComponent;
class UCatStaminaComponent;

/**
 * Climbs plants on walls and tree trunks with its claws. In the air the cat catches hold of one it jumps at. Pushing towards the
 * surface goes up, away from it down, and along it sideways. At the top it leaps over the edge.
 */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatClimbComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Speeds in cm/s. */
	UPROPERTY(EditAnywhere, Category = "Climb")
	float UpSpeed = 95.f;

	UPROPERTY(EditAnywhere, Category = "Climb")
	float DownSpeed = 75.f;

	UPROPERTY(EditAnywhere, Category = "Climb")
	float SideSpeed = 60.f;

	/** A tired cat slides down with its claws in. */
	UPROPERTY(EditAnywhere, Category = "Climb")
	float SlideSpeed = 110.f;

	/** Stamina a second, while it climbs and while it only hangs on. */
	UPROPERTY(EditAnywhere, Category = "Climb")
	float Cost = 8.f;

	UPROPERTY(EditAnywhere, Category = "Climb")
	float HangCost = 2.f;

	bool IsClimbing() const;

	/** What a jump that way would catch hold of, or null. */
	const AClimbArea* FindAhead(const FVector& Way) const;
	bool SeesHold(const FVector& Way) const { return FindAhead(Way) != nullptr; }

	/** Pushes off, away from the surface. */
	void LetGo();

	/** Over the edge it stands at, tail first, if there is something to climb below it. Returns false if there is not. */
	bool ClimbDown(const FVector& Out);

	/** Catches hold in the air. Called once per frame by the cat's movement, before it moves. */
	void Advance(float Seconds);

	/** Moves along the surface, in place of walking or falling. */
	void Move(float Seconds);

	/** The surface under its belly. Only means something while climbing. */
	const FClimbHold& GetHold() const { return Hold; }

	/** How far it has turned to the right from straight up, in degrees. */
	float GetLean() const { return Lean; }

	/** 0 while it stands on the ground, 1 with its belly to the surface, and in between on its way over an edge. */
	float GetUpright() const;

	/** Where a paw touches the surface, straight in from a place. */
	FVector SurfaceUnder(const FVector& Place) const;

	virtual void BeginPlay() override;

private:
	void Catch(const AClimbArea& On);
	void End(const FVector& Velocity);

	/** Leaps onto what is above the surface, if it is close enough. */
	bool GoOver();

	/** The way to the nearest side where nothing is overhead: 1 is right, -1 left, and 0 if there is none. */
	float FindWayPast(const FVector& Right) const;

	/** Nothing is in the way of the cat between two places. */
	bool IsFree(const FVector& From, const FVector& To) const;

	float Past = 0.f; // the way it is going round something overhead, or 0

	void AnnounceTop() const;

	UPROPERTY()
	TObjectPtr<UCatMovementComponent> Movement;

	UPROPERTY()
	TObjectPtr<UCatLeapComponent> Leap;

	UPROPERTY()
	TObjectPtr<UCatStaminaComponent> Stamina;

	TWeakObjectPtr<const AClimbArea> Area;
	FClimbHold Hold;
	float Lean = 0.f;
	float Bulge = 0.f;       // cm further out than usual, around a sill or a flower box
	float NotBefore = 0.f;   // seconds until it may catch hold again
	float SinceLook = 0.f;   // seconds since it looked over the edge
	float Started = 0.f;     // height at which it began
	float Lowering = -1.f;   // seconds since it began to go over an edge backwards, or less than 0
	FVector LoweredFrom = FVector::ZeroVector;
	FVector LoweredTo = FVector::ZeroVector;
};
