#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MissionSubsystem.generated.h"

class UMissionDataAsset;
class UMissionObjectiveBase;
struct FLimanGameEvent;

UENUM()
enum class EMissionStatus : uint8
{
	NotStarted,
	Active,
	Complete
};

/** A mission being played: its data, and private copies of its objectives. */
USTRUCT()
struct FActiveMission
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const UMissionDataAsset> Data;

	UPROPERTY()
	TArray<TObjectPtr<UMissionObjectiveBase>> Objectives;

	int32 ObjectiveIndex = 0;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnMissionChanged, FGameplayTag /*Mission*/, EMissionStatus);

/** Runs missions, feeds them events and saves their progress. Knows nothing about any particular mission. */
UCLASS()
class LIMANPAWS_API UMissionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/**
	 * Starts a mission, or picks it up where the save left it.
	 * Returns false if it cannot be played now: already active or complete, prerequisites missing, or set up wrongly.
	 */
	bool StartMission(const UMissionDataAsset* Mission);

	/** Tells which missions there are, in the order they are offered. Those the save says were begun go on. */
	void SetMissions(TConstArrayView<TObjectPtr<UMissionDataAsset>> All);
	const TArray<TObjectPtr<const UMissionDataAsset>>& GetMissions() const { return Known; }

	/** On offer: not begun, and everything that has to be finished first is. */
	bool CanStart(const UMissionDataAsset& Mission) const;

	EMissionStatus GetStatus(FGameplayTag Mission) const;

	/** The step being worked on, or null if the mission is not active. */
	const UMissionObjectiveBase* GetCurrentObjective(FGameplayTag Mission) const;

	/** The data of an active mission, or null. */
	const UMissionDataAsset* GetActiveData(FGameplayTag Mission) const;

	/** The mission shown while playing: the one the player follows, else the one last accepted or worked on. Empty if none is active. */
	FGameplayTag GetFocusedMission() const { return Focused; }

	/** Keeps an active mission on the screen until it is finished. Remembered in the save. */
	bool Follow(FGameplayTag Mission);

	/** A mission started, advanced or finished. Finished missions are reported once. */
	FOnMissionChanged OnMissionChanged;

private:
	void HandleEvent(const FLimanGameEvent& Event);
	void HandleSaveReplaced();
	void SaveMission(const FActiveMission& Mission, bool bComplete) const;

	/** Goes on to the first step that is not done yet and saves where the mission is. Returns true if none is left. */
	bool Advance(FActiveMission& Mission) const;

	/** Moves the focus away from a mission that is no longer active. */
	void Refocus();

	UPROPERTY()
	TMap<FGameplayTag, FActiveMission> Active;

	UPROPERTY()
	TArray<TObjectPtr<const UMissionDataAsset>> Known;

	FGameplayTag Focused;

	FDelegateHandle EventHandle;
	FDelegateHandle SaveHandle;
};
