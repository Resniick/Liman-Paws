#include "Interaction/InteractionComponent.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
}

void UInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Focused = FindBest();
}

bool UInteractionComponent::Interact()
{
	// Asked again, because it may have been used up since the last look around.
	AActor* Thing = Focused.Get();
	IInteractable* Interactable = Cast<IInteractable>(Thing);
	if (!Interactable || !Interactable->CanInteract(GetOwner()))
	{
		return false;
	}
	Interactable->Interact(GetOwner());
	return true;
}

AActor* UInteractionComponent::FindBest() const
{
	const FVector Here = GetOwner()->GetActorLocation();
	const FVector Forward = GetOwner()->GetActorForwardVector();
	TArray<FOverlapResult> Found;
	FCollisionQueryParams Ignore;
	Ignore.AddIgnoredActor(GetOwner());
	GetWorld()->OverlapMultiByObjectType(Found, Here, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllDynamicObjects), FCollisionShape::MakeSphere(Reach), Ignore);

	AActor* Best = nullptr;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FOverlapResult& Result : Found)
	{
		AActor* Actor = Result.GetActor();
		const IInteractable* Interactable = Cast<IInteractable>(Actor);
		if (!Interactable || !Interactable->CanInteract(GetOwner()))
		{
			continue;
		}
		const FVector To = Actor->GetActorLocation() - Here;
		if (FVector::DotProduct(Forward, To) >= 0.0 && To.SizeSquared2D() < BestDistance)
		{
			Best = Actor;
			BestDistance = To.SizeSquared2D();
		}
	}
	return Best;
}
