#pragma once

#include "CoreMinimal.h"
#include "Mission/MissionObjective.h"
#include "Objective_WinOverPeople.generated.h"

/** Done once enough grumpy people have been won over with a trinket. Those won over before the mission count. */
UCLASS(meta = (DisplayName = "Win over grumpy people"))
class LIMANPAWS_API UObjective_WinOverPeople : public UMissionObjectiveBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Objective", meta = (ClampMin = 1))
	int32 RequiredCount = 1;

	virtual void Begin() override;
	virtual void HandleEvent(const FLimanGameEvent& Event) override;
	virtual bool IsComplete() const override { return Count >= RequiredCount; }
	virtual int32 GetProgress() const override { return Count; }
	virtual void RestoreProgress(int32 Progress) override {} // The save already knows who they are.
	virtual FText GetProgressText() const override;
	virtual bool Wants(const AActor& Thing) const override;

private:
	int32 Count = 0;
};
