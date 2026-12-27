#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GameplayTagContainer.h"
#include "LimanHud.generated.h"

class SLimanBook;
class SLimanChess;
class SLimanHud;
class SLimanMenu;
class SLimanTalk;
class SWidget;
enum class EMissionStatus : uint8;

/** Puts up everything that is drawn over a level. What it shows is decided in HudView, Conversation, LimanBook and LimanMenu. */
UCLASS()
class LIMANPAWS_API ALimanHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Takes the keys while the menu is open. Null without a screen. */
	TSharedPtr<SWidget> GetMenuWidget() const;

	/** Takes the keys while someone talks. Null without a screen. */
	TSharedPtr<SWidget> GetTalkWidget() const;

	/** Takes the keys while the book is open. Null without a screen. */
	TSharedPtr<SWidget> GetBookWidget() const;

	/** Takes the keys while the cat plays chess. Null without a screen. */
	TSharedPtr<SWidget> GetChessWidget() const;

private:
	void HandleMissionChanged(FGameplayTag Mission, EMissionStatus Status);

	TSharedPtr<SLimanHud> Screen;
	TSharedPtr<SLimanTalk> TalkScreen;
	TSharedPtr<SLimanChess> ChessScreen;
	TSharedPtr<SLimanBook> BookScreen;
	TSharedPtr<SLimanMenu> MenuScreen;
	FDelegateHandle MissionHandle;
};
