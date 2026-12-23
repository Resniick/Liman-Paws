#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Mission/MissionObjective.h"
#include "Objective_EachOf.generated.h"

/** Done once each of several things has happened, in any order: every sunny spot tried, every fountain drunk from. */
UCLASS(meta = (DisplayName = "Each of several events"))
class LIMANPAWS_API UObjective_EachOf : public UMissionObjectiveBase
{
	GENERATED_BODY()

public:
	/** At most 31. Only add new ones at the end: saves remember them by their place in this list. */
	UPROPERTY(EditAnywhere, Category = "Objective")
	TArray<FGameplayTag> EventTags;

	/** Whether one of them has happened. */
	bool Has(const FGameplayTag& EventTag) const;

	virtual void HandleEvent(const FLimanGameEvent& Event) override;
	virtual bool IsComplete() const override;
	virtual int32 GetProgress() const override { return Done; }
	virtual void RestoreProgress(int32 Progress) override;
	virtual FText GetProgressText() const override;
	virtual bool Wants(const AActor& Thing) const override;

private:
	int32 Done = 0; // one bit for each
};
