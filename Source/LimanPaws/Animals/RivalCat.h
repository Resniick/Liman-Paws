#pragma once

#include "CoreMinimal.h"
#include "Animals/Standoff.h"
#include "Core/EventSource.h"
#include "GameFramework/Actor.h"
#include "RivalCat.generated.h"

class ACatCharacter;
class UCapsuleComponent;
class UCatInterestComponent;
class UCatPoseComponent;
class USoundBase;
struct FLimanGameEvent;

/**
 * A tom who thinks a corner of the town is his. Arch or hiss at him, or come too close, and it is a standoff: see
 * FStandoff. Beaten, he lies down and looks the other way for a while.
 */
UCLASS()
class LIMANPAWS_API ARivalCat : public AActor, public IEventSource
{
	GENERATED_BODY()

public:
	ARivalCat();

	UPROPERTY(EditAnywhere, Category = "Rival")
	FText DisplayName;

	/** The corner, for the map. */
	UPROPERTY(EditAnywhere, Category = "Rival")
	FText PlaceName;

	UPROPERTY(EditAnywhere, Category = "Rival")
	TObjectPtr<USoundBase> Hiss;

	UPROPERTY(EditAnywhere, Category = "Rival")
	TObjectPtr<USoundBase> Yowl;

	/** Seconds he stays beaten, and how far away the cat must be when he gets over it, in cm. */
	UPROPERTY(EditAnywhere, Category = "Rival")
	float BackAfter = 60.f;

	UPROPERTY(EditAnywhere, Category = "Rival")
	float BackDistance = 700.f;

	const FStandoff& GetStandoff() const { return Standoff; }
	bool IsBeaten() const { return bBeaten; }
	UCatPoseComponent* GetPose() const { return Pose; }

	virtual FGameplayTag GetPossibleEvent() const override;
	virtual FText GetPlaceName() const override { return PlaceName; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void HandleCat(const FLimanGameEvent& Event);
	void Challenge();
	void Settle(FStandoff::EEnd End);
	void Show(float DeltaSeconds);
	void Tell(const FGameplayTag& What);
	void Say(USoundBase* Sound) const;

	/** Whether the cat looks at him. */
	bool IsFacedBy(const AActor& Who) const;

	UPROPERTY(VisibleAnywhere, Category = "Rival")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, Category = "Rival")
	TObjectPtr<UCatPoseComponent> Pose;

	UPROPERTY(VisibleAnywhere, Category = "Rival")
	TObjectPtr<UCatInterestComponent> Interest;

	TWeakObjectPtr<ACatCharacter> Cat;
	FDelegateHandle CatHandle;
	FStandoff Standoff;
	float Arched = 0.f;  // seconds the cat's back still counts as up
	float Wait = 0.f;    // seconds until he gets over it
	float HomeYaw = 0.f; // degrees
	bool bBeaten = false;
};
