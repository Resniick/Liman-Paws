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

	/** Whoever gave it has said thank you. */
	UPROPERTY()
	bool bThanked = false;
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

	/** Missions that were begun. One that is only on offer is not here. */
	UPROPERTY()
	TMap<FGameplayTag, FSavedMission> Missions;

	/** The mission the player chose to see while playing. */
	UPROPERTY()
	FGameplayTag FollowedMission;

	/** Trinkets picked up in the world, by the name each was placed with. */
	UPROPERTY()
	TSet<FName> CollectedTrinkets;

	/** Trinkets carried and not yet given away. */
	UPROPERTY()
	int32 TrinketsHeld = 0;

	/** Grumpy people already won over with a trinket. */
	UPROPERTY()
	TSet<FName> GiftedPeople;

	/** People with missions who have introduced themselves. */
	UPROPERTY()
	TSet<FName> MetPeople;

	/** The story at the start of a new game has been told. */
	UPROPERTY()
	bool bHeardIntro = false;

	/** The chess game on the old man's table, move by move: "e2e4". */
	UPROPERTY()
	TArray<FString> ChessMoves;
};
