#include "Cat/CatEdgeComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "World/WaterReturnVolume.h"

namespace LimanEdge
{
	constexpr float Feeler = 5.f;    // cm: gaps narrower than twice this are not an edge
	constexpr float StepDown = 15.f; // cm the ground may drop and still be ground: as much as the cat steps up, and a little
	constexpr float Beyond = 12.f;   // cm past the edge where it looks down
	constexpr float Aside = 20.f;    // degrees between two looks, to see which way the edge runs
	constexpr float AtEdge = 3.f;    // cm
	constexpr float Outward = 0.42f; // cosine: a push within 65 degrees of straight out means out there
	constexpr float StillOutward = 0.36f; // and within 69 once the cat stands there, so that it does not waver
	constexpr float BarelyOutward = 0.1f; // the same when it cannot walk along the edge
}

bool UCatEdgeComponent::FindGround(FVector& Place) const
{
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatEdge), false, GetOwner());
	if (!GetWorld()->SweepSingleByObjectType(Hit, Place + FVector(0.f, 0.f, 16.f + LimanEdge::Feeler), Place + FVector(0.f, 0.f, LimanEdge::Feeler - LimanEdge::StepDown), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(LimanEdge::Feeler), Query))
	{
		return false;
	}
	if (!Hit.bStartPenetrating) // Otherwise something stands there, which is no edge either.
	{
		Place.Z = Hit.Location.Z - LimanEdge::Feeler;
	}
	return true;
}

float UCatEdgeComponent::FindEnd(const FVector& Along, float Furthest, FVector* OutOver) const
{
	const FVector Feet = GetOwner()->GetActorLocation() - FVector(0.f, 0.f, GetOwner()->GetSimpleCollisionHalfHeight());
	FVector Ground = Feet;
	FindGround(Ground);
	const auto At = [&](float Ahead) { return FVector(Feet.X + Along.X * Ahead, Feet.Y + Along.Y * Ahead, Ground.Z); };
	constexpr float Step = 6.f;
	for (float Ahead = Step; Ahead < Furthest + Step; Ahead += Step)
	{
		FVector Next = At(Ahead);
		if (FindGround(Next))
		{
			Ground = Next;
			continue;
		}
		if (OutOver)
		{
			*OutOver = At(Ahead + LimanEdge::Beyond);
		}
		float On = Ahead - Step, Off = Ahead;
		for (int32 Try = 0; Try < 4; ++Try)
		{
			const float Half = (On + Off) / 2.f;
			FVector Middle = At(Half);
			(FindGround(Middle) ? On : Off) = Half;
		}
		return On;
	}
	return -1.f;
}

void UCatEdgeComponent::LookDown(const FVector& Over)
{
	bWater = AWaterReturnVolume::IsBelow(*GetWorld(), Over, GetOwner());
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatDrop), false, GetOwner());
	constexpr float Deepest = 1000.f;
	Drop = GetWorld()->LineTraceSingleByObjectType(Hit, Over, Over - FVector(0.f, 0.f, Deepest), FCollisionObjectQueryParams(ECC_WorldStatic), Query) ? Hit.Distance : Deepest;
}

float UCatEdgeComponent::GetRespect() const
{
	return bWater ? 1.f : FMath::Min(0.5f + Drop / 300.f, 1.f);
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
	if (Along.IsZero())
	{
		return;
	}
	const float Closest = StandBack + LimanEdge::Feeler + 8.f;
	const float Furthest = Closest + Speed * Speed / (2.f * Brake) + Speed * Seconds;
	FVector Over;
	float Ahead = FindEnd(Along, Furthest, &Over);
	if (Ahead < 0.f && !Before.IsZero())
	{
		Along = Before; // Walking along an edge, it keeps an eye on it.
		Ahead = FindEnd(Along, Closest, &Over);
	}
	if (Ahead < 0.f)
	{
		return;
	}
	LookDown(Over);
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
	const bool bWas = bHesitating; // The first frame does not count, however long: it has to look where it could land.
	const bool bAtEdge = bPushed && !Out.IsZero() && Left < LimanEdge::AtEdge;
	// Against the armrest of a bench there is only one way on, and that is down. Against a bollard on the quay it had better stay.
	const bool bHeldUp = bAtEdge && !bWater && GetOwner()->GetVelocity().Size2D() < 20.f && FVector::DotProduct(Push.GetSafeNormal2D(), Out) > LimanEdge::BarelyOutward;
	Stuck = bHeldUp ? Stuck + Seconds : 0.f;
	bHesitating = bAtEdge && (IsOutward(Push) || Stuck > 0.1f);
	const float Needed = !bWater ? FMath::Min(NerveForDrop + NervePerMetre * Drop / 100.f, NerveForDeepest) : bLanding ? NerveForLanding : NerveSeconds;
	Nerve = FMath::Clamp(Nerve + (!bHesitating ? -Seconds * 3.f : bWas ? Seconds / Needed : 0.f), 0.f, 1.f);
	return bHesitating && Nerve >= 1.f;
}

void UCatEdgeComponent::Leave()
{
	Out = FVector::ZeroVector;
	Nerve = 0.f;
	bHesitating = false;
}
