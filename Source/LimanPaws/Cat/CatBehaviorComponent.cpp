#include "Cat/CatBehaviorComponent.h"

#include "Cat/CatFightComponent.h"

#include "Cat/CatClimbComponent.h"
#include "Cat/CatInterestComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace LimanBehavior
{
	constexpr float RivalRange = 600.f; // cm
	constexpr float FoodRange = 400.f;  // cm

	constexpr float SwipeAhead = 30.f;  // cm in front of the cat
	constexpr float SwipeRadius = 28.f; // cm
	constexpr float SwipeSpeed = 250.f; // cm/s given to whatever is hit
	constexpr float SwipeTurns = 100.f; // cm: a paw finds a rival this close, whichever way the cat stands
	constexpr float ArchTurns = 300.f;  // cm

	FGameplayTag TagFor(ECatAction Action)
	{
		switch (Action)
		{
		case ECatAction::Purr: return LimanTags::Cat_Action_Purr;
		case ECatAction::Groom: return LimanTags::Cat_Action_Groom;
		case ECatAction::Loaf: return LimanTags::Cat_Action_Loaf;
		case ECatAction::Swipe: return LimanTags::Cat_Action_Swipe;
		case ECatAction::Meow: return LimanTags::Cat_Action_Meow;
		case ECatAction::Arch: return LimanTags::Cat_Action_Arch;
		default: return FGameplayTag();
		}
	}
}

UCatBehaviorComponent::UCatBehaviorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCatBehaviorComponent::BeginPlay()
{
	Super::BeginPlay();
	if (FSlateApplication::IsInitialized())
	{
		ActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(
			this, &UCatBehaviorComponent::HandleWindowActivation);
	}
}

void UCatBehaviorComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle);
	}
	Super::EndPlay(Reason);
}

bool UCatBehaviorComponent::RequestAction(ECatAction Action)
{
	const UCatFightComponent* Fight = GetOwner()->FindComponentByClass<UCatFightComponent>();
	if (Fight && Fight->IsFighting() && Action != ECatAction::Swipe && Action != ECatAction::Arch)
	{
		return false;
	}
	if (Action == Current && Current != ECatAction::None)
	{
		return true;
	}

	switch (Action)
	{
	case ECatAction::Meow:
		if (MeowWait > 0.f)
		{
			return false;
		}
		Meow();
		return true;

	case ECatAction::Swipe:
		if (SwipeWait > 0.f)
		{
			return false;
		}
		StopAction();
		Swipe();
		return true;

	case ECatAction::Purr:
		if (AActor* Person = FindPurrTarget())
		{
			StopAction();
			Current = ECatAction::Purr;
			Target = Person;
			return true;
		}
		return false;

	case ECatAction::Groom:
		if (IsMovingByChoice())
		{
			return false;
		}
		StopAction();
		Current = ECatAction::Groom;
		return true;

	case ECatAction::Arch:
		if (IsMovingByChoice())
		{
			return false;
		}
		StopAction();
		Current = ECatAction::Arch;
		FaceRival(LimanBehavior::ArchTurns);
		return true;

	default:
		return false; // Loafing cannot be asked for. It is a cat.
	}
}

void UCatBehaviorComponent::StopAction()
{
	if (Current == ECatAction::None)
	{
		return;
	}
	const FGameplayTag Stopped = LimanBehavior::TagFor(Current);
	AActor* StoppedTarget = Target.Get();
	Current = ECatAction::None;
	Target = nullptr;
	bAtTarget = false;
	StillFor = 0.f;
	OnActionStopped.Broadcast(Stopped, StoppedTarget);
}

AActor* UCatBehaviorComponent::FindPurrTarget() const
{
	return IsClimbing() ? nullptr : UCatInterestComponent::FindNearest(GetWorld(), ECatInterest::Person, GetOwner()->GetActorLocation(), PurrReach);
}

FGameplayTag UCatBehaviorComponent::ResolveMeow(const FMeowContext& Context)
{
	if (Context.NearestRival <= LimanBehavior::RivalRange)
	{
		return LimanTags::Cat_Action_Meow_Hiss;
	}
	return Context.NearestFood <= LimanBehavior::FoodRange ? LimanTags::Cat_Action_Meow_Yowl : LimanTags::Cat_Action_Meow_Chirp;
}

void UCatBehaviorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	MeowWait -= DeltaTime;
	SwipeWait -= DeltaTime;

	switch (Current)
	{
	case ECatAction::Purr:
	{
		AActor* Person = Target.Get();
		const FVector Here = GetOwner()->GetActorLocation();
		if (!Person || UCatInterestComponent::GroundDistance(Here, Person->GetActorLocation()) > PurrGiveUpDistance)
		{
			StopAction();
			break;
		}
		OnPurr.Broadcast(LimanTags::Cat_Action_Purr, Person);
		if (bAtTarget)
		{
			Announce(LimanTags::Cat_Action_Purr, Person, DeltaTime);
		}
		break;
	}

	case ECatAction::Groom:
	case ECatAction::Loaf:
	case ECatAction::Arch:
		if (IsMovingByChoice())
		{
			StopAction();
			break;
		}
		Announce(LimanBehavior::TagFor(Current), nullptr, DeltaTime);
		break;

	default:
		StillFor = IsMovingByChoice() ? 0.f : StillFor + DeltaTime;
		if (StillFor >= (bComfortable ? LoafAfterInComfort : LoafAfter))
		{
			Current = ECatAction::Loaf;
		}
		break;
	}
}

