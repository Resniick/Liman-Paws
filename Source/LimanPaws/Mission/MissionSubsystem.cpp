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
	ULimanSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>();
	const FSavedMission* Begun = Saves->Get().Missions.Find(Tag);
	if (GetStatus(Tag) != EMissionStatus::NotStarted || (!Begun && !CanStart(*Mission)))
	{
		return false;
	}

	Known.AddUnique(Mission);
	FActiveMission& Started = Active.Add(Tag);
	Started.Data = Mission;
	for (const UMissionObjectiveBase* Objective : Mission->Objectives)
	{
		Started.Objectives.Add(DuplicateObject<UMissionObjectiveBase>(Objective, this));
	}

	// The mission may have been shortened since it was saved.
	Started.ObjectiveIndex = Begun ? FMath::Clamp(Begun->ObjectiveIndex, 0, Started.Objectives.Num() - 1) : 0;
	UMissionObjectiveBase* Current = Started.Objectives[Started.ObjectiveIndex];
	Current->Begin();
	Current->RestoreProgress(Begun ? Begun->Progress : 0);
	const bool bNew = !Begun;
	const bool bFinished = Advance(Started); // What it asks for may already have been done.
	if (bNew || !Focused.IsValid())
	{
		Focused = Tag;
	}
	if (bFinished)
	{
		Active.Remove(Tag);
	}
	Refocus();
	if (bNew || bFinished)
	{
		Saves->Write();
	}
	OnMissionChanged.Broadcast(Tag, EMissionStatus::Active);
	if (bFinished)
	{
		OnMissionChanged.Broadcast(Tag, EMissionStatus::Complete);
	}
	return true;
}

void UMissionSubsystem::SetMissions(TConstArrayView<TObjectPtr<UMissionDataAsset>> All)
{
	Known.Reset();
	for (UMissionDataAsset* Mission : All)
	{
		if (Mission)
		{
			Known.Add(Mission);
		}
	}
	const ULimanSaveGame& Save = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Get();
	for (const UMissionDataAsset* Mission : TArray<TObjectPtr<const UMissionDataAsset>>(Known))
	{
		if (Save.Missions.Contains(Mission->MissionTag))
		{
			StartMission(Mission); // Does nothing if it is finished.
		}
	}
}

bool UMissionSubsystem::CanStart(const UMissionDataAsset& Mission) const
{
	if (GetStatus(Mission.MissionTag) != EMissionStatus::NotStarted)
	{
		return false;
	}
	for (const FGameplayTag& Needed : Mission.PrerequisiteTags)
	{
		if (GetStatus(Needed) != EMissionStatus::Complete)
		{
			return false;
		}
	}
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

bool UMissionSubsystem::Follow(FGameplayTag Mission)
{
	if (!Active.Contains(Mission))
	{
		return false;
	}
	ULimanSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>();
	Saves->Get().FollowedMission = Mission;
	Saves->Write();
	Refocus();
	return true;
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

		const bool bFinished = Advance(Mission);
		Focused = It.Key();
		Changes.Emplace(It.Key(), bFinished ? EMissionStatus::Complete : EMissionStatus::Active);
		if (bFinished)
		{
			It.RemoveCurrent();
		}
	}

	Refocus();
	if (!Changes.IsEmpty())
	{
		GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Write();
	}
	for (const TPair<FGameplayTag, EMissionStatus>& Change : Changes)
	{
		OnMissionChanged.Broadcast(Change.Key, Change.Value);
	}
}

bool UMissionSubsystem::Advance(FActiveMission& Mission) const
{
	while (Mission.Objectives[Mission.ObjectiveIndex]->IsComplete() && Mission.ObjectiveIndex < Mission.Objectives.Num() - 1)
	{
		Mission.Objectives[++Mission.ObjectiveIndex]->Begin();
	}
	const bool bFinished = Mission.Objectives[Mission.ObjectiveIndex]->IsComplete();
	SaveMission(Mission, bFinished);
	return bFinished;
}

void UMissionSubsystem::Refocus()
{
	const FGameplayTag Followed = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Get().FollowedMission;
	if (Active.Contains(Followed))
	{
		Focused = Followed;
	}
	else if (!Active.Contains(Focused))
	{
		const auto Next = Active.CreateConstIterator();
		Focused = Next ? Next.Key() : FGameplayTag();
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
