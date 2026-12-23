#include "Core/LimanGameMode.h"

#include "Audio/MusicDirectorSubsystem.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanPlayerController.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"
#include "UI/LimanHud.h"

ALimanGameMode::ALimanGameMode()
{
	HUDClass = ALimanHud::StaticClass();
	PlayerControllerClass = ALimanPlayerController::StaticClass();
}

void ALimanGameMode::StartPlay()
{
	Super::StartPlay();
	ULimanSettings::Get().PickQualityOnFirstLaunch();
	const UGameInstance* Game = GetGameInstance();
	EventHandle = Game->GetSubsystem<UGameEventSubsystem>()->Subscribe(FGameplayTag(),
		FOnLimanEvent::FDelegate::CreateWeakLambda(this, [this](const FLimanGameEvent& Event)
		{
			if (const TObjectPtr<USoundBase>* Sound = EventSounds.Find(Event.Tag))
			{
				UGameplayStatics::PlaySound2D(this, *Sound, ULimanSettings::Get().GetEffectsGain());
			}
		}));
	Game->GetSubsystem<UMusicDirectorSubsystem>()->Play();

	Game->GetSubsystem<UMissionSubsystem>()->SetMissions(Missions);
	ALimanPlayerController* Player = Cast<ALimanPlayerController>(GetWorld()->GetFirstPlayerController());
	if (Player && UGameplayStatics::HasOption(OptionsString, TEXT("Intro")))
	{
		Player->TellIntro();
	}
	else if (Player && !UGameplayStatics::HasOption(OptionsString, TEXT("Play")))
	{
		Player->ShowTitle();
	}
}

void ALimanGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameEventSubsystem* Events = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameEventSubsystem>() : nullptr)
	{
		Events->Unsubscribe(EventHandle);
	}
	Super::EndPlay(Reason);
}
