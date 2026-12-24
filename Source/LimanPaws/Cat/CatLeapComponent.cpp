#include "Cat/CatLeapComponent.h"

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

namespace LimanLeap
{
	constexpr float LowestRise = 15.f;  // cm: anything lower the cat simply walks up
	constexpr float Runs = 200.f;       // cm/s: faster than this it jumps out of its stride
	constexpr float Inset = 20.f;       // cm from the edge to where the middle of the cat lands, so that its hind paws have ground too
	constexpr float Shallowest = 6.f;   // cm that something must be deep to stand on
	constexpr float Room = 27.f;        // cm between the cat and the edge when it takes off
	constexpr float Paw = 4.f;          // cm: how wide the feeler is that looks for things to jump onto
	constexpr float StandingHop = 75.f; // cm/s: a hop from standing still moves the cat a little
	constexpr float WalkingHop = 170.f; // cm/s

	const FCollisionObjectQueryParams Solid(ECC_WorldStatic); // Glasses and people move out of the way; tables do not.
}

void UCatLeapComponent::BeginPlay()
{
	Super::BeginPlay();
	Movement = GetOwner()->FindComponentByClass<UCatMovementComponent>();
	Behavior = GetOwner()->FindComponentByClass<UCatBehaviorComponent>();
}

FVector UCatLeapComponent::GetFeet() const
{
	return GetOwner()->GetActorLocation() - FVector(0.f, 0.f, GetOwner()->GetSimpleCollisionHalfHeight());
}

bool UCatLeapComponent::Request()
{
	if (!Movement || Phase != EPhase::None || !Movement->IsMovingOnGround())
	{
		return false;
	}
	if (Behavior)
	{
		Behavior->StopAction();
	}
	const FVector Push = Movement->GetCurrentAcceleration().GetSafeNormal2D();
	Direction = Push.IsZero() ? GetOwner()->GetActorForwardVector().GetSafeNormal2D() : Push;
	bOnTheRun = Movement->Velocity.Size2D() > LimanLeap::Runs;
	bTarget = FindLanding(Direction, bOnTheRun ? RunningReach : Reach);
	Effort = bTarget ? FMath::Clamp((Landing.Z - GetFeet().Z) / HighestRise, 0.f, 1.f) : 0.f;
	GatherSeconds = bOnTheRun ? GatherOnTheRun : FMath::Lerp(GatherForHop, GatherForHighest, Effort);
	Phase = EPhase::Gathering;
	Time = 0.f;
	return true;
}

void UCatLeapComponent::Spring(const FVector& Way, float Height, float Speed)
{
	Direction = Way.GetSafeNormal2D();
	bTarget = false;
	Launch(FCatLeap::Free(GetFeet(), Direction, Height, Speed, FMath::Abs(Movement->GetGravityZ())));
}

void UCatLeapComponent::Launch(const FCatLeap& Leap)
{
	Plan = Leap;
	Phase = EPhase::Leaping;
	Time = 0.f;
	Movement->Velocity = Leap.Direction * (Leap.Along(0.05f) / 0.05f) + FVector(0.f, 0.f, Leap.RiseSpeed);
	Movement->SetMovementMode(MOVE_Falling);
}

FVector UCatLeapComponent::GetDrift() const
{
	const float Gap = FVector::DotProduct(Edge - GetFeet(), Direction);
	return bTarget && Gap < LimanLeap::Room ? Direction * -FMath::Min((LimanLeap::Room - Gap) * 6.f, 55.f) : FVector::ZeroVector;
}

