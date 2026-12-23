#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "GameplayTagContainer.h"
#include "LimanSaveGame.generated.h"

USTRUCT()
struct FSavedMission
{
	GENERATED_BODY()

	UPROPERTY()
	int32 ObjectiveIndex = 0;

	UPROPERTY()
	int32 Progress = 0;

	UPROPERTY()
	bool bComplete = false;
};

/** Everything the game remembers between sessions. */
UCLASS()
class LIMANPAWS_API ULimanSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TMap<FGameplayTag, FSavedMission> Missions;

	/** Trinkets picked up in the world, by the name each was placed with. */
	UPROPERTY()
	TSet<FName> CollectedTrinkets;

	/** Trinkets carried and not yet given away. */
	UPROPERTY()
	int32 TrinketsHeld = 0;

	/** Grumpy people already won over with a trinket. */
	UPROPERTY()
	TSet<FName> GiftedPeople;
};
