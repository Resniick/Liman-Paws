#include "Cat/CatEdgeComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/MovementComponent.h"
#include "World/WaterReturnVolume.h"

namespace LimanEdge
{
	constexpr float Feeler = 5.f;    // cm: gaps narrower than twice this are not an edge
	constexpr float StepDown = 22.f; // cm the ground may drop and still be ground
	constexpr float Beyond = 12.f;   // cm past the edge where there has to be water
	constexpr float Aside = 20.f;    // degrees between two looks, to see which way the edge runs
	constexpr float AtEdge = 3.f;    // cm
	constexpr float Outward = 0.42f; // cosine: a push within 65 degrees of straight out means out there
	constexpr float StillOutward = 0.36f; // and within 69 once the cat stands there, so that it does not waver
}

bool UCatEdgeComponent::HasGround(const FVector& Place) const
{
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatEdge), false, GetOwner());
	return GetWorld()->SweepSingleByObjectType(Hit, Place + FVector(0.f, 0.f, 16.f + LimanEdge::Feeler), Place + FVector(0.f, 0.f, LimanEdge::Feeler - LimanEdge::StepDown), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(LimanEdge::Feeler), Query);
}

float UCatEdgeComponent::FindEnd(const FVector& Along, float Furthest) const
{
	const FVector Feet = GetOwner()->GetActorLocation() - FVector(0.f, 0.f, GetOwner()->GetSimpleCollisionHalfHeight());
	constexpr float Step = 6.f;
	for (float Ahead = Step; Ahead < Furthest + Step; Ahead += Step)
	{
		if (HasGround(Feet + Along * Ahead))
		{
			continue;
		}
		const FVector Over = Feet + Along * (Ahead + LimanEdge::Beyond);
		if (!AWaterReturnVolume::IsBelow(*GetWorld(), Over, GetOwner()) && !FallsIntoWater(Over, Along))
		{
			return -1.f; // A step, a boat, or a drop onto dry land.
		}
		float On = Ahead - Step, Off = Ahead;
		for (int32 Try = 0; Try < 4; ++Try)
		{
			const float Half = (On + Off) / 2.f;
			(HasGround(Feet + Along * Half) ? On : Off) = Half;
		}
		return On;
	}
	return -1.f;
}

bool UCatEdgeComponent::FallsIntoWater(const FVector& From, const FVector& Along) const
{
	const UMovementComponent* Movement = GetOwner()->FindComponentByClass<UMovementComponent>();
	const float Gravity = Movement ? Movement->GetGravityZ() : GetWorld()->GetGravityZ();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatFall), false, GetOwner());
	constexpr float Step = 0.06f; // seconds
	FVector At = From + FVector(0.f, 0.f, LimanEdge::Feeler + 1.f);
	const FVector Start = At;
	for (float Time = Step; Time < 1.f; Time += Step)
	{
		const FVector Next = Start + Along * Rush * Time + FVector(0.f, 0.f, Gravity * Time * Time / 2.f);
		FHitResult Hit;
		if (GetWorld()->SweepSingleByObjectType(Hit, At, Next, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(LimanEdge::Feeler), Query))
		{
			return false; // It lands on something.
		}
		if (AWaterReturnVolume::Covers(*GetWorld(), Next))
		{
			return true;
		}
		At = Next;
	}
	return false;
}

bool UCatEdgeComponent::IsOutward(const FVector& Push) const
{
	return !Out.IsZero() && FVector::DotProduct(Push.GetSafeNormal2D(), Out) > (bHesitating ? LimanEdge::StillOutward : LimanEdge::Outward);
}

void UCatEdgeComponent::Hold(FVector& Velocity, const FVector& Push, float Seconds)
{
	const FVector Before = Out;
	Out = FVector::ZeroVector;
	FVector Along = (Push.IsNearlyZero() ? Velocity : Push).GetSafeNormal2D();
	const float Speed = Velocity.Size2D();
	Rush = Before.IsZero() ? Speed : FMath::Max(Rush, Speed);
	if (Along.IsZero())
	{
		return;
	}
	const float Closest = StandBack + LimanEdge::Feeler + 8.f;
	const float Furthest = Closest + Speed * Speed / (2.f * Brake) + Speed * Seconds;
	float Ahead = FindEnd(Along, Furthest);
	if (Ahead < 0.f && !Before.IsZero())
	{
		Along = Before; // Walking along an edge, it keeps an eye on it.
		Ahead = FindEnd(Along, Closest);
	}
	if (Ahead < 0.f)
	{
		return;
	}
	// Two more looks, a little to either side, show which way the edge runs. The ball always drops off equally far past
	// the edge, so its middle follows a line beside it.
	Out = Along;
	const FVector Sides[2] = { Along.RotateAngleAxis(-LimanEdge::Aside, FVector::UpVector), Along.RotateAngleAxis(LimanEdge::Aside, FVector::UpVector) };
	const float Far[2] = { FindEnd(Sides[0], Furthest * 1.6f), FindEnd(Sides[1], Furthest * 1.6f) };
	const int32 Seen = Far[0] >= 0.f ? 0 : 1;
	if (Far[Seen] >= 0.f)
	{
		const FVector Run = Far[0] >= 0.f && Far[1] >= 0.f ? Sides[1] * Far[1] - Sides[0] * Far[0] : Sides[Seen] * Far[Seen] - Along * Ahead;
		const FVector Across = FVector::CrossProduct(Run, FVector::UpVector).GetSafeNormal2D();
		if (!Across.IsZero())
		{
			Out = FVector::DotProduct(Across, Along) < 0.f ? -Across : Across;
		}
	}
	Left = FMath::Max(Ahead * float(FVector::DotProduct(Along, Out)) - LimanEdge::Feeler - StandBack, 0.f);
	const float Allowed = FMath::Min(FMath::Sqrt(2.f * Brake * Left), Left / FMath::Max(Seconds, 0.001f));
	const float Outward = FVector::DotProduct(Velocity, Out);
	FVector Sideways = Velocity - Out * Outward;
	if (IsOutward(Push))
	{
		// It slows down altogether, rather than being led along the edge like a ball along a wall.
		const float Going = Sideways.Size(), Share = Left < 0.5f ? 0.f : Outward > Allowed ? Allowed / Outward : 1.f;
		Sideways = Sideways.GetClampedToMaxSize(FMath::Max(Going * Share, Going - 2.f * Brake * Seconds));
	}
	Velocity = Sideways + Out * FMath::Min(Outward, Allowed);
}

bool UCatEdgeComponent::Advance(float Seconds, const FVector& Push, bool bPushed, bool bLanding)
{
	bHesitating = bPushed && Left < LimanEdge::AtEdge && IsOutward(Push);
	Nerve = FMath::Clamp(Nerve + (bHesitating ? Seconds / (bLanding ? NerveForLanding : NerveSeconds) : -Seconds * 3.f), 0.f, 1.f);
	return bHesitating && Nerve >= 1.f;
}

void UCatEdgeComponent::Leave()
{
	Out = FVector::ZeroVector;
	Nerve = 0.f;
	bHesitating = false;
}
