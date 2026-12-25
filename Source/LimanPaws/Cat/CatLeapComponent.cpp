#include "Cat/CatLeapComponent.h"

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatFooting.h"
#include "Cat/CatMovementComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "World/WaterReturnVolume.h"

namespace LimanLeap
{
	constexpr float LowestRise = 15.f;  // cm: anything lower the cat simply walks up
	constexpr float Runs = 200.f;       // cm/s: faster than this it jumps out of its stride
	constexpr float Inset = 20.f;       // cm from the edge to where the middle of the cat lands, so that its hind paws have ground too
	constexpr float Thinnest = 2.5f;    // cm: something thinner is not to be stood on
	constexpr float DeepestDown = 1000.f; // cm below its feet that it looks for a way down
	constexpr float FurthestDown = 170.f; // cm ahead
	constexpr float RoomDown = 1.25f;     // times its own width that it wants where it comes down
	constexpr float Stance = 14.f;        // cm from the middle of the cat to its paws
	constexpr float Narrow = 16.f;      // cm: less than this is a rail or a rim, and the cat looks for something better behind it
	constexpr float Deepest = 130.f;    // cm below its feet that the cat looks for something to land on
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

FVector UCatLeapComponent::GetWay() const
{
	const FVector Push = Movement ? Movement->GetCurrentAcceleration().GetSafeNormal2D() : FVector::ZeroVector;
	return Push.IsZero() ? GetOwner()->GetActorForwardVector().GetSafeNormal2D() : Push;
}

bool UCatLeapComponent::Request(bool bPlain)
{
	if (!Movement || Phase != EPhase::None || !Movement->IsMovingOnGround())
	{
		return false;
	}
	if (Behavior)
	{
		Behavior->StopAction();
	}
	Direction = GetWay();
	bOnTheRun = Movement->Velocity.Size2D() > LimanLeap::Runs;
	bDown = false;
	bTarget = !bPlain && Look(Direction);
	const FVector Way = Landing - GetFeet();
	Effort = bTarget ? FMath::Clamp(FMath::Max(float(Way.Z) / HighestRise, 0.8f * (float(Way.Size2D()) - 60.f) / (ReachAcrossWater - 60.f)), 0.f, 1.f) : 0.f;
	GatherSeconds = bOnTheRun ? GatherOnTheRun : FMath::Lerp(GatherForHop, GatherForHardest, Effort);
	Phase = EPhase::Gathering;
	Time = 0.f;
	return true;
}

void UCatLeapComponent::Consider(const FVector& Way)
{
	if (Phase == EPhase::None)
	{
		bOnTheRun = bDown = false;
		bTarget = Look(Way.GetSafeNormal2D());
	}
}

void UCatLeapComponent::ConsiderDown(const FVector& Way, const FVector& Out)
{
	if (Phase == EPhase::None)
	{
		bOnTheRun = false;
		bDown = true;
		bTarget = FindWayDown(Way.GetSafeNormal2D()) || FindWayDown(Out);
		for (const float Aside : { 30.f, -30.f, 60.f, -60.f })
		{
			bTarget = bTarget || FindWayDown(Out.RotateAngleAxis(Aside, FVector::UpVector));
		}
	}
}

void UCatLeapComponent::Spring(const FVector& Open, float Height, float Speed)
{
	if (bTarget)
	{
		LaunchOnto();
		return;
	}
	Direction = Open.GetSafeNormal2D();
	Launch(FCatLeap::Free(GetFeet(), Direction, Height, Speed, FMath::Abs(Movement->GetGravityZ())));
}

FCatLeap UCatLeapComponent::PlanOnto(const FVector& Place, float EdgeAhead) const
{
	return FCatLeap::Onto(GetFeet(), Place, EdgeAhead - GetOwner()->GetSimpleCollisionRadius() - 1.f, bDown ? ClearanceDown : Clearance, FMath::Abs(Movement->GetGravityZ()));
}

void UCatLeapComponent::LaunchOnto()
{
	Launch(PlanOnto(Landing, FVector::DotProduct(Edge - GetFeet(), Direction)));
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
				LaunchOnto();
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

UCatLeapComponent::ETop UCatLeapComponent::FindTop(const FVector& Place, float& OutHeight) const
{
	const float Feet = GetFeet().Z;
	const FVector From(Place.X, Place.Y, Feet + HighestRise + LimanLeap::Paw), To(Place.X, Place.Y, Feet - LimanLeap::Deepest + LimanLeap::Paw);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatLeap), false, GetOwner());
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, From, To, FQuat::Identity, LimanLeap::Solid, FCollisionShape::MakeSphere(LimanLeap::Paw), Query);
	// Of what is higher than the cat the lowest: the table rather than the awning above it. Otherwise the highest: the deck rather than the keel.
	const float Up = Feet + LimanLeap::LowestRise;
	bool bFound = false, bInside = false;
	for (const FHitResult& Hit : Hits)
	{
		bInside |= Hit.bStartPenetrating;
		if (Hit.bStartPenetrating || Hit.ImpactNormal.Z < Movement->GetWalkableFloorZ())
		{
			continue;
		}
		const float Height = Hit.ImpactPoint.Z;
		if (Height >= Up && Hits.Num() > 1 && GetWorld()->OverlapAnyTestByObjectType(Hit.Location + FVector(0.f, 0.f, 1.f), FQuat::Identity, LimanLeap::Solid, FCollisionShape::MakeSphere(LimanLeap::Paw * 0.8f), Query))
		{
			continue; // Covered by what lies on it.
		}
		if (!bFound || (Height >= Up ? OutHeight < Up || Height < OutHeight : OutHeight < Up && Height > OutHeight))
		{
			OutHeight = Height;
			bFound = true;
		}
	}
	if (bFound && !AWaterReturnVolume::Covers(*GetWorld(), FVector(Place.X, Place.Y, OutHeight)))
	{
		return ETop::Ground;
	}
	return bInside ? ETop::Inside : ETop::Nothing;
}

