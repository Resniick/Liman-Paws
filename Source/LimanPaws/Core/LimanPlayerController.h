#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "UI/LimanMenu.h"
#include "LimanPlayerController.generated.h"

class UCatControls;

/** Runs the menu: the title over the harbor, pausing, and who gets the mouse and keys. */
UCLASS()
class LIMANPAWS_API ALimanPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Shows the title. The camera looks from the actor with the tag "TitleView", if the level has one. */
	void ShowTitle();

	FLimanMenu& GetMenu() { return Menu; }

	/** The title or a pause is in front of the game. */
	bool IsMenuOpen() const { return Menu.IsOpen(); }

	virtual void BeginPlay() override;

protected:
	virtual void SetupInputComponent() override;

private:
	void OpenPauseMenu();
	void Continue();
	void StartNewGame();

	/** Loads the level again, so everything in it is as the save says. */
	void Reopen(const TCHAR* Options);

	void HandleMenuChanged();

	FLimanMenu Menu;

	UPROPERTY()
	TObjectPtr<UCatControls> Controls;
};
