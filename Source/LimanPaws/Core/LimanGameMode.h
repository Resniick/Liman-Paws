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

	/** Every mission in the game, in the order they are offered. */
	UPROPERTY(EditAnywhere, Category = "Missions")
	TArray<TObjectPtr<UMissionDataAsset>> Missions;

	/** The story told at the start of a new game, one page each. */
	UPROPERTY(EditAnywhere, Category = "Missions", meta = (MultiLine = true))
	TArray<FText> Intro;

	/** Played when something happens in the world, by event. */
	UPROPERTY(EditAnywhere, Category = "Sound", meta = (Categories = "World.Event"))
	TMap<FGameplayTag, TObjectPtr<USoundBase>> EventSounds;

	/** Shows the title. Opened with the option "Play" the level starts playing at once, and with "Intro" it tells the story first. */
	virtual void StartPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	FDelegateHandle EventHandle;
};
