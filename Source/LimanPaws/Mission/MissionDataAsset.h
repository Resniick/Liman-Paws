#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MissionDataAsset.generated.h"

class UMissionObjectiveBase;

/** A whole mission as data. New missions built from existing objective types need no code. */
UCLASS(BlueprintType)
class LIMANPAWS_API UMissionDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Unique name for this mission. Add new ones in Project Settings > Gameplay Tags, under Mission. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (Categories = "Mission"))
	FGameplayTag MissionTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (MultiLine = true))
	FText Description;

	/** Why it matters, for the mission list. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (MultiLine = true))
	FText Purpose;

	/** The PersonId of the rival cat who offers this. Empty means the old cat on the quay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talk")
	FName GiverId;

	/** What the giver says when asking for this, one page each. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talk", meta = (MultiLine = true))
	TArray<FText> Offer;

	/** Said while it is being done. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talk", meta = (MultiLine = true))
	TArray<FText> Reminder;

	/** Said once when it is finished. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talk", meta = (MultiLine = true))
	TArray<FText> Thanks;

	/** Missions or rewards that must be finished first. Empty means open from the start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FGameplayTagContainer PrerequisiteTags;

	/** Done one after the other, top to bottom. */
	UPROPERTY(EditAnywhere, Instanced, Category = "Mission")
	TArray<TObjectPtr<UMissionObjectiveBase>> Objectives;

	/** Given on completion. Other missions can ask for these as prerequisites. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FGameplayTagContainer RewardTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (Categories = "Music.Mood"))
	FGameplayTag MusicMood;
};
