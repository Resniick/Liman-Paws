#include "Cat/CatMovementComponent.h"

#include "Cat/CatBalanceComponent.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatEdgeComponent.h"
#include "Cat/CatLeapComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "Cat/CatSwimComponent.h"
#include "GameFramework/Actor.h"

namespace LimanPlunge
{
	constexpr float PlungeHeight = 32.f; // cm: up and well away from the quay wall
	constexpr float PlungeSpeed = 210.f; // cm/s
	constexpr float HopHeight = 8.f;     // cm: down to where it cannot see a place to land on
	constexpr float HopSpeed = 110.f;    // cm/s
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
	// Something has to be under the middle of the cat, give or take 3 cm. Otherwise it would stand on air beside a rail.
	PerchRadiusThreshold = 9.f;
	PerchAdditionalHeight = 6.f;

	bOrientRotationToMovement = true;
	RotationRate = FRotator(0.f, 600.f, 0.f);

	// Bumping into something should nudge it, not launch it.
	Mass = 5.f;
	InitialPushForceFactor = 50.f;
	PushForceFactor = 5000.f;
}

bool UCatMovementComponent::IsSprinting() const
{
	return bWantsToSprint && IsMovingOnGround() && !(Balance && Balance->IsBalancing()) && !GetCurrentAcceleration().IsNearlyZero()
		&& (!Stamina || Stamina->CanSprint());
}

float UCatMovementComponent::GetMaxSpeed() const
{
	if (Swim && Swim->IsSwimming())
	{
		return Swim->GetMaxSpeed();
	}
	if (Behavior && Behavior->GetCurrentAction() == ECatAction::Purr)
	{
		return Behavior->bAtTarget ? RubSpeed : WalkSpeed + LegSpeed;
	}
	const float Speed = IsSprinting() ? SprintSpeed : bWantsToSprint ? TrotSpeed : bWantsToStalk ? StalkSpeed : bWantsToHurry ? BriskSpeed : WalkSpeed;
	return Balance && Balance->IsBalancing() ? FMath::Min(Speed, bWantsToSprint || bWantsToHurry ? Balance->HurriedPace : Balance->Pace) : Speed;
}

float UCatMovementComponent::GetMaxAcceleration() const
{
	constexpr float InWater = 620.f; // cm/s2: it gathers way slowly, and turns in curves
	return Swim && Swim->IsSwimming() ? InWater : Super::GetMaxAcceleration();
}

void UCatMovementComponent::BeginPlay()
{
	Super::BeginPlay();
	Stamina = GetOwner()->FindComponentByClass<UCatStaminaComponent>();
	Behavior = GetOwner()->FindComponentByClass<UCatBehaviorComponent>();
	Leap = GetOwner()->FindComponentByClass<UCatLeapComponent>();
	Edge = GetOwner()->FindComponentByClass<UCatEdgeComponent>();
	Balance = GetOwner()->FindComponentByClass<UCatBalanceComponent>();
	Climb = GetOwner()->FindComponentByClass<UCatClimbComponent>();
	Swim = GetOwner()->FindComponentByClass<UCatSwimComponent>();
}

void UCatMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	const bool bGathering = Leap && Leap->IsGathering();
	if (bGathering && !Leap->IsOnTheRun() && IsMovingOnGround())
	{
		Velocity = FMath::VInterpTo(Velocity, Balance && Balance->IsBalancing() ? FVector::ZeroVector : Leap->GetDrift(), DeltaTime, 14.f);
		return;
	}
	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
	if (bGathering || !IsMovingOnGround())
	{
		return;
	}
	if (Balance)
	{
		if (Behavior && Behavior->GetTarget())
		{
			Balance->Leave(); // Busy with someone's legs.
		}
		else
		{
			Balance->Lead(Velocity, Acceleration, GetMaxSpeed() * ComputeAnalogInputModifier(), DeltaTime);
		}
	}
	if (Edge)
	{
		if (Balance && (Balance->IsUnderWay() || (Balance->IsBalancing() && Acceleration.IsNearlyZero())))
		{
			Edge->Leave(); // A drop on both sides, but not ahead. Or it only finds its balance.
		}
		else
		{
			Edge->Hold(Velocity, Balance ? Balance->Turn(Acceleration) : Acceleration, DeltaTime);
		}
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
	if (Climb && Climb->IsClimbing())
	{
		return (-Climb->GetHold().Normal).Rotation();
	}
	const bool bHesitating = Edge && Edge->IsHesitating();
	if (Balance && Balance->IsBalancing() && !bHesitating)
	{
		return Balance->Face(CurrentRotation, Acceleration, DeltaTime);
	}
	return bHesitating ? (Leap && Leap->HasTarget() ? Leap->GetDirection() : Edge->GetOut()).Rotation() : Super::ComputeOrientToMovementRotation(CurrentRotation, DeltaTime, DeltaRotation);
}

void UCatMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (Climb && DeltaTime >= MIN_TICK_TIME)
	{
		Climb->Move(DeltaTime);
	}
}

void UCatMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (Leap)
	{
		Leap->Advance(DeltaTime);
	}
	if (Climb)
	{
		Climb->Advance(DeltaTime);
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Balance && !IsMovingOnGround())
	{
		Balance->Leave();
	}
	if (Edge && Leap)
	{
		if (!IsMovingOnGround() || Leap->IsGathering())
		{
			Edge->Leave();
		}
		else
		{
			// While it makes up its mind, it looks for a place to land on: a boat, or the ground. Several times a second is enough.
			SinceLook += DeltaTime;
			if (Edge->IsHesitating() && (!bLooked || SinceLook > 0.2f))
			{
				if (Edge->IsAboveWater())
				{
					Leap->Consider(GetCurrentAcceleration());
				}
				else
				{
					Leap->ConsiderDown(GetCurrentAcceleration(), Edge->GetOut());
				}
				SinceLook = 0.f;
			}
			bLooked = Edge->IsHesitating();
			// On its own way to someone's legs it jumps down from things, but never into water.
			if (Edge->Advance(DeltaTime, GetCurrentAcceleration(), !Edge->IsAboveWater() || !Behavior || !Behavior->GetTarget(), bLooked && Leap->HasTarget()))
			{
				const bool bPlunge = Edge->IsAboveWater();
				if (!Climb || !Climb->ClimbDown(Edge->GetOut()))
				{
					Leap->Spring(Edge->GetOut(), bPlunge ? LimanPlunge::PlungeHeight : LimanPlunge::HopHeight, bPlunge ? LimanPlunge::PlungeSpeed : LimanPlunge::HopSpeed);
				}
				Edge->Leave();
			}
		}
	}
	if (Stamina && !(Climb && Climb->IsClimbing()))
	{
		Stamina->Advance(DeltaTime, IsSprinting(), Behavior && Behavior->IsResting());
	}
}
