#include "Mission/MissionSubsystem.h"

#include "Core/GameEventSubsystem.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "LimanPaws.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionObjective.h"

void UMissionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UGameEventSubsystem* Events = Collection.InitializeDependency<UGameEventSubsystem>();
	ULimanSaveSubsystem* Saves = Collection.InitializeDependency<ULimanSaveSubsystem>();
	EventHandle = Events->Subscribe(FGameplayTag(), FOnLimanEvent::FDelegate::CreateUObject(this, &UMissionSubsystem::HandleEvent));
	SaveHandle = Saves->OnSaveReplaced.AddUObject(this, &UMissionSubsystem::HandleSaveReplaced);
}

void UMissionSubsystem::Deinitialize()
{
	if (UGameEventSubsystem* Events = GetGameInstance()->GetSubsystem<UGameEventSubsystem>())
	{
		Events->Unsubscribe(EventHandle);
	}
	if (ULimanSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>())
	{
		Saves->OnSaveReplaced.Remove(SaveHandle);
	}
	Super::Deinitialize();
}

bool UMissionSubsystem::StartMission(const UMissionDataAsset* Mission)
{
	if (!Mission || !Mission->MissionTag.IsValid() || Mission->Objectives.IsEmpty() || Mission->Objectives.Contains(nullptr))
	{
		UE_LOG(LogLimanPaws, Warning, TEXT("Mission %s cannot be started: it needs a tag and at least one step, with no step left empty."),
			*GetNameSafe(Mission));
		return false;
	}

	const FGameplayTag Tag = Mission->MissionTag;
	if (GetStatus(Tag) != EMissionStatus::NotStarted)
	{
		return false;
	}
	for (const FGameplayTag& Needed : Mission->PrerequisiteTags)
	{
		if (GetStatus(Needed) != EMissionStatus::Complete)
		{
			return false;
		}
	}

	FActiveMission& Started = Active.Add(Tag);
	Started.Data = Mission;
	for (const UMissionObjectiveBase* Objective : Mission->Objectives)
	{
		Started.Objectives.Add(DuplicateObject<UMissionObjectiveBase>(Objective, this));
	}

	const ULimanSaveGame& Save = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Get();
	const FSavedMission Saved = Save.Missions.FindRef(Tag);
	// The mission may have been shortened since it was saved.
	Started.ObjectiveIndex = FMath::Clamp(Saved.ObjectiveIndex, 0, Started.Objectives.Num() - 1);
	UMissionObjectiveBase* Current = Started.Objectives[Started.ObjectiveIndex];
	Current->Begin();
	Current->RestoreProgress(Saved.Progress);

	if (!Focused.IsValid())
	{
		Focused = Tag;
	}
	OnMissionChanged.Broadcast(Tag, EMissionStatus::Active);
	return true;
}

EMissionStatus UMissionSubsystem::GetStatus(FGameplayTag Mission) const
{
	if (Active.Contains(Mission))
	{
		return EMissionStatus::Active;
	}
	const ULimanSaveGame& Save = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Get();
	const FSavedMission* Saved = Save.Missions.Find(Mission);
	return Saved && Saved->bComplete ? EMissionStatus::Complete : EMissionStatus::NotStarted;
}

const UMissionObjectiveBase* UMissionSubsystem::GetCurrentObjective(FGameplayTag Mission) const
{
	const FActiveMission* Found = Active.Find(Mission);
	return Found ? Found->Objectives[Found->ObjectiveIndex] : nullptr;
}

const UMissionDataAsset* UMissionSubsystem::GetActiveData(FGameplayTag Mission) const
{
	const FActiveMission* Found = Active.Find(Mission);
	return Found ? Found->Data : nullptr;
}

void UMissionSubsystem::HandleEvent(const FLimanGameEvent& Event)
{
	// Reacting to a change can start another mission, so changes are announced after every mission has been updated.
	TArray<TPair<FGameplayTag, EMissionStatus>> Changes;
	for (auto It = Active.CreateIterator(); It; ++It)
	{
		FActiveMission& Mission = It.Value();
		UMissionObjectiveBase* Objective = Mission.Objectives[Mission.ObjectiveIndex];
		const int32 Before = Objective->GetProgress();
		Objective->HandleEvent(Event);
		if (Objective->GetProgress() == Before && !Objective->IsComplete())
		{
			continue;
		}

		const bool bFinished = Objective->IsComplete() && Mission.ObjectiveIndex == Mission.Objectives.Num() - 1;
		if (Objective->IsComplete() && !bFinished)
		{
			Mission.Objectives[++Mission.ObjectiveIndex]->Begin();
		}
		SaveMission(Mission, bFinished);
		Focused = It.Key();
		Changes.Emplace(It.Key(), bFinished ? EMissionStatus::Complete : EMissionStatus::Active);
		if (bFinished)
		{
			It.RemoveCurrent();
		}
	}

	if (!Active.Contains(Focused))
	{
		const auto Next = Active.CreateConstIterator();
		Focused = Next ? Next.Key() : FGameplayTag();
	}
	if (!Changes.IsEmpty())
	{
		GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Write();
	}
	for (const TPair<FGameplayTag, EMissionStatus>& Change : Changes)
	{
		OnMissionChanged.Broadcast(Change.Key, Change.Value);
	}
}

void UMissionSubsystem::HandleSaveReplaced()
{
	Active.Reset();
	Focused = FGameplayTag();
}

void UMissionSubsystem::SaveMission(const FActiveMission& Mission, bool bComplete) const
{
	ULimanSaveGame& Save = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Get();
	FSavedMission& Saved = Save.Missions.FindOrAdd(Mission.Data->MissionTag);
	Saved.ObjectiveIndex = Mission.ObjectiveIndex;
	Saved.Progress = Mission.Objectives[Mission.ObjectiveIndex]->GetProgress();
	Saved.bComplete = bComplete;
	if (bComplete)
	{
		for (const FGameplayTag& Reward : Mission.Data->RewardTags)
		{
			Save.Missions.FindOrAdd(Reward).bComplete = true;
		}
	}
}
