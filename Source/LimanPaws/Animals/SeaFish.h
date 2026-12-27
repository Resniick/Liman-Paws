#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SeaFish.generated.h"

class UStaticMeshComponent;
struct FLimanGameEvent;

/** A sea bream that swims round and round, darts off from the cat, and can be caught. */
UCLASS()
class LIMANPAWS_API ASeaFish : public AActor
{
	GENERATED_BODY()

public:
	ASeaFish();

	/** How far from home it swims. */
	UPROPERTY(EditAnywhere, Category = "Fish")
	float Circle = 120.f; // cm

	/** How long until another one is there. */
	UPROPERTY(EditAnywhere, Category = "Fish")
	float Respawn = 40.f; // seconds

	UPROPERTY(VisibleAnywhere, Category = "Fish")
	TObjectPtr<UStaticMeshComponent> Body;

	bool IsGone() const { return Gone > 0.f; }
	FVector GetHome() const { return Home; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void HandleSwipe(const FLimanGameEvent& Event);
	void Catch(AActor* By);

	FVector Home = FVector::ZeroVector;
	float Angle = 0.f; // radians round home
	float Gone = 0.f;  // seconds until another one
	FDelegateHandle SwipeHandle;
};
