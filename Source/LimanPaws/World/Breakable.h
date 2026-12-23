#pragma once

#include "CoreMinimal.h"
#include "Core/EventSource.h"
#include "Engine/StaticMeshActor.h"
#include "GameplayTagContainer.h"
#include "Breakable.generated.h"

class USoundBase;

/** A glass or a pot that breaks when a paw helps it over the edge. Someone sets out a new one once the cat is gone. */
UCLASS()
class LIMANPAWS_API ABreakable : public AStaticMeshActor, public IEventSource
{
	GENERATED_BODY()

public:
	ABreakable();

	/** Sent when it breaks. */
	UPROPERTY(EditAnywhere, Category = "Breaking", meta = (Categories = "World.Event"))
	FGameplayTag EventTag;

	/** What is left on the ground. */
	UPROPERTY(EditAnywhere, Category = "Breaking")
	TObjectPtr<UStaticMesh> Pieces;

	UPROPERTY(EditAnywhere, Category = "Breaking")
	TObjectPtr<USoundBase> Sound;

	/** How far it has to fall to break, in cm. */
	UPROPERTY(EditAnywhere, Category = "Breaking")
	float BreakingFall = 35.f;

	/** Seconds until there is a new one, and how far away the cat must be by then, in cm. */
	UPROPERTY(EditAnywhere, Category = "Breaking")
	float BackAfter = 45.f;

	UPROPERTY(EditAnywhere, Category = "Breaking")
	float BackDistance = 900.f;

	bool IsBroken() const { return bBroken; }
	bool IsBodyHidden() const { return !GetStaticMeshComponent()->IsVisible(); }

	/** Stands where it is now, ready to be knocked over. */
	void SetUp();

	virtual FGameplayTag GetPossibleEvent() const override { return bBroken ? FGameplayTag() : EventTag; }

	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleHit(AActor* Me, AActor* Other, FVector Push, const FHitResult& Hit);

	void Break(const FVector& Ground);
	void TryToReturn();

	UPROPERTY(VisibleAnywhere, Category = "Breaking")
	TObjectPtr<UStaticMeshComponent> Rest;

	FTransform Place;
	FTimerHandle Wait;
	bool bBroken = false;
};
