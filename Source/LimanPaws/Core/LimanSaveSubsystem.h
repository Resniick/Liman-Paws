#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LimanSaveSubsystem.generated.h"

class ULimanSaveGame;

DECLARE_MULTICAST_DELEGATE(FOnSaveReplaced);

/** Owns the current save and is the only place that touches the save file. */
UCLASS()
class LIMANPAWS_API ULimanSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static const TCHAR* DefaultSlot;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Never null once the subsystem is running. */
	ULimanSaveGame& Get() const { return *Current; }

	/** Loads a slot. A missing or damaged file gives a new game; a damaged one is also kept as <slot>.sav.bak. */
	void LoadSlot(const FString& Slot);

	/** Replaces the current save with an empty one and writes it. */
	void StartNewGame();

	/** Writes the current save. Returns false if the disk refused. */
	bool Write() const;

	bool HasSaveFile() const;

	static FString GetSlotPath(const FString& Slot);

	/** The save was loaded or reset. Anything remembered from the old one is out of date. */
	FOnSaveReplaced OnSaveReplaced;

private:
	UPROPERTY()
	TObjectPtr<ULimanSaveGame> Current;

	FString CurrentSlot;
};
