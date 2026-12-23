#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GameplayTagContainer.h"
#include "LimanHud.generated.h"

class SLimanHud;
class SLimanMenu;
class SLimanTalk;
class SWidget;
enum class EMissionStatus : uint8;

/** Puts the play screen and the menu up while a level runs. What they show is decided in HudView and LimanMenu. */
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

private:
	void HandleMissionChanged(FGameplayTag Mission, EMissionStatus Status);

	TSharedPtr<SLimanHud> Screen;
	TSharedPtr<SLimanTalk> TalkScreen;
	TSharedPtr<SLimanMenu> MenuScreen;
	FDelegateHandle MissionHandle;
};
