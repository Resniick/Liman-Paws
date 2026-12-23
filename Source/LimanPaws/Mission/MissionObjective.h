#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "MissionObjective.generated.h"

struct FLimanGameEvent;

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class UMissionObjective : public UInterface
{
	GENERATED_BODY()
};

/** One step of a mission. The mission system only ever talks to objectives through this. */
class LIMANPAWS_API IMissionObjective
{
	GENERATED_BODY()

public:
	/** Called once when this step becomes the current one, before any event. */
	virtual void Begin() = 0;

	virtual void HandleEvent(const FLimanGameEvent& Event) = 0;

	virtual bool IsComplete() const = 0;

	/** A single number that is enough to restore this step from a save. */
	virtual int32 GetProgress() const = 0;

	virtual void RestoreProgress(int32 Progress) = 0;

	/** For the screen, such as "7 / 10". */
	virtual FText GetProgressText() const = 0;

	/** Whether the player should go to this thing, for the marks on the map. */
	virtual bool Wants(const AActor& Thing) const { return false; }
};

/** Base for objectives that are set up inside a mission data asset. */
UCLASS(Abstract, BlueprintType, EditInlineNew, DefaultToInstanced, CollapseCategories)
class LIMANPAWS_API UMissionObjectiveBase : public UObject, public IMissionObjective
{
	GENERATED_BODY()

public:
	/** What the player is asked to do, such as "Get petted around the harbor". */
	UPROPERTY(EditAnywhere, Category = "Objective")
	FText Description;

	virtual void Begin() override {}
	virtual void HandleEvent(const FLimanGameEvent& Event) override PURE_VIRTUAL(UMissionObjectiveBase::HandleEvent, );
	virtual bool IsComplete() const override PURE_VIRTUAL(UMissionObjectiveBase::IsComplete, return false;);
	virtual int32 GetProgress() const override PURE_VIRTUAL(UMissionObjectiveBase::GetProgress, return 0;);
	virtual void RestoreProgress(int32 Progress) override PURE_VIRTUAL(UMissionObjectiveBase::RestoreProgress, );
	virtual FText GetProgressText() const override PURE_VIRTUAL(UMissionObjectiveBase::GetProgressText, return FText::GetEmpty(););
};
