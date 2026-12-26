#include "Animals/RivalCat.h"

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatFightComponent.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanPlayerController.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"

#define LOCTEXT_NAMESPACE "Rival"

namespace LimanRival
{
	constexpr float LastWord = 1.5f; // seconds after a fight before he speaks
	constexpr float LastBlow = 0.8f; // seconds the winning blow is watched
	constexpr float Reach = 85.f;    // cm: further off, a pounce is only air
	constexpr float Blocked = 0.35f; // how much of a blow gets past an arched back
}

ARivalCat::ARivalCat()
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
	Pose->Tufts = FLinearColor(0.03f, 0.03f, 0.035f); // His is black.
	Interest = CreateDefaultSubobject<UCatInterestComponent>(TEXT("Interest"));
	Interest->Kind = ECatInterest::Rival;
	PrimaryActorTick.bCanEverTick = true;
}

void ARivalCat::BeginPlay()
{
	Super::BeginPlay();
	HomeYaw = GetActorRotation().Yaw;
	SwipeHandle = GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Subscribe(LimanTags::Cat_Action_Swipe,
		FOnLimanEvent::FDelegate::CreateUObject(this, &ARivalCat::HandleSwipe));
}

void ARivalCat::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameEventSubsystem* Events = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameEventSubsystem>() : nullptr)
	{
		if (Standoff.bOn || FinishIn > 0.f)
		{
			Tell(LimanTags::World_Event_Standoff_Over); // or the fight music plays on
		}
		Events->Unsubscribe(SwipeHandle);
	}
	Super::EndPlay(Reason);
}

FGameplayTag ARivalCat::GetPossibleEvent() const
{
	return bBeaten ? FGameplayTag() : LimanTags::World_Event_Standoff_Won;
}

const UMissionDataAsset* ARivalCat::FindMission() const
{
	const UGameInstance* Game = GetGameInstance();
	if (!Game)
	{
		return nullptr;
	}
	const UMissionSubsystem* Missions = Game->GetSubsystem<UMissionSubsystem>();
	const ULimanSaveGame& Save = Game->GetSubsystem<ULimanSaveSubsystem>()->Get();
	for (const UMissionDataAsset* Mission : Missions->GetMissions())
	{
		const FSavedMission Saved = Save.Missions.FindRef(Mission->MissionTag);
		if (Mission->GiverId == PersonId && ((Saved.bComplete && !Saved.bThanked) || Missions->CanStart(*Mission)
			|| Missions->GetStatus(Mission->MissionTag) == EMissionStatus::Active))
		{
			return Mission;
		}
	}
	return nullptr;
}

bool ARivalCat::HasNews() const
{
	const UMissionDataAsset* Mission = FindMission();
	return Mission && GetGameInstance()->GetSubsystem<UMissionSubsystem>()->GetStatus(Mission->MissionTag) != EMissionStatus::Active;
}

FTalk ARivalCat::WhatToSay() const
{
	const UMissionSubsystem* Missions = GetGameInstance()->GetSubsystem<UMissionSubsystem>();
	const UMissionDataAsset* Mission = FindMission();
	const bool bThanks = Mission && Missions->GetStatus(Mission->MissionTag) == EMissionStatus::Complete;
	FTalk Talk;
	Talk.Who = DisplayName;
	if (bThanks)
	{
		Talk.Lines = Mission->Thanks;
	}
	else
	{
		if (bGloat)
		{
			Talk.Lines.Add(LOCTEXT("Gloat", "Ha! Back so soon? Watch the paw this time."));
		}
		else if (!Mission)
		{
			Talk.Lines.Add(LOCTEXT("Again", "You again. I was not ready last time. Another go?"));
		}
		else
		{
			Talk.Lines = Missions->CanStart(*Mission) ? Mission->Offer : Mission->Reminder;
		}
		Talk.Yes = LOCTEXT("Fight", "Let's fight");
		Talk.No = LOCTEXT("NotNow", "Not now");
	}

	Talk.OnEnd = [Me = TWeakObjectPtr<ARivalCat>(const_cast<ARivalCat*>(this)), Mission = TWeakObjectPtr<const UMissionDataAsset>(Mission), bThanks](bool bYes)
	{
		if (!Me.IsValid())
		{
			return;
		}
		if (bThanks && Mission.IsValid())
		{
			ULimanSaveSubsystem* Saves = Me->GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>();
			Saves->Get().Missions.FindOrAdd(Mission->MissionTag).bThanked = true;
			Saves->Write();
		}
		else if (bYes)
		{
			UMissionSubsystem* All = Me->GetGameInstance()->GetSubsystem<UMissionSubsystem>();
			if (Mission.IsValid() && All->CanStart(*Mission))
			{
				All->StartMission(Mission.Get());
			}
			if (const TActorIterator<ACatCharacter> Who(Me->GetWorld()); Who)
			{
				Me->Challenge(**Who);
			}
		}
	};
	return Talk;
}

