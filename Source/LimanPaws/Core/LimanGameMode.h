#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameplayTagContainer.h"
#include "LimanGameMode.generated.h"

class UMissionDataAsset;
class USoundBase;

/** Starts a level: the cat, the screen, the music and the missions. */
UCLASS()
class LIMANPAWS_API ALimanGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALimanGameMode();

	/** Offered as soon as the level starts. A mission that is not yet unlocked is skipped. */
	UPROPERTY(EditAnywhere, Category = "Missions")
	TArray<TObjectPtr<UMissionDataAsset>> Missions;

	/** Played when something happens in the world, by event. */
	UPROPERTY(EditAnywhere, Category = "Sound", meta = (Categories = "World.Event"))
	TMap<FGameplayTag, TObjectPtr<USoundBase>> EventSounds;

	/** Shows the title, or starts playing at once if the level was opened with the option "Play". */
	virtual void StartPlay() override;

	/** Starts every mission that can start. Does nothing to those already running. */
	void StartMissions();

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	FDelegateHandle EventHandle;
};
