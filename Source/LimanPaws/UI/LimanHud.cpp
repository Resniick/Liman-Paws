#include "UI/LimanHud.h"

#include "Core/LimanPlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Mission/MissionSubsystem.h"
#include "UI/SLimanHud.h"
#include "UI/SLimanMenu.h"

void ALimanHud::BeginPlay()
{
	Super::BeginPlay();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport)
	{
		return; // Nothing to draw on.
	}
	Screen = SNew(SLimanHud).Player(PlayerOwner.Get());
	Viewport->AddViewportWidgetContent(Screen.ToSharedRef(), 0);
	MenuScreen = SNew(SLimanMenu).Player(Cast<ALimanPlayerController>(PlayerOwner));
	Viewport->AddViewportWidgetContent(MenuScreen.ToSharedRef(), 10);
	MissionHandle = GetGameInstance()->GetSubsystem<UMissionSubsystem>()->OnMissionChanged.AddUObject(this, &ALimanHud::HandleMissionChanged);
}

void ALimanHud::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Screen)
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Screen.ToSharedRef());
			Viewport->RemoveViewportWidgetContent(MenuScreen.ToSharedRef());
		}
		Screen.Reset();
		MenuScreen.Reset();
	}
	if (UMissionSubsystem* Missions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMissionSubsystem>() : nullptr)
	{
		Missions->OnMissionChanged.Remove(MissionHandle);
	}
	Super::EndPlay(Reason);
}

TSharedPtr<SWidget> ALimanHud::GetMenuWidget() const
{
	return MenuScreen;
}

void ALimanHud::HandleMissionChanged(FGameplayTag Mission, EMissionStatus Status)
{
	if (Status == EMissionStatus::Complete && Screen)
	{
		Screen->ShowMissionComplete();
	}
}
