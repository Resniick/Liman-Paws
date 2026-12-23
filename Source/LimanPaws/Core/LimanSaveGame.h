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
	/** Raise this when old saves need changing, and change them in ULimanSaveSubsystem after loading. */
	static constexpr int32 CurrentVersion = 1;

	/** Which version wrote the file. Stays 0 here, as only what differs from it is written: 0.1 wrote none. */
	UPROPERTY()
	int32 Version = 0;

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
