#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Mission/MissionObjective.h"
#include "Objective_CountEvent.generated.h"

/** Done once an event has happened enough times: pets received, mice caught, feathers collected. */
UCLASS(meta = (DisplayName = "Count an event"))
class LIMANPAWS_API UObjective_CountEvent : public UMissionObjectiveBase
{
	GENERATED_BODY()

public:
	/** Counts this event and any more specific one below it. */
	UPROPERTY(EditAnywhere, Category = "Objective")
	FGameplayTag EventTag;

	UPROPERTY(EditAnywhere, Category = "Objective", meta = (ClampMin = 1))
	int32 RequiredCount = 1;

	virtual void HandleEvent(const FLimanGameEvent& Event) override;
	virtual bool IsComplete() const override;
	virtual int32 GetProgress() const override;
	virtual void RestoreProgress(int32 Progress) override;
	virtual FText GetProgressText() const override;
	virtual bool Wants(const AActor& Thing) const override;

private:
	int32 Count = 0;
};
