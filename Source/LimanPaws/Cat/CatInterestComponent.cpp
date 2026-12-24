#include "Cat/CatInterestComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace LimanInterest
{
	/** Everything noticeable, in every loaded world. There are only ever a few dozen. */
	static TArray<UCatInterestComponent*> All;

	/** Things further above or below than this, in cm, are out of reach. */
	constexpr float MaxHeightDifference = 200.f;
}

AActor* UCatInterestComponent::FindNearest(const UWorld* World, ECatInterest Kind, const FVector& From, float Radius)
{
	AActor* Nearest = nullptr;
	float NearestDistance = Radius;
	for (const UCatInterestComponent* Interest : LimanInterest::All)
	{
		AActor* Owner = Interest->GetOwner();
		if (Interest->Kind != Kind || !IsValid(Owner) || Interest->GetWorld() != World)
		{
			continue;
		}
		const float Distance = GroundDistance(From, Owner->GetActorLocation());
		if (Distance <= NearestDistance)
		{
			Nearest = Owner;
			NearestDistance = Distance;
		}
	}
	return Nearest;
}

float UCatInterestComponent::GroundDistance(const FVector& A, const FVector& B)
{
	return FMath::Abs(A.Z - B.Z) > LimanInterest::MaxHeightDifference ? TNumericLimits<float>::Max() : float(FVector::Dist2D(A, B));
}

float UCatInterestComponent::GapToLegs(const AActor& Who, const FVector& From, FVector& Out)
{
	const UCatInterestComponent* Interest = Who.FindComponentByClass<UCatInterestComponent>();
	const bool bLegs = Interest && !Interest->Legs.IsEmpty();
	const float Radius = bLegs ? Interest->LegRadius : Who.GetSimpleCollisionRadius();
	const FVector Flat(1.f, 1.f, 0.f), Here = From * Flat;
	FVector Nearest = (bLegs ? Interest->Legs[0] : Who.GetActorLocation()) * Flat;
	for (int32 Leg = 1; bLegs && Leg < Interest->Legs.Num(); ++Leg)
	{
		const FVector Between = FMath::ClosestPointOnSegment(Here, Interest->Legs[Leg - 1] * Flat, Interest->Legs[Leg] * Flat);
		if (Leg == 1 || FVector::DistSquared(Here, Between) < FVector::DistSquared(Here, Nearest))
		{
			Nearest = Between;
		}
	}
	Out = (Here - Nearest).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	return float(FVector::Dist(Here, Nearest)) - Radius;
}

float UCatInterestComponent::GapTo(TConstArrayView<FCatBodyPart> Parts, const FVector& From, FVector& Out)
{
	float Smallest = TNumericLimits<float>::Max();
	for (const FCatBodyPart& Part : Parts)
	{
		const FVector Away = From - FMath::ClosestPointOnSegment(From, Part.From, Part.To);
		const float Gap = float(Away.Size()) - Part.Radius;
		if (Gap < Smallest)
		{
			Smallest = Gap;
			Out = Away.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		}
	}
	return Smallest;
}

void UCatInterestComponent::OnRegister()
{
	Super::OnRegister();
	LimanInterest::All.AddUnique(this);
}

void UCatInterestComponent::OnUnregister()
{
	LimanInterest::All.Remove(this);
	Super::OnUnregister();
}