void UCatLeapComponent::Advance(float Seconds)
{
	if (Phase == EPhase::None || Seconds <= 0.f)
	{
		return;
	}
	Time += Seconds;
	if (Phase == EPhase::Gathering)
	{
		const bool bSlippedOff = Movement->IsFalling(); // It ran over an edge in its last stride.
		if (!bSlippedOff && !Movement->IsMovingOnGround())
		{
			Phase = EPhase::None; // In the water, or put somewhere else.
		}
		else if (Time >= GatherSeconds || bSlippedOff)
		{
			const FVector Feet = GetFeet();
			const float Gravity = FMath::Abs(Movement->GetGravityZ()), Pace = Movement->Velocity.Size2D();
			if (bTarget)
			{
				const float Radius = GetOwner()->GetSimpleCollisionRadius();
				Launch(FCatLeap::Onto(Feet, Landing, FVector::DotProduct(Edge - Feet, Direction) - Radius - 1.f, Clearance, Gravity));
			}
			else
			{
				const bool bGoing = !Movement->GetCurrentAcceleration().IsNearlyZero();
				Launch(FCatLeap::Free(Feet, Direction, HopHeight, FMath::Max(Pace, bGoing ? LimanLeap::WalkingHop : LimanLeap::StandingHop), Gravity));
			}
		}
		return;
	}
	if (!Movement->IsFalling() || Time > Plan.Seconds * 2.f + 1.f)
	{
		Phase = EPhase::None;
		if (bTarget && Movement->IsMovingOnGround())
		{
			Movement->Velocity *= 0.4f; // It lands where it meant to, and does not slide on.
		}
		return;
	}
	if (bTarget && Time <= Plan.Seconds * 1.2f)
	{
		// Steered all the way, so it lands on the spot it looked at, also on a slow PC.
		const float Now = FVector::DotProduct(GetFeet() - Plan.Start, Plan.Direction);
		const float Pace = FMath::Clamp((Plan.Along(Time) - Now) / Seconds, 0.f, 700.f);
		Movement->Velocity = FVector(Plan.Direction.X * Pace, Plan.Direction.Y * Pace, Movement->Velocity.Z);
	}
}

bool UCatLeapComponent::FindTop(const FVector& Place, float From, float To, float& OutHeight) const
{
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatLeap), false, GetOwner());
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, FVector(Place.X, Place.Y, From + LimanLeap::Paw), FVector(Place.X, Place.Y, To + LimanLeap::Paw), FQuat::Identity, LimanLeap::Solid, FCollisionShape::MakeSphere(LimanLeap::Paw), Query);
	// The lowest one, if there are several: the table rather than the awning above it.
	bool bFound = false;
	for (const FHitResult& Hit : Hits)
	{
		if (!Hit.bStartPenetrating && Hit.ImpactNormal.Z >= Movement->GetWalkableFloorZ() && (!bFound || Hit.ImpactPoint.Z < OutHeight))
		{
			OutHeight = Hit.ImpactPoint.Z;
			bFound = true;
		}
	}
	return bFound;
}

bool UCatLeapComponent::FindLanding(const FVector& Along, float Furthest)
{
	const FVector Feet = GetFeet();
	const float From = Feet.Z + HighestRise, To = Feet.Z + LimanLeap::LowestRise;
	constexpr float Step = 3.f;
	for (float Ahead = Step; Ahead <= Furthest; Ahead += Step)
	{
		float Height;
		if (!FindTop(Feet + Along * Ahead, From, To, Height))
		{
			continue;
		}
		// The feeler notices an edge a little before it is there. Then see how deep the thing is.
		const float Near = Ahead + LimanLeap::Paw * 0.5f;
		float Deep = 0.f, There;
		while (Deep < 2.f * LimanLeap::Inset && FindTop(Feet + Along * (Near + Deep + Step), From, To, There) && FMath::Abs(There - Height) < 6.f)
		{
			Deep += Step;
		}
		const float In = FMath::Min(LimanLeap::Inset, Deep / 2.f);
		FVector Place = Feet + Along * (Near + In);
		Place.Z = Height;
		if (Deep >= LimanLeap::Shallowest && CanReach(Place))
		{
			Landing = Place;
			Edge = Feet + Along * Near;
			return true;
		}
	}
	return false;
}

bool UCatLeapComponent::CanReach(const FVector& Place) const
{
	const UWorld& World = *GetWorld();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatLeap), false, GetOwner());
	const float Radius = GetOwner()->GetSimpleCollisionRadius() * 0.8f, Half = GetOwner()->GetSimpleCollisionHalfHeight();
	const FCollisionShape Cat = FCollisionShape::MakeCapsule(Radius, Half);
	const FVector Middle(0.f, 0.f, Half + 2.f), Over(0.f, 0.f, Clearance + 1.f);
	const FVector Here = GetFeet() + Middle, There = Place + Middle;
	const FVector Top(Here.X, Here.Y, There.Z + Over.Z);
	return !World.OverlapAnyTestByObjectType(There, FQuat::Identity, LimanLeap::Solid, Cat, Query)
		&& !World.SweepTestByObjectType(Here, Top, FQuat::Identity, LimanLeap::Solid, Cat, Query)
		&& !World.SweepTestByObjectType(Top, There + Over, FQuat::Identity, LimanLeap::Solid, Cat, Query);
}
