#pragma once

#include "CoreMinimal.h"
#include "Animals/Standoff.h"
#include "Core/EventSource.h"
#include "GameFramework/Actor.h"
#include "Interaction/Conversation.h"
#include "Interaction/Interactable.h"
#include "RivalCat.generated.h"

class ACatCharacter;
class UCapsuleComponent;
class UCatInterestComponent;
class UCatPoseComponent;
class UMissionDataAsset;
class USoundBase;
struct FLimanGameEvent;

/**
 * A tom who thinks a corner of the town is his. Talk to him and he asks for a fight: see FStandoff. The missions that
 * name him as their giver are his to offer. Beaten, he lies down and looks the other way for a while.
 */
UCLASS()
class LIMANPAWS_API ARivalCat : public AActor, public IEventSource, public IInteractable
{
	GENERATED_BODY()

public:
	ARivalCat();

	/** Name used in the save and by his missions. Must not change after release. */
	UPROPERTY(EditAnywhere, Category = "Rival")
	FName PersonId;

	UPROPERTY(EditAnywhere, Category = "Rival")
	FText DisplayName;

	/** The corner, for the map and the screen. */
	UPROPERTY(EditAnywhere, Category = "Rival")
	FText PlaceName;

	UPROPERTY(EditAnywhere, Category = "Rival")
	TObjectPtr<USoundBase> Hiss;

	UPROPERTY(EditAnywhere, Category = "Rival")
	TObjectPtr<USoundBase> Yowl;

	/** Seconds he stays beaten. */
	UPROPERTY(EditAnywhere, Category = "Rival")
	float BackAfter = 30.f;

	const FStandoff& GetStandoff() const { return Standoff; }
	bool IsBeaten() const { return bBeaten; }
	UCatPoseComponent* GetPose() const { return Pose; }

	/** Has a mission to offer, or thanks to give. */
	bool HasNews() const;

	/** What he would say now. Its OnEnd starts the fight, if that was agreed to. */
	FTalk WhatToSay() const;

	/** The fight, without the talk before it. */
	void Challenge(ACatCharacter& Who);

	virtual bool CanInteract(const AActor* By) const override { return !Standoff.bOn && !bBeaten && FinishIn <= 0.f; }
	virtual FText GetPrompt() const override;
	virtual void Interact(AActor* By) override;

	virtual FGameplayTag GetPossibleEvent() const override;
	virtual FText GetPlaceName() const override { return PlaceName; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void HandleSwipe(const FLimanGameEvent& Event);
	void Settle(FStandoff::EEnd End);

	/** After the last blow has been seen. */
	void Finish();
	void Show(float DeltaSeconds);
	void Tell(const FGameplayTag& What);
	void Say(USoundBase* Sound) const;

	/** The mission he has something to say about: one to thank for, to do or to offer. Or null. */
	const UMissionDataAsset* FindMission() const;

	UPROPERTY(VisibleAnywhere, Category = "Rival")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, Category = "Rival")
	TObjectPtr<UCatPoseComponent> Pose;

	UPROPERTY(VisibleAnywhere, Category = "Rival")
	TObjectPtr<UCatInterestComponent> Interest;

	TWeakObjectPtr<ACatCharacter> Cat;
	FDelegateHandle SwipeHandle;
	FStandoff Standoff;
	float Wait = 0.f;     // seconds until he gets over it
	float FinishIn = 0.f; // seconds the last blow is still shown, or 0
	float SpeakIn = 0.f; // seconds until he has the last word, or 0
	float HomeYaw = 0.f; // degrees
	bool bBeaten = false;
	bool bGloat = false; // he won the last one
	bool bTaught = false;
};
