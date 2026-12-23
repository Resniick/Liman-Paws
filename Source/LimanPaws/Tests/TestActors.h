#pragma once

#include "Components/SphereComponent.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "TestActors.generated.h"

/** Counts how often it is used. Only for automated tests; Unreal needs actor classes to exist in every build. */
UCLASS(NotPlaceable, NotBlueprintable, HideDropdown)
class ATestInteractable : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ATestInteractable()
	{
		USphereComponent* Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Sphere"));
		Sphere->InitSphereRadius(5.f);
		Sphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
		RootComponent = Sphere;
	}

	virtual bool CanInteract(const AActor* By) const override { return bUsable; }
	virtual FText GetPrompt() const override { return FText::GetEmpty(); }
	virtual void Interact(AActor* By) override { ++Uses; }

	bool bUsable = true;
	int32 Uses = 0;
};
