#include "Cat/CatMovementComponent.h"

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "GameFramework/Actor.h"

UCatMovementComponent::UCatMovementComponent()
{
	// Snappy starts, stops and landings. A cat has little weight to get going.
	GravityScale = 1.4f;
	MaxAcceleration = 1800.f;
	BrakingDecelerationWalking = 1600.f;
	GroundFriction = 6.f;
	AirControl = 0.35f;

	MaxStepHeight = 14.f;
	SetWalkableFloorAngle(50.f);

	bOrientRotationToMovement = true;
	RotationRate = FRotator(0.f, 600.f, 0.f);

	// Bumping into something should nudge it, not launch it.
	Mass = 5.f;
	InitialPushForceFactor = 50.f;
	PushForceFactor = 5000.f;
}

bool UCatMovementComponent::IsSprinting() const
{
	return bWantsToSprint && IsMovingOnGround() && !GetCurrentAcceleration().IsNearlyZero()
		&& (!Stamina || Stamina->CanSprint());
}

float UCatMovementComponent::GetMaxSpeed() const
{
	if (Behavior && Behavior->GetCurrentAction() == ECatAction::Purr)
	{
		return Behavior->bAtTarget ? RubSpeed : WalkSpeed + LegSpeed;
	}
	return IsSprinting() ? SprintSpeed : bWantsToSprint ? TrotSpeed : bWantsToStalk ? StalkSpeed : WalkSpeed;
}

void UCatMovementComponent::BeginPlay()
{
	Super::BeginPlay();
	Stamina = GetOwner()->FindComponentByClass<UCatStaminaComponent>();
	Behavior = GetOwner()->FindComponentByClass<UCatBehaviorComponent>();
	JumpZVelocity = FMath::Sqrt(2.f * FMath::Abs(GetGravityZ()) * JumpHeight);
}

void UCatMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Stamina)
	{
		Stamina->Advance(DeltaTime, IsSprinting(), Behavior && Behavior->IsResting());
	}
}
