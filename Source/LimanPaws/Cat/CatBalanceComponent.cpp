#include "Cat/CatBalanceComponent.h"

#include "GameFramework/Actor.h"

namespace LimanBalance
{
	constexpr float Sideways = 0.42f;   // cosine: a push more than 65 degrees off the beam means to get off it
	constexpr float Hurry = 700.f;      // cm/s²
	constexpr float Pull = 9.f;         // 1/s: back to the middle
	constexpr float FastestPull = 45.f; // cm/s
	constexpr float Ahead = 32.f;       // cm: as far as the cat looks for an edge above water
	constexpr float TurnGoing = 420.f;  // degrees/s
	constexpr float TurnStanding = 200.f;
}

void UCatBalanceComponent::Lead(FVector& Velocity, const FVector& Push, float TopSpeed, float Seconds)
{
	const AActor& Cat = *GetOwner();
	const auto Probe = [&Cat](const FVector& Place, float& Height) { return FCatFooting::Look(Cat, Place, Height); };
	const FVector Feet = Cat.GetActorLocation() - FVector(0.f, 0.f, Cat.GetSimpleCollisionHalfHeight());
	const bool bWas = IsBalancing();
	Footing = FCatFooting::Feel(Feet, Probe);
	bUnderWay = false;
	if (!Footing.IsNarrow())
	{
		Leave();
		return;
	}
	const FVector Way = Push.GetSafeNormal2D();
	const float Share = Footing.Kind == FCatFooting::EKind::Beam ? float(FVector::DotProduct(Way, Footing.Along)) : 0.f;
	if (!bWas)
	{
		Going = FMath::Abs(FVector::DotProduct(Velocity, Footing.Along));
	}
	const FVector ToMiddle = ((Footing.Middle - Feet) * FVector(1.f, 1.f, 0.f) * LimanBalance::Pull).GetClampedToMaxSize(LimanBalance::FastestPull);
	if (FMath::Abs(Share) > LimanBalance::Sideways)
	{
		Aside = 0.f;
		const FVector Along = Footing.Along * FMath::Sign(Share);
		Going = FMath::FInterpConstantTo(Going, TopSpeed, Seconds, LimanBalance::Hurry);
		Velocity = Along * Going + ToMiddle;
		bUnderWay = FCatFooting::GoesOn(Footing.Middle, Along, LimanBalance::Ahead, Probe);
		return;
	}
	Going = 0.f;
	Aside = Way.IsZero() ? 0.f : Aside + Seconds;
	if (Aside < SecondsToStepOff)
	{
		Velocity = ToMiddle;
	}
}

FVector UCatBalanceComponent::Turn(const FVector& Push) const
{
	const float Share = Footing.Kind == FCatFooting::EKind::Beam ? float(FVector::DotProduct(Push.GetSafeNormal2D(), Footing.Along)) : 0.f;
	return FMath::Abs(Share) > LimanBalance::Sideways ? Footing.Along * FMath::Sign(Share) * Push.Size2D() : Push;
}

void UCatBalanceComponent::Leave()
{
	Footing = FCatFooting();
	Going = Aside = 0.f;
	bUnderWay = false;
}

FRotator UCatBalanceComponent::Face(const FRotator& Now, const FVector& Push, float Seconds) const
{
	const FVector Way = Push.GetSafeNormal2D();
	const bool bBeam = Footing.Kind == FCatFooting::EKind::Beam;
	const float Share = FVector::DotProduct(Way.IsZero() ? Now.Vector() : Way, Footing.Along);
	FVector Towards = Way;
	if (bBeam && (Way.IsZero() || FMath::Abs(Share) > LimanBalance::Sideways))
	{
		Towards = Footing.Along * (Share < 0.f ? -1.f : 1.f);
	}
	return Towards.IsZero() ? Now : FMath::RInterpConstantTo(Now, FRotator(0.f, Towards.Rotation().Yaw, 0.f), Seconds, Way.IsZero() ? LimanBalance::TurnStanding : LimanBalance::TurnGoing);
}