FText ARivalCat::GetPrompt() const
{
	return FText::Format(LOCTEXT("Talk", "Talk to {0}"), DisplayName);
}

void ARivalCat::Interact(AActor* By)
{
	const APawn* Pawn = Cast<APawn>(By);
	if (ALimanPlayerController* Player = Pawn ? Pawn->GetController<ALimanPlayerController>() : nullptr)
	{
		SpeakIn = 0.f;
		Say(Hiss);
		Player->Talk(WhatToSay(), this);
	}
}

void ARivalCat::Challenge(ACatCharacter& Who)
{
	Cat = &Who;
	bBeaten = false;
	FinishIn = 0.f;
	Who.GetFight()->Begin(*this);
	Standoff.Begin(!bTaught);
	Say(Yowl);
	Tell(LimanTags::World_Event_Standoff_Began);
}

void ARivalCat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Standoff.bOn)
	{
		const UCatFightComponent* Fight = Cat.IsValid() ? Cat->GetFight() : nullptr;
		if (!Fight || Fight->GetOpponent() != this)
		{
			Standoff.bOn = false; // It walked away.
			Tell(LimanTags::World_Event_Standoff_Over);
		}
		else
		{
			bool bStruck = false;
			const bool bArched = Cat->GetBehavior()->GetCurrentAction() == ECatAction::Arch;
			const float Apart = UCatInterestComponent::GroundDistance(GetActorLocation(), Cat->GetActorLocation());
			const FStandoff::EEnd End = Standoff.Advance(DeltaSeconds, bArched, Apart, &bStruck);
			if (bStruck)
			{
				Pose->Attack();
				Say(Hiss);
				if (Apart <= LimanRival::Reach)
				{
					Cat->GetPose()->Hurt(bArched ? LimanRival::Blocked : 1.f, UCatPoseComponent::TimeToContact());
				}
			}
			Settle(End);
		}
	}
	else if (FinishIn > 0.f)
	{
		if ((FinishIn -= DeltaSeconds) <= 0.f)
		{
			Finish();
		}
	}
	else
	{
		if (bBeaten && (Wait -= DeltaSeconds) <= 0.f)
		{
			bBeaten = false;
			Interest->RegisterComponent();
		}
		if (SpeakIn > 0.f && (SpeakIn -= DeltaSeconds) <= 0.f && Cat.IsValid())
		{
			if (ALimanPlayerController* Player = Cat->GetController<ALimanPlayerController>())
			{
				Player->Talk(WhatToSay(), this);
			}
		}
	}
	Show(DeltaSeconds);
}

