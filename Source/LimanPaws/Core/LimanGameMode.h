#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameplayTagContainer.h"
#include "UI/BookView.h"
#include "LimanGameMode.generated.h"

class UMissionDataAsset;
class UTexture2D;
class USoundBase;

/** A name written on the map. */
USTRUCT(BlueprintType)
struct FLimanMapName
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	FText Name;

	/** In the world, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	FVector2D Place = FVector2D::ZeroVector;

	/** Written when the map shows what is around the cat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	bool bNear = true;

	/** Written when the map shows the whole land. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	bool bFar = false;
};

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

	/** The painted map, up is +X in the world. Made by Tools/make_map.py. */
	UPROPERTY(EditAnywhere, Category = "Map")
	TObjectPtr<UTexture2D> MapPicture;

	/** The cat on the map, looking up. */
	UPROPERTY(EditAnywhere, Category = "Map")
	TObjectPtr<UTexture2D> MapCat;

	/** What the book is written on. */
	UPROPERTY(EditAnywhere, Category = "Map")
	TObjectPtr<UTexture2D> BookPaper;

	/** What is in the middle of the picture, and how much of the world it shows each way. In cm. */
	UPROPERTY(EditAnywhere, Category = "Map")
	FVector2D MapMiddle = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Map")
	float MapWidth = 10000.f;

	UPROPERTY(EditAnywhere, Category = "Map")
	TArray<FLimanMapName> MapNames;

	FMapArea GetMapArea() const { return { MapMiddle, MapWidth }; }

	/** Played when something happens in the world, by event. */
	UPROPERTY(EditAnywhere, Category = "Sound", meta = (Categories = "World.Event"))
	TMap<FGameplayTag, TObjectPtr<USoundBase>> EventSounds;

	/** Shows the title. Opened with the option "Play" the level starts playing at once, and with "Intro" it tells the story first. */
	virtual void StartPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	FDelegateHandle EventHandle;
};
