#include "UI/LimanHud.h"

#include "Core/LimanPlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"
#include "UI/SLimanBook.h"
#include "UI/SLimanChess.h"
#include "UI/SLimanHud.h"
#include "UI/SLimanMenu.h"
#include "UI/SLimanTalk.h"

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
	ChessScreen = SNew(SLimanChess).Player(Cast<ALimanPlayerController>(PlayerOwner));
	Viewport->AddViewportWidgetContent(ChessScreen.ToSharedRef(), 4);
	TalkScreen = SNew(SLimanTalk).Player(Cast<ALimanPlayerController>(PlayerOwner));
	Viewport->AddViewportWidgetContent(TalkScreen.ToSharedRef(), 5);
	BookScreen = SNew(SLimanBook).Player(Cast<ALimanPlayerController>(PlayerOwner));
	Viewport->AddViewportWidgetContent(BookScreen.ToSharedRef(), 7);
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
			Viewport->RemoveViewportWidgetContent(TalkScreen.ToSharedRef());
			Viewport->RemoveViewportWidgetContent(ChessScreen.ToSharedRef());
			Viewport->RemoveViewportWidgetContent(BookScreen.ToSharedRef());
			Viewport->RemoveViewportWidgetContent(MenuScreen.ToSharedRef());
		}
		Screen.Reset();
		TalkScreen.Reset();
		ChessScreen.Reset();
		BookScreen.Reset();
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

TSharedPtr<SWidget> ALimanHud::GetTalkWidget() const
{
	return TalkScreen;
}

TSharedPtr<SWidget> ALimanHud::GetBookWidget() const
{
	return BookScreen;
}

TSharedPtr<SWidget> ALimanHud::GetChessWidget() const
{
	return ChessScreen;
}

void ALimanHud::HandleMissionChanged(FGameplayTag Mission, EMissionStatus Status)
{
	if (Status == EMissionStatus::Complete && Screen)
	{
		const TArray<TObjectPtr<const UMissionDataAsset>>& All = GetGameInstance()->GetSubsystem<UMissionSubsystem>()->GetMissions();
		const TObjectPtr<const UMissionDataAsset>* Finished = All.FindByPredicate([Mission](const UMissionDataAsset* Each) { return Each->MissionTag == Mission; });
		Screen->ShowMissionComplete(Finished ? (*Finished)->Title : FText());
	}
}
