#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/Conversation.h"
#include "UI/LimanMenu.h"
#include "LimanPlayerController.generated.h"

class ACameraActor;
class UCatControls;

/** Runs the menu: the title over the harbor, pausing, and who gets the mouse and keys. */
UCLASS()
class LIMANPAWS_API ALimanPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Shows the title. The camera looks from the actor with the tag "TitleView", if the level has one. */
	void ShowTitle();

	/** Tells how it all began, and then hands over the cat. */
	void TellIntro();

	FLimanMenu& GetMenu() { return Menu; }

	/** Lets someone say something. The cat stands still and looks at them, and the camera shows them both. */
	void Talk(FTalk What, AActor* With);

	FConversation& GetConversation() { return Conversation; }

	/** The title or a pause is in front of the game. */
	bool IsMenuOpen() const { return Menu.IsOpen(); }

	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void SetupInputComponent() override;

private:
	void OpenPauseMenu();
	void Continue();
	void StartNewGame();

	/** Loads the level again, so everything in it is as the save says. */
	void Reopen(const TCHAR* Options);

	/** The camera goes back to the cat. */
	void ShowCat(float BlendSeconds);
	void LookFromTitleView();
	void EndTalk();

	/** Gives the mouse and keys to whatever is in front: the menu, a conversation or the game. */
	void UpdateFocus();

	/** Someone with a mission, if there is one in the level. */
	const AActor* FindGiver() const;

	FLimanMenu Menu;
	FConversation Conversation;

	UPROPERTY()
	TObjectPtr<UCatControls> Controls;

	/** Shows two who talk. */
	UPROPERTY()
	TObjectPtr<ACameraActor> TalkCamera;

	TWeakObjectPtr<AActor> TalkingWith;
};
