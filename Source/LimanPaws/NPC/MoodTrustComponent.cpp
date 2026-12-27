#include "NPC/MoodTrustComponent.h"

#include "Cat/CatInterestComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

UMoodTrustComponent::UMoodTrustComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UMoodTrustComponent::BeginPlay()
{
	Super::BeginPlay();
	const UGameInstance* Game = GetWorld()->GetGameInstance();
	CatHandle = Game->GetSubsystem<UGameEventSubsystem>()->Subscribe(
		LimanTags::Cat_Action, FOnLimanEvent::FDelegate::CreateUObject(this, &UMoodTrustComponent::HandleCatEvent));
	SaveHandle = Game->GetSubsystem<ULimanSaveSubsystem>()->OnSaveReplaced.AddUObject(this, &UMoodTrustComponent::HandleSaveReplaced);
	HandleSaveReplaced();
}

void UMoodTrustComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (const UGameInstance* Game = GetWorld()->GetGameInstance())
	{
		if (UGameEventSubsystem* Events = Game->GetSubsystem<UGameEventSubsystem>())
		{
			Events->Unsubscribe(CatHandle);
		}
		if (ULimanSaveSubsystem* Save = Game->GetSubsystem<ULimanSaveSubsystem>())
		{
			Save->OnSaveReplaced.Remove(SaveHandle);
		}
	}
	Super::EndPlay(Reason);
}

void UMoodTrustComponent::HandleCatEvent(const FLimanGameEvent& Event)
{
	const bool bRub = Event.Tag == LimanTags::Cat_Action_Purr;
	if (bBusy || (bRub && Event.Target != GetOwner())
		|| UCatInterestComponent::GroundDistance(Event.Location, GetOwner()->GetActorLocation()) > NoticeRange)
	{
		return;
	}

	Cat = Event.Instigator;
	Affection = FMath::Clamp(Affection + ScoreAffection({ Event.Tag, Mood, Event.Magnitude }), 0.f, FullAffection);

	if (Event.Tag == LimanTags::Cat_Action_Meow_Yowl || Event.Tag == LimanTags::Cat_Action_Meow_Hiss)
	{
		SetMood(EHumanMood::Annoyed, AnnoyedSeconds);
	}
	else if (Event.Tag == LimanTags::Cat_Action_Meow_Chirp && (Mood == EHumanMood::Neutral || Mood == EHumanMood::Curious))
	{
		SetMood(EHumanMood::Curious, CuriousSeconds);
	}
	else if (Mood == EHumanMood::Annoyed && (Event.Tag == LimanTags::Cat_Action_Groom || Event.Tag == LimanTags::Cat_Action_Loaf))
	{
		MoodLeft -= Event.Magnitude; // On top of the time that passes anyway, so it takes half as long.
	}
	else if (bRub && Mood == EHumanMood::Curious)
	{
		MoodLeft = CuriousSeconds;
		if (Affection >= FullAffection)
		{
			GivePet();
		}
	}
}

void UMoodTrustComponent::GivePet()
{
	Affection = 0.f;
	UntilNextPet = SecondsBetweenPets;
	SetMood(EHumanMood::Charmed, SecondsBetweenPets);
	OnPet.Broadcast();
	Announce(LimanTags::World_Event_Pet);
}

void UMoodTrustComponent::AcceptTrinket(AActor* From)
{
	ULimanSaveSubsystem* Save = GetWorld()->GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>();
	if (!WantsTrinket() || Save->Get().TrinketsHeld <= 0)
	{
		return;
	}
	--Save->Get().TrinketsHeld;
	Save->Get().GiftedPeople.Add(GetSaveName());
	Save->Write();

	Cat = From;
	bWonOver = true;
	SetMood(EHumanMood::Curious, CuriousSeconds);
	Announce(LimanTags::World_Event_Trinket_Given);
}

void UMoodTrustComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UntilNextPet = FMath::Max(UntilNextPet - DeltaTime, 0.f);
	if (Mood == EHumanMood::Neutral || Mood == EHumanMood::Wary)
	{
		return;
	}
	MoodLeft -= DeltaTime;
	if (MoodLeft <= 0.f)
	{
		ReturnToRest();
	}
}

void UMoodTrustComponent::SetMood(EHumanMood NewMood, float Seconds)
{
	Mood = NewMood;
	MoodLeft = Seconds;
}

void UMoodTrustComponent::ReturnToRest()
{
	if (WantsTrinket())
	{
		SetMood(EHumanMood::Wary, 0.f);
	}
	else if (UntilNextPet > 0.f)
	{
		SetMood(EHumanMood::Charmed, UntilNextPet);
	}
	else
	{
		SetMood(EHumanMood::Neutral, 0.f);
	}
}

void UMoodTrustComponent::HandleSaveReplaced()
{
	bWonOver = GetWorld()->GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Get().GiftedPeople.Contains(GetSaveName());
	Affection = 0.f;
	UntilNextPet = 0.f;
	ReturnToRest();
}

void UMoodTrustComponent::Announce(const FGameplayTag& What) const
{
	FLimanGameEvent Event;
	Event.Tag = What;
	Event.Instigator = GetOwner();
	Event.Target = Cat.Get();
	Event.Location = GetOwner()->GetActorLocation();
	Event.Magnitude = 1.f;
	GetWorld()->GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
}

FName UMoodTrustComponent::GetSaveName() const
{
	return PersonId.IsNone() ? GetOwner()->GetFName() : PersonId;
}
