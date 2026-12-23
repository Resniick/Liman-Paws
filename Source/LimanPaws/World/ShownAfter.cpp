#include "World/ShownAfter.h"

#include "Core/LimanSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Mission/MissionSubsystem.h"

void AShownAfter::BeginPlay()
{
	Super::BeginPlay();
	MissionHandle = GetGameInstance()->GetSubsystem<UMissionSubsystem>()->OnMissionChanged.AddWeakLambda(this, [this](FGameplayTag, EMissionStatus) { Refresh(); });
	SaveHandle = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->OnSaveReplaced.AddUObject(this, &AShownAfter::Refresh);
	Refresh();
}

void AShownAfter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (const UGameInstance* Game = GetGameInstance())
	{
		if (UMissionSubsystem* All = Game->GetSubsystem<UMissionSubsystem>())
		{
			All->OnMissionChanged.Remove(MissionHandle);
		}
		if (ULimanSaveSubsystem* Saves = Game->GetSubsystem<ULimanSaveSubsystem>())
		{
			Saves->OnSaveReplaced.Remove(SaveHandle);
		}
	}
	Super::EndPlay(Reason);
}

void AShownAfter::Refresh()
{
	const UMissionSubsystem* All = GetGameInstance()->GetSubsystem<UMissionSubsystem>();
	bool bDone = true;
	for (const FGameplayTag& Mission : Missions)
	{
		bDone &= All->GetStatus(Mission) == EMissionStatus::Complete;
	}
	SetActorHiddenInGame(!bDone);
	SetActorEnableCollision(bDone);
}
