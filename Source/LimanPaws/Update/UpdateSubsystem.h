#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UpdateSubsystem.generated.h"

class FUpdater;

/** Connects the updater to GitHub and to the running game. Does nothing in the editor or in a folder that is laid out differently. */
UCLASS()
class LIMANPAWS_API UUpdateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The game works: removes the version before it, and looks for a newer one. Only the first call counts. */
	void Begin();

	/** Null where the game cannot update itself. */
	TSharedPtr<FUpdater> GetUpdater() const { return Updater; }

	/** Ends the game at once. Only from the title, where nothing is going on. */
	static void LeaveNow();

	/** The page with all versions, for people. */
	static void OpenDownloads();

private:
	void HandleChanged();

	/** The folder with LimanPaws.exe. */
	FString Root;
	TSharedPtr<FUpdater> Updater;
	bool bBegun = false;
};