void ARivalCat::HandleSwipe(const FLimanGameEvent& Event)
{
	if (Standoff.bOn && Cat.IsValid() && Event.Instigator.Get() == Cat.Get())
	{
		const float Mine = Standoff.Mine, His = Standoff.His;
		const FStandoff::EEnd End = Standoff.Swipe(UCatInterestComponent::GroundDistance(GetActorLocation(), Cat->GetActorLocation()));
		if (Standoff.His < His)
		{
			Pose->Hurt(1.f, UCatPoseComponent::TimeToContact());
			bTaught = true;
		}
		else if (Standoff.Mine < Mine) // He was ready for it, and gets there first.
		{
			Pose->Attack();
			Say(Hiss);
			Cat->GetPose()->Hurt(1.f, UCatPoseComponent::TimeToContact());
		}
		Settle(End);
	}
}

void ARivalCat::Settle(FStandoff::EEnd End)
{
	if (End == FStandoff::EEnd::None)
	{
		return;
	}
	bGloat = End == FStandoff::EEnd::Lost;
	FinishIn = LimanRival::LastBlow;
}

void ARivalCat::Finish()
{
	FinishIn = 0.f;
	Cat->GetFight()->End();
	Tell(LimanTags::World_Event_Standoff_Over);
	SpeakIn = LimanRival::LastWord;
	if (bGloat)
	{
		Say(Yowl);
		return;
	}
	bBeaten = true;
	Wait = BackAfter;
	Interest->UnregisterComponent(); // Nothing to hiss at.
	Tell(LimanTags::World_Event_Standoff_Won);
	if (!HasNews())
	{
		SpeakIn = 0.f; // Nothing to say about a rematch. He only lies there.
	}
}

void ARivalCat::Tell(const FGameplayTag& What)
{
	FLimanGameEvent Event;
	Event.Tag = What;
	Event.Instigator = Cat.Get();
	Event.Target = this;
	Event.Location = GetActorLocation();
	Event.Magnitude = 1.f;
	GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
}

void ARivalCat::Show(float DeltaSeconds)
{
	float Arch = 0.f, Flat = 0.f, Paw = 0.f, Rear = 0.f, Yaw = GetActorRotation().Yaw;
	const AActor* Watched = nullptr;
	const ACatCharacter* Near = Cat.Get();
	if (!Near)
	{
		const TActorIterator<ACatCharacter> It(GetWorld());
		Near = It ? *It : nullptr;
		Cat = const_cast<ACatCharacter*>(Near);
	}
	constexpr float Noticed = 700.f; // cm
	if (bBeaten)
	{
		Yaw = HomeYaw + 150.f;
	}
	else if ((Pose->IsAttacking() || FinishIn > 0.f) && Near)
	{
		Yaw = (Near->GetActorLocation() - GetActorLocation()).Rotation().Yaw; // The paw goes where he is looking.
		Arch = 0.3f; // Still up for it: no sitting down now.
		Watched = Near;
	}
	else if (Standoff.bOn && Near)
	{
		// Each beat can be told apart at a glance: back up, paw up, or swaying with its ears flat.
		Yaw = (Near->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
		switch (Standoff.Beat)
		{
		case FStandoff::EBeat::Lifting: Arch = 0.3f; Paw = 1.f; Rear = 0.7f; Watched = Near; break; // up on his hind legs
		case FStandoff::EBeat::Open: Flat = 0.8f; Yaw -= 35.f; break;
		default: Arch = 1.f; Watched = Near; break;
		}
	}
	else
	{
		Yaw = HomeYaw;
		if (Near && FVector::Dist(Near->GetActorLocation(), GetActorLocation()) < Noticed)
		{
			Watched = Near;
		}
	}
	Pose->Act(Arch, Flat, Paw, bBeaten && FinishIn <= 0.f, Rear);
	Pose->LookAt(const_cast<AActor*>(Watched));
	SetActorRotation(FRotator(0.f, FMath::FixedTurn(GetActorRotation().Yaw, Yaw, 360.f * DeltaSeconds), 0.f));
}

void ARivalCat::Say(USoundBase* Sound) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), ULimanSettings::Get().GetEffectsGain(), 0.8f); // A big cat, a deep voice.
	}
}

#undef LOCTEXT_NAMESPACE
