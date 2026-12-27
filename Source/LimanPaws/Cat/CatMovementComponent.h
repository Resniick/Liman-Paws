#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CatMovementComponent.generated.h"

class UCatBalanceComponent;
class UCatBehaviorComponent;
class UCatClimbComponent;
class UCatEdgeComponent;
class UCatLeapComponent;
class UCatStaminaComponent;
class UCatSwimComponent;

/** How a cat walks, runs and jumps. While it climbs, UCatClimbComponent moves it. */
UCLASS()
class LIMANPAWS_API UCatMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UCatMovementComponent();

	/** Speeds in cm/s. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	float StalkSpeed = 60.f;

	UPROPERTY(EditAnywhere, Category = "Cat")
	float WalkSpeed = 100.f;

	/** A cat with somewhere to go. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	float BriskSpeed = 165.f;

	/** As fast as a tired cat goes while the sprint button is held. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	float TrotSpeed = 240.f;

	/** Four times a walk. A cat can go faster, but not among tables and people. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	float SprintSpeed = 420.f;

	/** While circling a person's legs. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	float RubSpeed = 40.f;

	/** Set from the controls. */
	bool bWantsToSprint = false;
	bool bWantsToStalk = false;
	bool bWantsToHurry = false; // a brisk walk instead of a stroll

	/** How fast the person walks whose legs the cat wants to rub against, in cm/s. */
	float LegSpeed = 0.f;

	/** Sprinting right now, not just holding the button. */
	bool IsSprinting() const;
	bool IsStalking() const { return bWantsToStalk && !IsSprinting(); }

	virtual float GetMaxSpeed() const override;
	virtual float GetMaxAcceleration() const override;
	virtual void BeginPlay() override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual bool CanWalkOffLedges() const override;
	virtual FVector GetLedgeMove(const FVector& OldLocation, const FVector& Delta, const FFindFloorResult& OldFloor) const override;
	virtual FRotator ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const override;
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY()
	TObjectPtr<UCatStaminaComponent> Stamina;

	UPROPERTY()
	TObjectPtr<UCatBehaviorComponent> Behavior;

	UPROPERTY()
	TObjectPtr<UCatLeapComponent> Leap;

	UPROPERTY()
	TObjectPtr<UCatEdgeComponent> Edge;

	UPROPERTY()
	TObjectPtr<UCatBalanceComponent> Balance;

	UPROPERTY()
	TObjectPtr<UCatClimbComponent> Climb;

	UPROPERTY()
	TObjectPtr<UCatSwimComponent> Swim;

	float SinceLook = 0.f; // seconds since the cat at the edge looked for something to land on
	bool bLooked = false;
};
