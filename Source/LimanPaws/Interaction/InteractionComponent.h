#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractionComponent.generated.h"

/** Finds the nearest usable thing in front of its owner. */
UCLASS(ClassGroup = "Interaction", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInteractionComponent();

	/** How far the owner can reach, in cm. */
	UPROPERTY(EditAnywhere, Category = "Interaction")
	float Reach = 150.f;

	/** What would be used now, or null. */
	AActor* GetFocused() const { return Focused.Get(); }

	/** Uses the focused thing. Returns false if there is none. */
	bool Interact();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	AActor* FindBest() const;

	TWeakObjectPtr<AActor> Focused;
};
