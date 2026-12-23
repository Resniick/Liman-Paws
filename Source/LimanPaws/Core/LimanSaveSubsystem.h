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

	/** Loads a slot. A missing file gives a new game. So does one that cannot be used, which is then kept as <slot>.sav.bak. */
	void LoadSlot(const FString& Slot);

	/** Replaces the current save with an empty one and writes it. The old file is kept as <slot>.sav.old. */
	void StartNewGame();

	/** Writes the current save. Returns false if the disk refused. */
	bool Write();

	bool HasSaveFile() const;

	static FString GetSlotPath(const FString& Slot);

	/** The save was loaded or reset. Anything remembered from the old one is out of date. */
	FOnSaveReplaced OnSaveReplaced;

private:
	/** Moves a file that cannot be used out of the way of the next save. */
	bool KeepAside();

	UPROPERTY()
	TObjectPtr<ULimanSaveGame> Current;

	/** There is a file that could not be used and has not been moved aside yet. It must not be overwritten. */
	bool bFileInTheWay = false;

	FString CurrentSlot;
};
