#include "Cat/CatMovementComponent.h"

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatEdgeComponent.h"
#include "Cat/CatLeapComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "GameFramework/Actor.h"

namespace LimanPlunge
{
	constexpr float PlungeHeight = 32.f; // cm: up and well away from the quay wall
	constexpr float PlungeSpeed = 210.f; // cm/s
}

UCatMovementComponent::UCatMovementComponent()
{
	// Snappy starts and stops. A cat has little weight to get going. Jumps take the time they take in life.
	GravityScale = 1.f;
	MaxAcceleration = 1500.f;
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
	Leap = GetOwner()->FindComponentByClass<UCatLeapComponent>();
	Edge = GetOwner()->FindComponentByClass<UCatEdgeComponent>();
}

void UCatMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	const bool bGathering = Leap && Leap->IsGathering();
	if (bGathering && !Leap->IsOnTheRun() && IsMovingOnGround())
	{
		Velocity = FMath::VInterpTo(Velocity, Leap->GetDrift(), DeltaTime, 14.f);
		return;
	}
	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
	if (Edge && !bGathering && IsMovingOnGround())
	{
		Edge->Hold(Velocity, Acceleration, DeltaTime);
	}
}

bool UCatMovementComponent::CanWalkOffLedges() const
{
	return Super::CanWalkOffLedges() && (!Edge || Edge->GetOut().IsZero() || (Leap && Leap->IsGathering()));
}

FVector UCatMovementComponent::GetLedgeMove(const FVector& OldLocation, const FVector& Delta, const FFindFloorResult& OldFloor) const
{
	return FVector::ZeroVector; // Unreal would slide the cat sideways along the edge. The cat stays where it is.
}

FRotator UCatMovementComponent::ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const
{
	if (Leap && (Leap->IsGathering() || (Leap->IsLeaping() && Leap->HasTarget())))
	{
		return Leap->GetDirection().Rotation();
	}
	return Edge && Edge->IsHesitating() ? (Leap && Leap->HasTarget() ? Leap->GetDirection() : Edge->GetOut()).Rotation() : Super::ComputeOrientToMovementRotation(CurrentRotation, DeltaTime, DeltaRotation);
}

void UCatMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (Leap)
	{
		Leap->Advance(DeltaTime);
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Edge && Leap)
	{
		if (!IsMovingOnGround() || Leap->IsGathering())
		{
			Edge->Leave();
		}
		else
		{
			// While it makes up its mind, it looks for a boat to land on. Several times a second is enough.
			SinceLook += DeltaTime;
			if (Edge->IsHesitating() && (!bLooked || SinceLook > 0.2f))
			{
				Leap->Consider(GetCurrentAcceleration());
				SinceLook = 0.f;
			}
			bLooked = Edge->IsHesitating();
			if (Edge->Advance(DeltaTime, GetCurrentAcceleration(), !Behavior || !Behavior->GetTarget(), bLooked && Leap->HasTarget()))
			{
				Leap->Spring(Edge->GetOut(), LimanPlunge::PlungeHeight, LimanPlunge::PlungeSpeed);
				Edge->Leave();
			}
		}
	}
	if (Stamina)
	{
		Stamina->Advance(DeltaTime, IsSprinting(), Behavior && Behavior->IsResting());
	}
}
