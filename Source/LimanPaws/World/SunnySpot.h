#pragma once

#include "CoreMinimal.h"
#include "Core/EventSource.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "SunnySpot.generated.h"

class UCatBehaviorComponent;
class UStaticMeshComponent;
struct FLimanGameEvent;

/** A warm place where a cat tucks in its paws sooner. Resting there is an event of its own. */
UCLASS()
class LIMANPAWS_API ASunnySpot : public AActor, public IEventSource
{
	GENERATED_BODY()

public:
	ASunnySpot();

	/** Sent each time the cat settles down here. */
	UPROPERTY(EditAnywhere, Category = "Spot", meta = (Categories = "World.Event"))
	FGameplayTag EventTag;

	/** Shown on the map. */
	UPROPERTY(EditAnywhere, Category = "Spot")
	FText DisplayName;

	UPROPERTY(EditAnywhere, Category = "Spot")
	float Radius = 60.f; // cm

	/** What lies there. */
	UPROPERTY(VisibleAnywhere, Category = "Spot")
	TObjectPtr<UStaticMeshComponent> Mesh;

	bool Contains(const FVector& Place) const;

	/** The spot at a place, or null. */
	static const ASunnySpot* FindAt(const UWorld* World, const FVector& Place);

	virtual FGameplayTag GetPossibleEvent() const override { return EventTag; }
	virtual FText GetPlaceName() const override { return DisplayName; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void HandleLoaf(const FLimanGameEvent& Event);

	TWeakObjectPtr<UCatBehaviorComponent> Guest;
	bool bResting = false;
	FDelegateHandle LoafHandle;
};
