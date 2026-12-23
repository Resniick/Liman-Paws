#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Conversation.h"
#include "Interaction/Interactable.h"
#include "MissionGiver.generated.h"

class UCapsuleComponent;
class UCatPoseComponent;
class UMissionDataAsset;
class USoundBase;

/** A cat who sits somewhere in town and knows what needs doing. What he says about each mission is in its data. */
UCLASS()
class LIMANPAWS_API AMissionGiver : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AMissionGiver();

	/** Name used in the save. Must not change after release. */
	UPROPERTY(EditInstanceOnly, Category = "Talk")
	FName PersonId;

	/** Shown on screen. */
	UPROPERTY(EditInstanceOnly, Category = "Talk")
	FText DisplayName;

	/** Where to find him, such as "The old cat by the boats". */
	UPROPERTY(EditInstanceOnly, Category = "Talk")
	FText Whereabouts;

	/** Heard when he starts to talk. */
	UPROPERTY(EditAnywhere, Category = "Talk")
	TObjectPtr<USoundBase> Voice;

	/** Said the first time, one page each. */
	UPROPERTY(EditInstanceOnly, Category = "Talk", meta = (MultiLine = true))
	TArray<FText> Greeting;

	/** Said when everything is done. */
	UPROPERTY(EditInstanceOnly, Category = "Talk", meta = (MultiLine = true))
	TArray<FText> Resting;

	/** Has a mission to offer, or thanks to give. */
	bool HasNews() const;

	/** What he would say now. Its OnEnd starts what was accepted, and remembers what has been said. */
	FTalk WhatToSay() const;

	UCatPoseComponent* GetPose() const { return Pose; }

	virtual bool CanInteract(const AActor* By) const override { return true; }
	virtual FText GetPrompt() const override;
	virtual void Interact(AActor* By) override;

	virtual void Tick(float DeltaSeconds) override;

private:
	/** The mission to ask about now, or null. Not the one that was just turned down, if there is another. */
	const UMissionDataAsset* GetNextOffer() const;

	UPROPERTY(VisibleAnywhere, Category = "Talk")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, Category = "Talk")
	TObjectPtr<UCatPoseComponent> Pose;

	/** Turned down last. Only until the game is closed. */
	mutable TWeakObjectPtr<const UMissionDataAsset> TurnedDown;
};