bool UCatLeapComponent::Look(const FVector& Way)
{
	bool bWater = false;
	Direction = Way;
	if (FindLanding(Way, bWater))
	{
		return true;
	}
	if (bWater)
	{
		for (const float Aside : { 10.f, -10.f, 20.f, -20.f, 30.f, -30.f })
		{
			bool bAlso;
			const FVector Other = Way.RotateAngleAxis(Aside, FVector::UpVector);
			if (FindLanding(Other, bAlso))
			{
				Direction = Other;
				return true;
			}
		}
	}
	return false;
}

bool UCatLeapComponent::FindLanding(const FVector& Along, bool& bOutWater)
{
	const FVector Feet = GetFeet();
	const float Dry = bOnTheRun ? RunningReach : Reach;
	constexpr float Step = 4.f;
	float Lowest = Feet.Z; // of what is on the way
	bool bAcross = false;  // there is water on the way
	float Perch = -1.f;    // how far away something narrow is, which will do if there is nothing better right behind it
	bOutWater = false;
	for (float Ahead = Step; Ahead <= (bAcross ? ReachAcrossWater : Dry) && (Perch < 0.f || Ahead < Perch + 70.f); Ahead += Step)
	{
		float Height;
		const FVector Below = Feet + Along * Ahead;
		const ETop Top = FindTop(Below, Height);
		if (Top != ETop::Ground)
		{
			if (Top == ETop::Nothing)
			{
				Lowest = Feet.Z - LimanLeap::Deepest;
				if (!bAcross && AWaterReturnVolume::IsBelow(*GetWorld(), Below + FVector(0.f, 0.f, 5.f), GetOwner()))
				{
					bAcross = true;
					bOutWater = Ahead < 80.f;
				}
			}
			continue;
		}
		if (Height < Lowest + LimanLeap::LowestRise)
		{
			Lowest = FMath::Min(Lowest, Height); // Only something that stands up from what is before it is worth a jump.
			continue;
		}
		// The feeler notices an edge a little before it is there. Then see how deep the thing is.
		const float Near = Ahead + LimanLeap::Paw * 0.5f;
		float Deep = 0.f, There;
		while (Deep < 2.f * LimanLeap::Inset && FindTop(Feet + Along * (Near + Deep + Step), There) == ETop::Ground && FMath::Abs(There - Height) < 6.f)
		{
			Deep += Step;
		}
		const bool bNarrow = Deep < LimanLeap::Narrow;
		FVector Place = Feet + Along * (Near + FMath::Min(LimanLeap::Inset, Deep / 2.f));
		Place.Z = Height;
		if (bNarrow)
		{
			// Right onto the middle of it, or it would stand on air.
			const FCatFooting Footing = FCatFooting::Feel(Place, [this](const FVector& At, float& OutHeight) { return FCatFooting::Look(*GetOwner(), At, OutHeight); });
			if (Footing.Kind == FCatFooting::EKind::None || Footing.Width < LimanLeap::Thinnest)
			{
				continue;
			}
			if (Footing.IsNarrow())
			{
				Place = Footing.Middle;
			}
		}
		if ((Perch >= 0.f && (bNarrow || Height > Landing.Z)) || !CanReach(Place, Perch >= 0.f ? Perch : Near))
		{
			continue;
		}
		Landing = Place;
		if (Perch < 0.f)
		{
			Edge = Feet + Along * Near;
		}
		if (!bNarrow)
		{
			return true;
		}
		Perch = Near;
	}
	return Perch >= 0.f;
}

