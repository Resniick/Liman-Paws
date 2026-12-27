#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/Conversation.h"
#include "UI/LimanBook.h"
#include "UI/LimanMenu.h"
#include "LimanPlayerController.generated.h"

class ACameraActor;
class AChessTable;
class UCatControls;

/** Runs what is in front of the game: the menu, conversations and the book, and which of them gets the mouse and keys. */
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

	FLimanBook& GetBook() { return Book; }

	/** The camera and the keys go to the chess board, or back to the cat with null. */
	void PlayChess(AChessTable* Table);
	AChessTable* GetChess() const { return Chess.Get(); }

	/** The title or a pause is in front of the game. */
	bool IsMenuOpen() const { return Menu.IsOpen(); }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

protected:
	virtual void SetupInputComponent() override;

private:
	void OpenPauseMenu();
	void OpenMissions();
	void OpenMap();
	void HandleBookChanged();
	void Continue();
	void StartNewGame();

	/** Loads the level again, so everything in it is as the save says. */
	void Reopen(const TCHAR* Options);

	/** The camera goes back to the cat. */
	void ShowCat(float BlendSeconds);
	void LookFromTitleView();
	void EndTalk();

	/** While the cat fights, the camera watches from the side and the cat does not walk or look around. */
	void WatchFight();

	bool IsFighting() const;

	/** Gives the mouse and keys to whatever is in front: the menu, a conversation or the game. */
	void UpdateFocus();

	/** Someone with a mission, if there is one in the level. */
	const AActor* FindGiver() const;

	FLimanMenu Menu;
	FConversation Conversation;
	FLimanBook Book;

	UPROPERTY()
	TObjectPtr<UCatControls> Controls;

	/** Shows two who talk. */
	UPROPERTY()
	TObjectPtr<ACameraActor> TalkCamera;

	TWeakObjectPtr<AActor> TalkingWith;
	TWeakObjectPtr<AChessTable> Chess;
	bool bWatchingFight = false;
};
