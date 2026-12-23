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