bool UCatLeapComponent::FindWayDown(const FVector& Along)
{
	struct FPlace { FVector Feet; float Ahead, Cost; };
	TArray<FPlace, TInlineAllocator<32>> Places;
	int32 Steps = 0;    // so many of them are on something it can step down on, with a further drop behind it
	bool bPast = false; // the end of what it stands on
	const FVector Feet = GetFeet();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatWayDown), false, GetOwner());
	constexpr float Step = 6.f;
	float Last = Feet.Z;
	for (float Ahead = Step; Ahead <= LimanLeap::FurthestDown; Ahead += Step)
	{
		FVector Place = Feet + Along * Ahead;
		FHitResult Hit;
		const bool bGround = GetWorld()->SweepSingleByObjectType(Hit, Place + FVector(0.f, 0.f, LimanLeap::LowestRise + LimanLeap::Paw), Place - FVector(0.f, 0.f, LimanLeap::DeepestDown), FQuat::Identity,
			LimanLeap::Solid, FCollisionShape::MakeSphere(LimanLeap::Paw), Query);
		if (bGround && Hit.bStartPenetrating)
		{
			break; // A wall, or something else to jump up onto.
		}
		const bool bDry = bGround && !AWaterReturnVolume::Covers(*GetWorld(), Hit.ImpactPoint);
		const float Height = bDry ? float(Hit.ImpactPoint.Z) : -UE_BIG_NUMBER;
		bPast |= Height < Feet.Z - LimanLeap::LowestRise;
		if (Height < Last - LimanLeap::LowestRise)
		{
			Steps = Places.Num();
		}
		Last = Height;
		if (!bPast || !bDry || Hit.ImpactNormal.Z < Movement->GetWalkableFloorZ())
		{
			continue;
		}
		Place.Z = Height;
		float Cost = 0.f;
		const FCatFooting Footing = FCatFooting::Feel(Place, [this](const FVector& At, float& OutHeight) { return FCatFooting::Look(*GetOwner(), At, OutHeight); });
		if (Footing.Kind == FCatFooting::EKind::None)
		{
			continue;
		}
		if (Footing.IsNarrow())
		{
			Place = Footing.Middle;
			Cost += 60.f; // Only when there is nothing better.
		}
		for (const float Paws : { -LimanLeap::Stance, LimanLeap::Stance })
		{
			float Under;
			if (FCatFooting::Look(*GetOwner(), Place + Along * Paws, Under) != ECatGround::Ground || FMath::Abs(Under - Place.Z) > 6.f)
			{
				Cost += 30.f; // Its front or hind paws would hang over an edge.
			}
		}
		Places.Add({ Place, Ahead, Cost });
	}
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		// It pushes off about as hard from everything, so it gets further the longer it falls. A step it takes with a small hop.
		FPlace& Place = Places[Index];
		const float Drop = FMath::Max(float(Feet.Z - Place.Feet.Z), 0.f);
		const float Falling = FMath::Sqrt(2.f * Drop / FMath::Abs(Movement->GetGravityZ()));
		const float Ideal = Index < Steps ? FMath::Min(36.f + 0.25f * Drop, 110.f) : FMath::Min(40.f + PushDown * Falling, FurthestPushDown);
		Place.Cost += FMath::Abs(Place.Ahead - Ideal) + 0.15f * Drop;
	}
	Places.Sort([](const FPlace& A, const FPlace& B) { return A.Cost < B.Cost; });
	for (const FPlace& Place : Places)
	{
		if (CanReach(Place.Feet, Place.Ahead))
		{
			Landing = Edge = Place.Feet;
			Direction = (Place.Feet - Feet).GetSafeNormal2D();
			return true;
		}
	}
	return false;
}

bool UCatLeapComponent::CanReach(const FVector& Place, float EdgeAhead) const
{
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatLeap), false, GetOwner());
	const float Half = GetOwner()->GetSimpleCollisionHalfHeight();
	const FCollisionShape Cat = FCollisionShape::MakeCapsule(GetOwner()->GetSimpleCollisionRadius() * 0.8f, Half);
	const FVector Middle(0.f, 0.f, Half + 2.f);
	if (GetWorld()->OverlapAnyTestByObjectType(Place + Middle, FQuat::Identity, LimanLeap::Solid, Cat, Query))
	{
		return false;
	}
	// Down between two things it only goes where it has room to spare. It has to get out of there again.
	const FCollisionShape Roomy = FCollisionShape::MakeCapsule(FMath::Min(GetOwner()->GetSimpleCollisionRadius() * LimanLeap::RoomDown, Half), Half);
	if (bDown && GetWorld()->OverlapAnyTestByObjectType(Place + Middle + FVector(0.f, 0.f, 4.f), FQuat::Identity, LimanLeap::Solid, Roomy, Query))
	{
		return false;
	}
	// The way it is going to fly, piece by piece.
	const FCatLeap Leap = PlanOnto(Place, EdgeAhead);
	const float Gravity = FMath::Abs(Movement->GetGravityZ());
	FVector From = Leap.Start + Middle;
	for (float Now = 0.f; Now < Leap.Seconds - 0.001f;)
	{
		const float Next = FMath::Min(Now + 0.05f, Leap.Seconds);
		Now = Now < Leap.EdgeClear - 0.001f ? FMath::Min(Next, Leap.EdgeClear) : Next;
		const FVector To = Leap.Start + Middle + Leap.Direction * Leap.Along(Now) + FVector(0.f, 0.f, Leap.RiseSpeed * Now - Gravity * Now * Now / 2.f);
		if (GetWorld()->SweepTestByObjectType(From, To, FQuat::Identity, LimanLeap::Solid, Cat, Query))
		{
			return false;
		}
		From = To;
	}
	return true;
}