void UCatBehaviorComponent::Meow()
{
	MeowWait = MeowCooldown;
	StillFor = 0.f;

	const FVector Here = GetOwner()->GetActorLocation();
	AActor* Rival = UCatInterestComponent::FindNearest(GetWorld(), ECatInterest::Rival, Here, LimanBehavior::RivalRange);
	AActor* Food = UCatInterestComponent::FindNearest(GetWorld(), ECatInterest::Food, Here, LimanBehavior::FoodRange);
	FMeowContext Context;
	if (Rival)
	{
		Context.NearestRival = UCatInterestComponent::GroundDistance(Here, Rival->GetActorLocation());
	}
	if (Food)
	{
		Context.NearestFood = UCatInterestComponent::GroundDistance(Here, Food->GetActorLocation());
	}

	const FGameplayTag Kind = ResolveMeow(Context);
	const bool bHiss = Kind == LimanTags::Cat_Action_Meow_Hiss;
	AActor* At = bHiss ? Rival : Kind == LimanTags::Cat_Action_Meow_Yowl ? Food : nullptr;
	(bHiss ? OnHiss : OnMeow).Broadcast(Kind, At);
	Announce(Kind, At, 1.f);
}

void UCatBehaviorComponent::Swipe()
{
	SwipeWait = SwipeCooldown;
	StillFor = 0.f;
	FaceRival(LimanBehavior::SwipeTurns);

	const FVector Forward = GetOwner()->GetActorForwardVector();
	TArray<FOverlapResult> Hits;
	FCollisionQueryParams Ignore;
	Ignore.AddIgnoredActor(GetOwner());
	GetWorld()->OverlapMultiByObjectType(Hits, GetOwner()->GetActorLocation() + Forward * LimanBehavior::SwipeAhead, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllDynamicObjects), FCollisionShape::MakeSphere(LimanBehavior::SwipeRadius), Ignore);

	AActor* FirstHit = nullptr;
	for (const FOverlapResult& Hit : Hits)
	{
		UPrimitiveComponent* Thing = Hit.GetComponent();
		if (Thing && Thing->IsSimulatingPhysics())
		{
			const FVector Away = (Forward + FVector::UpVector * 0.4f).GetSafeNormal();
			Thing->AddImpulse(Away * LimanBehavior::SwipeSpeed, NAME_None, /*bVelChange*/ true);
		}
		if (!FirstHit)
		{
			FirstHit = Hit.GetActor();
		}
	}
	OnSwipe.Broadcast(LimanTags::Cat_Action_Swipe, FirstHit);
	Announce(LimanTags::Cat_Action_Swipe, FirstHit, 1.f);
}

void UCatBehaviorComponent::FaceRival(float Reach) const
{
	const FVector Here = GetOwner()->GetActorLocation();
	if (const AActor* Rival = UCatInterestComponent::FindNearest(GetWorld(), ECatInterest::Rival, Here, Reach))
	{
		GetOwner()->SetActorRotation(FRotator(0.f, (Rival->GetActorLocation() - Here).Rotation().Yaw, 0.f));
	}
}

void UCatBehaviorComponent::Announce(FGameplayTag Action, AActor* OnActor, float Magnitude) const
{
	const UGameInstance* Game = GetWorld()->GetGameInstance();
	if (UGameEventSubsystem* Events = Game ? Game->GetSubsystem<UGameEventSubsystem>() : nullptr)
	{
		FLimanGameEvent Event;
		Event.Tag = Action;
		Event.Instigator = GetOwner();
		Event.Target = OnActor;
		Event.Location = GetOwner()->GetActorLocation();
		Event.Magnitude = Magnitude;
		Events->Broadcast(Event);
	}
}

void UCatBehaviorComponent::HandleWindowActivation(bool bActive)
{
	// The button release never arrives if the player switches to another window while holding it.
	if (!bActive && Current != ECatAction::Loaf)
	{
		StopAction();
	}
}

bool UCatBehaviorComponent::IsClimbing() const
{
	const UCatClimbComponent* Climb = GetOwner()->FindComponentByClass<UCatClimbComponent>();
	return Climb && Climb->IsClimbing();
}

bool UCatBehaviorComponent::IsMovingByChoice() const
{
	const ACharacter* Cat = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Cat ? Cat->GetCharacterMovement() : nullptr;
	return Movement && (Movement->IsFalling() || IsClimbing() || !Movement->GetCurrentAcceleration().IsNearlyZero());
}
