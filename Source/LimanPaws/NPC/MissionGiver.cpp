#include "NPC/MissionGiver.h"

#include "Cat/CatCharacter.h"
#include "Cat/CatPoseComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/LimanPlayerController.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Core/LimanSettings.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"

#define LOCTEXT_NAMESPACE "Giver"

static const AActor* FindCat(const AActor& Near, float Range)
{
	for (TActorIterator<ACatCharacter> It(Near.GetWorld()); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), Near.GetActorLocation()) < Range)
		{
			return *It;
		}
	}
	return nullptr;
}

AMissionGiver::AMissionGiver()
{
	constexpr float Radius = 14.f, HalfHeight = 18.f; // cm
	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(Radius, HalfHeight);
	Capsule->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	RootComponent = Capsule;
	Pose = CreateDefaultSubobject<UCatPoseComponent>(TEXT("Pose"));
	Pose->SetupAttachment(Capsule);
	Pose->SetRelativeLocation(FVector(0.f, 0.f, -HalfHeight));
	Pose->bSits = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
}

void AMissionGiver::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	constexpr float NoticeRange = 700.f; // cm
	Pose->LookAt(FindCat(*this, NoticeRange));
}

const UMissionDataAsset* AMissionGiver::GetNextOffer() const
{
	const UMissionSubsystem* Missions = GetGameInstance()->GetSubsystem<UMissionSubsystem>();
	TArray<const UMissionDataAsset*> Open;
	for (const UMissionDataAsset* Mission : Missions->GetMissions())
	{
		if (Mission->GiverId.IsNone() && Missions->CanStart(*Mission))
		{
			Open.Add(Mission);
		}
	}
	return Open.IsEmpty() ? nullptr : Open[(Open.IndexOfByKey(TurnedDown.Get()) + 1) % Open.Num()];
}

bool AMissionGiver::HasNews() const
{
	const UGameInstance* Game = GetGameInstance();
	if (!Game)
	{
		return false;
	}
	const ULimanSaveGame& Save = Game->GetSubsystem<ULimanSaveSubsystem>()->Get();
	return GetNextOffer() || Game->GetSubsystem<UMissionSubsystem>()->GetMissions().ContainsByPredicate([&Save](const UMissionDataAsset* Mission)
	{
		const FSavedMission Saved = Save.Missions.FindRef(Mission->MissionTag);
		return Mission->GiverId.IsNone() && Saved.bComplete && !Saved.bThanked;
	});
}

FTalk AMissionGiver::WhatToSay() const
{
	const UMissionSubsystem* Missions = GetGameInstance()->GetSubsystem<UMissionSubsystem>();
	const ULimanSaveGame& Save = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Get();
	FTalk Talk;
	Talk.Who = DisplayName;
	if (!Save.MetPeople.Contains(PersonId))
	{
		Talk.Lines = Greeting;
	}
	TArray<FGameplayTag> Thanked;
	for (const UMissionDataAsset* Mission : Missions->GetMissions())
	{
		const FSavedMission Saved = Save.Missions.FindRef(Mission->MissionTag);
		if (Mission->GiverId.IsNone() && Saved.bComplete && !Saved.bThanked)
		{
			Talk.Lines.Append(Mission->Thanks);
			Thanked.Add(Mission->MissionTag);
		}
	}
	const UMissionDataAsset* Offer = GetNextOffer();
	if (Offer)
	{
		Talk.Lines.Append(Offer->Offer);
		Talk.Yes = LOCTEXT("Yes", "I'll do it");
		Talk.No = LOCTEXT("No", "Not now");
	}
	else if (Talk.Lines.IsEmpty())
	{
		for (const UMissionDataAsset* Mission : Missions->GetMissions())
		{
			if (Mission->GiverId.IsNone() && Missions->GetStatus(Mission->MissionTag) == EMissionStatus::Active)
			{
				Talk.Lines.Append(Mission->Reminder);
			}
		}
		if (Talk.Lines.IsEmpty())
		{
			Talk.Lines = Resting;
		}
	}

	Talk.OnEnd = [Me = TWeakObjectPtr<const AMissionGiver>(this), Offer = TWeakObjectPtr<const UMissionDataAsset>(Offer), Thanked](bool bYes)
	{
		if (!Me.IsValid())
		{
			return;
		}
		ULimanSaveSubsystem* Saves = Me->GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>();
		Saves->Get().MetPeople.Add(Me->PersonId);
		for (const FGameplayTag& Mission : Thanked)
		{
			Saves->Get().Missions.FindOrAdd(Mission).bThanked = true;
		}
		Me->TurnedDown = bYes ? nullptr : Offer;
		if (bYes && Offer.IsValid())
		{
			Me->GetGameInstance()->GetSubsystem<UMissionSubsystem>()->StartMission(Offer.Get());
		}
		Saves->Write();
	};
	return Talk;
}

FText AMissionGiver::GetPrompt() const
{
	return FText::Format(LOCTEXT("Talk", "Talk to {0}"), DisplayName);
}

void AMissionGiver::Interact(AActor* By)
{
	const APawn* Pawn = Cast<APawn>(By);
	if (ALimanPlayerController* Player = Pawn ? Pawn->GetController<ALimanPlayerController>() : nullptr)
	{
		if (Voice)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Voice, GetActorLocation(), ULimanSettings::Get().GetEffectsGain());
		}
		Player->Talk(WhatToSay(), this);
	}
}

#undef LOCTEXT_NAMESPACE
