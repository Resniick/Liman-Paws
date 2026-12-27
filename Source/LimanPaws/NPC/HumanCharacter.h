#pragma once

#include "CoreMinimal.h"
#include "Core/EventSource.h"
#include "GameFramework/Character.h"
#include "Interaction/Interactable.h"
#include "HumanCharacter.generated.h"

class UHumanPoseComponent;
class UMoodTrustComponent;

/** Someone in town. Strolls between points, stops for a cat that asks nicely, and crouches to pet it. */
UCLASS()
class LIMANPAWS_API AHumanCharacter : public ACharacter, public IInteractable, public IEventSource
{
	GENERATED_BODY()

public:
	AHumanCharacter();

	/** Shown on screen. */
	UPROPERTY(EditInstanceOnly, Category = "People")
	FText DisplayName;

	/** Places to walk between, relative to where the person was put. Empty means standing still. */
	UPROPERTY(EditInstanceOnly, Category = "People", meta = (MakeEditWidget))
	TArray<FVector> StrollPoints;

	UPROPERTY(EditAnywhere, Category = "People")
	float StrollSpeed = 110.f; // cm/s

	/** Time spent standing at each point. */
	UPROPERTY(EditAnywhere, Category = "People")
	float PauseSeconds = 4.f;

	/** How long petting takes. */
	UPROPERTY(EditAnywhere, Category = "People")
	float PetSeconds = 6.f;

	/** Sits on a seat where they were put. */
	UPROPERTY(EditAnywhere, Category = "People")
	bool bSits = false;

	/** The right hand goes to this place in the world, holding something, when HoldOut is 1. */
	float HoldOut = 0.f;
	FVector HeldAt = FVector::ZeroVector;

	/** Looked at instead of the cat, while set. */
	TOptional<FVector> Watching;

	UMoodTrustComponent* GetMoodTrust() const { return MoodTrust; }
	bool IsPetting() const { return PetLeft > 0.f; }

	virtual bool CanInteract(const AActor* By) const override;
	virtual FText GetPrompt() const override;
	virtual void Interact(AActor* By) override;

	/** Pets a cat, unless too grumpy or just done. */
	virtual FGameplayTag GetPossibleEvent() const override;
	virtual FText GetPlaceName() const override { return DisplayName; }

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void Stroll(float DeltaSeconds);
	void GoToNextPoint(float Pause);

	UPROPERTY(VisibleAnywhere, Category = "People")
	TObjectPtr<UMoodTrustComponent> MoodTrust;

	UPROPERTY(VisibleAnywhere, Category = "People")
	TObjectPtr<UHumanPoseComponent> Pose;

	FVector Home = FVector::ZeroVector;
	int32 NextPoint = 0;
	float PauseLeft = 0.f; // seconds
	float Closest = TNumericLimits<float>::Max(); // cm, to the next point so far
	float StuckFor = 0.f;  // seconds without getting closer
	float PetLeft = 0.f;   // seconds
};
