#include "Cat/CatEdgeComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "World/WaterReturnVolume.h"

namespace LimanEdge
{
	constexpr float Feeler = 5.f;    // cm: gaps narrower than twice this are not an edge
	constexpr float StepDown = 22.f; // cm the ground may drop and still be ground
	constexpr float Beyond = 12.f;   // cm past the edge where there has to be water
	constexpr float Aside = 20.f;    // degrees between two looks, to see which way the edge runs
	constexpr float AtEdge = 3.f;    // cm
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
		if (!AWaterReturnVolume::IsBelow(*GetWorld(), Feet + Along * (Ahead + LimanEdge::Beyond), GetOwner()))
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

void UCatEdgeComponent::Hold(FVector& Velocity, const FVector& Push, float Seconds)
{
	const FVector Before = Out;
	Out = FVector::ZeroVector;
	FVector Along = (Push.IsNearlyZero() ? Velocity : Push).GetSafeNormal2D();
	const float Speed = Velocity.Size2D();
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
	const float Over = FVector::DotProduct(Velocity, Out) - Allowed;
	if (Over > 0.f)
	{
		Velocity -= Out * Over;
	}
}

bool UCatEdgeComponent::Advance(float Seconds, const FVector& Push, bool bPushed)
{
	bHesitating = bPushed && !Out.IsZero() && Left < LimanEdge::AtEdge && FVector::DotProduct(Push.GetSafeNormal2D(), Out) > 0.65f;
	Nerve = FMath::Clamp(Nerve + (bHesitating ? Seconds / NerveSeconds : -Seconds * 3.f), 0.f, 1.f);
	return bHesitating && Nerve >= 1.f;
}

void UCatEdgeComponent::Leave()
{
	Out = FVector::ZeroVector;
	Nerve = 0.f;
	bHesitating = false;
}
