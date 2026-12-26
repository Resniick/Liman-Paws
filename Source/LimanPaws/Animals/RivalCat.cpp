#include "Animals/RivalCat.h"

#include "Cat/CatCharacter.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

namespace LimanRival
{
	constexpr float Challenged = 250.f; // cm: an arched back or a hiss this close is taken up
	constexpr float TooClose = 140.f;   // cm: and this close he starts it himself
	constexpr float GroomsBeyond = 200.f; // cm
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
	Interest = CreateDefaultSubobject<UCatInterestComponent>(TEXT("Interest"));
	Interest->Kind = ECatInterest::Rival;
	PrimaryActorTick.bCanEverTick = true;
}

void ARivalCat::BeginPlay()
{
	Super::BeginPlay();
	HomeYaw = GetActorRotation().Yaw;
	CatHandle = GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Subscribe(LimanTags::Cat_Action,
		FOnLimanEvent::FDelegate::CreateUObject(this, &ARivalCat::HandleCat));
}

void ARivalCat::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Standoff.bOn && GetGameInstance())
	{
		Tell(LimanTags::World_Event_Standoff_Over); // or the fight music plays on
	}
	if (UGameEventSubsystem* Events = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameEventSubsystem>() : nullptr)
	{
		Events->Unsubscribe(CatHandle);
	}
	Super::EndPlay(Reason);
}

FGameplayTag ARivalCat::GetPossibleEvent() const
{
	return bBeaten ? FGameplayTag() : LimanTags::World_Event_Standoff_Won;
}

void ARivalCat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Cat.IsValid())
	{
		TActorIterator<ACatCharacter> It(GetWorld());
		if (!It)
		{
			return;
		}
		Cat = *It;
	}
	const float Distance = UCatInterestComponent::GroundDistance(GetActorLocation(), Cat->GetActorLocation());
	Arched -= DeltaSeconds;
	if (bBeaten)
	{
		Wait -= DeltaSeconds;
		if (Wait <= 0.f && Distance >= BackDistance)
		{
			bBeaten = false;
			Interest->RegisterComponent();
			SetActorRotation(FRotator(0.f, HomeYaw, 0.f));
		}
	}
	else if (!Standoff.bOn && Standoff.IsReady() && Distance <= LimanRival::TooClose)
	{
		Challenge();
	}
	else
	{
		bool bStruck = false;
		const FStandoff::EEnd End = Standoff.Advance(DeltaSeconds, Arched > 0.f, Distance, &bStruck);
		if (bStruck)
		{
			Pose->Strike();
			Say(Hiss);
		}
		Settle(End);
	}
	Show(DeltaSeconds);
}

void ARivalCat::HandleCat(const FLimanGameEvent& Event)
{
	const AActor* Who = Event.Instigator.Get();
	if (bBeaten || !Who)
	{
		return;
	}
	const float Distance = UCatInterestComponent::GroundDistance(GetActorLocation(), Who->GetActorLocation());
	const bool bArch = Event.Tag.MatchesTag(LimanTags::Cat_Action_Arch);
	const bool bHiss = Event.Tag.MatchesTag(LimanTags::Cat_Action_Meow_Hiss);
	if ((bArch || bHiss) && !Standoff.bOn && Standoff.IsReady() && Distance <= LimanRival::Challenged)
	{
		Challenge();
	}
	else if (bHiss && Distance <= LimanRival::Challenged)
	{
		Settle(Standoff.Hiss());
	}
	else if (Event.Tag.MatchesTag(LimanTags::Cat_Action_Swipe) && IsFacedBy(*Who))
	{
		Settle(Standoff.Swipe(Distance));
	}
	else if (Event.Tag.MatchesTag(LimanTags::Cat_Action_Groom) && Distance > LimanRival::GroomsBeyond)
	{
		Standoff.Groom(Event.Magnitude);
	}
	if (bArch && IsFacedBy(*Who))
	{
		Arched = 0.1f; // Told every frame while it lasts.
	}
}

void ARivalCat::Challenge()
{
	Standoff.Begin();
	Say(Yowl);
	Tell(LimanTags::World_Event_Standoff_Began);
}

void ARivalCat::Settle(FStandoff::EEnd End)
{
	if (End == FStandoff::EEnd::None)
	{
		return;
	}
	Tell(LimanTags::World_Event_Standoff_Over);
	if (End == FStandoff::EEnd::Lost)
	{
		Say(Yowl);
	}
	if (End != FStandoff::EEnd::Won)
	{
		return;
	}
	bBeaten = true;
	Wait = BackAfter;
	Interest->UnregisterComponent(); // Nothing to hiss at.
	Tell(LimanTags::World_Event_Standoff_Won);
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
	float Arch = 0.f, Flat = 0.f, Paw = 0.f, Yaw = GetActorRotation().Yaw;
	if (bBeaten)
	{
		Yaw = HomeYaw + 150.f;
	}
	else if (Standoff.bOn && Cat.IsValid())
	{
		// Each beat can be told apart from across the square: back up, paw up, or swaying with its ears flat.
		Yaw = (Cat->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
		switch (Standoff.Beat)
		{
		case FStandoff::EBeat::Lifting: Arch = 0.8f; Paw = 0.7f; break;
		case FStandoff::EBeat::Open: Flat = 0.7f; Yaw -= 45.f; break;
		default: Arch = 1.f; Yaw += 65.f; break; // side on, to look big
		}
	}
	Pose->Act(Arch, Flat, Paw, bBeaten);
	Pose->LookAt(!bBeaten && Cat.IsValid() && Standoff.Beat != FStandoff::EBeat::Open ? Cat.Get() : nullptr);
	SetActorRotation(FRotator(0.f, FMath::FixedTurn(GetActorRotation().Yaw, Yaw, 360.f * DeltaSeconds), 0.f));
}

void ARivalCat::Say(USoundBase* Sound) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), ULimanSettings::Get().GetEffectsGain(), 0.8f); // A big cat, a deep voice.
	}
}

bool ARivalCat::IsFacedBy(const AActor& Who) const
{
	return FVector::DotProduct(Who.GetActorForwardVector(), (GetActorLocation() - Who.GetActorLocation()).GetSafeNormal2D()) > 0.5f;
}
