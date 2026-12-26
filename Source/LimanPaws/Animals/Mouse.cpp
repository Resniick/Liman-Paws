#include "Animals/Mouse.h"

#include "Animals/MouseSenses.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"

namespace LimanMouse
{
	constexpr float PounceReach = 45.f; // cm from the middle of a landing cat
	constexpr float SwipeReach = 60.f;  // cm
	constexpr float SwipeAhead = 0.5f;  // how far to the side a paw still gets it: 60 degrees
	constexpr float MeowHeard = 400.f;  // cm
	constexpr float CalmsDown = 0.5f;   // alarm lost per second of noticing nothing
	constexpr float BarkHeard = 500.f;  // cm
}

AMouse::AMouse()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Too small to be in anyone's way.

	CreateDefaultSubobject<UCatInterestComponent>(TEXT("Interest"))->Kind = ECatInterest::Food;
}

void AMouse::BeginPlay()
{
	Super::BeginPlay();
	Home = Goal = GetActorLocation();
	CatHandle = GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Subscribe(LimanTags::Cat_Action,
		FOnLimanEvent::FDelegate::CreateUObject(this, &AMouse::HandleCat));
	BarkHandle = GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Subscribe(LimanTags::World_Event_Dog_Bark,
		FOnLimanEvent::FDelegate::CreateWeakLambda(this, [this](const FLimanGameEvent& Event)
		{
			if (State == EState::Pottering && UCatInterestComponent::GroundDistance(GetActorLocation(), Event.Location) <= LimanMouse::BarkHeard)
			{
				Flee();
			}
		}));
}

void AMouse::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameEventSubsystem* Events = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameEventSubsystem>() : nullptr)
	{
		Events->Unsubscribe(CatHandle);
		Events->Unsubscribe(BarkHandle);
	}
	Super::EndPlay(Reason);
}

TArray<FVector> AMouse::GetBurrowPlaces() const
{
	// Counted from where it lives, not from where it has run to.
	const FTransform At(GetActorRotation(), HasActorBegunPlay() ? Home : GetActorLocation());
	TArray<FVector> Places;
	for (const FVector& Burrow : Burrows)
	{
		Places.Add(At.TransformPositionNoScale(Burrow));
	}
	return Places;
}

FGameplayTag AMouse::GetPossibleEvent() const
{
	return State == EState::Pottering ? LimanTags::World_Event_Caught_Mouse : FGameplayTag();
}

void AMouse::Tick(float DeltaSeconds)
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
	const bool bInAir = Cat->GetCatMovement()->IsFalling();
	const bool bLanded = bCatWasInAir && !bInAir;
	bCatWasInAir = bInAir;

	switch (State)
	{
	case EState::Pottering:
	{
		if (bLanded && Distance <= LimanMouse::PounceReach)
		{
			Catch();
			return;
		}
		FMouseSenses Senses;
		Senses.Distance = Distance;
		Senses.CatSpeed = bInAir ? 0.f : Cat->GetVelocity().Size2D(); // Nothing is heard of a cat in mid-leap.
		Senses.Ahead = FVector::DotProduct(GetActorForwardVector(), (Cat->GetActorLocation() - GetActorLocation()).GetSafeNormal2D());
		const float Rate = MouseAlarmRate(Senses);
		Alarm = FMath::Max(0.f, Alarm + (Rate > 0.f ? Rate : -LimanMouse::CalmsDown) * DeltaSeconds);
		if (Alarm >= 1.f)
		{
			Flee();
		}
		else if (Wait > 0.f)
		{
			Wait -= DeltaSeconds;
		}
		else if (Scurry(Goal, PotterSpeed, DeltaSeconds))
		{
			Wait = FMath::FRandRange(0.5f, 3.f);
			const float Angle = FMath::FRandRange(0.f, UE_TWO_PI);
			Goal = Home + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * FMath::FRandRange(0.f, Roam);
		}
		break;
	}

	case EState::Fleeing:
		if (Scurry(Goal, FleeSpeed, DeltaSeconds))
		{
			State = EState::Hidden;
			Wait = BackAfter;
			SetActorHiddenInGame(true);
		}
		break;

	case EState::Hidden:
		Wait -= DeltaSeconds;
		if (Wait <= 0.f && UCatInterestComponent::GroundDistance(Home, Cat->GetActorLocation()) >= BackDistance)
		{
			SetActorLocation(Home);
			Goal = Home;
			Alarm = Wait = 0.f;
			State = EState::Pottering;
			SetActorHiddenInGame(false);
		}
		break;
	}
}

void AMouse::HandleCat(const FLimanGameEvent& Event)
{
	const AActor* Who = Event.Instigator.Get();
	if (State != EState::Pottering || !Who)
	{
		return;
	}
	const float Distance = UCatInterestComponent::GroundDistance(GetActorLocation(), Who->GetActorLocation());
	if (Event.Tag.MatchesTag(LimanTags::Cat_Action_Swipe))
	{
		const FVector Way = (GetActorLocation() - Who->GetActorLocation()).GetSafeNormal2D();
		if (Distance <= LimanMouse::SwipeReach && FVector::DotProduct(Who->GetActorForwardVector(), Way) >= LimanMouse::SwipeAhead)
		{
			Catch();
		}
	}
	else if (Event.Tag.MatchesTag(LimanTags::Cat_Action_Meow) && Distance <= LimanMouse::MeowHeard)
	{
		Flee();
	}
}

void AMouse::Catch()
{
	Flee(); // It is let go, and cannot be caught again on the way.

	FLimanGameEvent Event;
	Event.Tag = LimanTags::World_Event_Caught_Mouse;
	Event.Instigator = Cat.Get();
	Event.Target = this;
	Event.Location = GetActorLocation();
	Event.Magnitude = 1.f;
	GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
}

void AMouse::Flee()
{
	// The nearest burrow that does not take it past the cat.
	const FVector Here = GetActorLocation();
	const FVector ToCat = Cat.IsValid() ? (Cat->GetActorLocation() - Here).GetSafeNormal2D() : FVector::ZeroVector;
	double Best = TNumericLimits<double>::Max();
	Goal = Home;
	for (const FVector& Burrow : GetBurrowPlaces())
	{
		const bool bPastCat = FVector::DotProduct((Burrow - Here).GetSafeNormal2D(), ToCat) > 0.5;
		const double Cost = FVector::Dist2D(Here, Burrow) + (bPastCat ? 100000. : 0.);
		if (Cost < Best)
		{
			Best = Cost;
			Goal = Burrow;
		}
	}
	State = EState::Fleeing;
}

bool AMouse::Scurry(const FVector& To, float Speed, float DeltaSeconds)
{
	const FVector Here = GetActorLocation();
	const float Left = FVector::Dist2D(Here, To);
	if (Left < 1.f)
	{
		Body->SetRelativeLocation(FVector::ZeroVector);
		return true;
	}
	const FVector Way = (To - Here).GetSafeNormal2D();
	SetActorLocationAndRotation(Here + Way * FMath::Min(Speed * DeltaSeconds, Left), Way.Rotation());
	// Little hops, faster when it runs.
	Scamper += Speed * DeltaSeconds;
	Body->SetRelativeLocation(FVector(0.f, 0.f, 0.8f * FMath::Abs(FMath::Sin(Scamper * 0.4f))));
	return false;
}
