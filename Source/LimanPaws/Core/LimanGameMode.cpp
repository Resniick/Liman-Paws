#include "Core/LimanGameMode.h"

#include "Audio/MusicDirectorSubsystem.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"
#include "UI/LimanHud.h"

ALimanGameMode::ALimanGameMode()
{
	HUDClass = ALimanHud::StaticClass();
}

void ALimanGameMode::StartPlay()
{
	Super::StartPlay();
	const UGameInstance* Game = GetGameInstance();
	EventHandle = Game->GetSubsystem<UGameEventSubsystem>()->Subscribe(FGameplayTag(),
		FOnLimanEvent::FDelegate::CreateWeakLambda(this, [this](const FLimanGameEvent& Event)
		{
			if (const TObjectPtr<USoundBase>* Sound = EventSounds.Find(Event.Tag))
			{
				UGameplayStatics::PlaySound2D(this, *Sound);
			}
		}));
	Game->GetSubsystem<UMusicDirectorSubsystem>()->Play();
	for (const UMissionDataAsset* Mission : Missions)
	{
		Game->GetSubsystem<UMissionSubsystem>()->StartMission(Mission);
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
