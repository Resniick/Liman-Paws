#include "NPC/IceCreamSeller.h"

#include "Cat/CatCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Interaction/Touch.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MoodTrustComponent.h"

#define LOCTEXT_NAMESPACE "IceCream"

namespace LimanIceCream
{
	constexpr float PaddleLength = 84.f;   // cm from his hand to where the cone sits
	constexpr float WaitsBetween = 5.f;    // seconds between games with the customer
	constexpr float CatReach = 75.f;       // cm from the cone at which a paw gets it
	constexpr float CatStays = 170.f;      // cm; further away the cat has stopped playing
}

AIceCreamSeller::AIceCreamSeller()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	LimanTouch::Add(*this, RootComponent, 60.f, FVector(0.f, 0.f, 30.f));
	for (TObjectPtr<UStaticMeshComponent>* Part : { &Paddle, &Cone })
	{
		*Part = CreateDefaultSubobject<UStaticMeshComponent>(Part == &Paddle ? TEXT("Paddle") : TEXT("Cone"));
		(*Part)->SetupAttachment(RootComponent);
		(*Part)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void AIceCreamSeller::BeginPlay()
{
	Super::BeginPlay();
	if (Seller)
	{
		Seller->GetMoodTrust()->bBusy = true;
		AddTickPrerequisiteActor(Seller);
	}
	if (UGameInstance* Instance = GetGameInstance())
	{
		SwipeHandle = Instance->GetSubsystem<UGameEventSubsystem>()->Subscribe(LimanTags::Cat_Action_Swipe,
			FOnLimanEvent::FDelegate::CreateUObject(this, &AIceCreamSeller::HandleSwipe));
	}
	MovePaddle();
}

void AIceCreamSeller::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameEventSubsystem* Events = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameEventSubsystem>() : nullptr)
	{
		Events->Unsubscribe(SwipeHandle);
	}
	Super::EndPlay(Reason);
}

FVector AIceCreamSeller::GetOfferPlace() const
{
	if (!Seller)
	{
		return GetActorLocation();
	}
	const FVector From = Seller->GetActorLocation();
	const ACatCharacter* Cat = PlayingCat.Get();
	const AActor* Taker = Cat ? static_cast<const AActor*>(Cat) : Customer.Get();
	const FVector Towards = Taker ? (Taker->GetActorLocation() - From).GetSafeNormal2D() : Seller->GetActorForwardVector();
	// For the cat he bends it down to just above its head. A person takes it at the chest.
	const float Far = Taker ? FMath::Clamp(FVector::Dist2D(From, Taker->GetActorLocation()) - (Cat ? 14.f : 34.f), 40.f, 115.f) : 80.f;
	const float High = Cat ? Cat->GetActorLocation().Z + 26.f : From.Z + 24.f;
	return FVector(From.X, From.Y, High) + Towards * Far;
}

bool AIceCreamSeller::CanInteract(const AActor* By) const
{
	return Seller && Cast<ACatCharacter>(By) && !IsTeasingCat() && FVector::Dist2D(By->GetActorLocation(), Seller->GetActorLocation()) < 180.f;
}

FText AIceCreamSeller::GetPrompt() const
{
	return LOCTEXT("Ask", "Ask for ice cream");
}

void AIceCreamSeller::Interact(AActor* By)
{
	if (ACatCharacter* Cat = Cast<ACatCharacter>(By))
	{
		PlayingCat = Cat;
		Tease.Start(FMath::RandRange(3, 4));
	}
}

void AIceCreamSeller::HandleSwipe(const FLimanGameEvent& Event)
{
	const AActor* Cat = PlayingCat.Get();
	if (!Cat || Event.Instigator.Get() != Cat || FVector::Dist(Cat->GetActorLocation(), GetOfferPlace()) > LimanIceCream::CatReach || !Tease.Grab())
	{
		return;
	}
	FLimanGameEvent Caught = Event;
	Caught.Tag = LimanTags::World_Event_Cone_Caught;
	Caught.Target = this;
	Caught.Magnitude = 1.f;
	GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast(Caught);
}

void AIceCreamSeller::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Seller)
	{
		return;
	}
	const ACatCharacter* Cat = PlayingCat.Get();
	if (Cat && FVector::Dist2D(Cat->GetActorLocation(), Seller->GetActorLocation()) > LimanIceCream::CatStays)
	{
		Tease.Stop(); // It has wandered off.
		PlayingCat = nullptr;
		Pause = LimanIceCream::WaitsBetween;
	}
	const bool bCustomerFree = Customer && !Customer->IsPetting() && Customer->GetMoodTrust()->GetMood() == EHumanMood::Neutral;
	if (!PlayingCat.IsValid() && Tease.IsPlaying() && !bCustomerFree)
	{
		Tease.Stop(); // They have seen a cat.
	}
	const bool bWasPlaying = Tease.IsPlaying();
	Tease.Update(DeltaSeconds);
	if (bWasPlaying && !Tease.IsPlaying())
	{
		PlayingCat = nullptr;
		Pause = LimanIceCream::WaitsBetween;
	}
	else if (!Tease.IsPlaying() && bCustomerFree && (Pause -= DeltaSeconds) <= 0.f)
	{
		Tease.Start(FMath::RandRange(2, 4));
	}
	MovePaddle();
}

void AIceCreamSeller::MovePaddle()
{
	if (!Seller)
	{
		return;
	}
	const FVector Offer = GetOfferPlace(), From = Seller->GetActorLocation();
	const FVector Towards = (Offer - From).GetSafeNormal2D();
	const FVector Rest = From + Towards * 30.f + FVector(0.f, 0.f, 16.f);
	const float Reach = Tease.GetReach();
	const FVector RestTip = Rest + (Towards + FVector(0.f, 0.f, 0.9f)).GetSafeNormal() * LimanIceCream::PaddleLength;
	const FVector Tip = FMath::Lerp(RestTip, Offer, Reach);
	// His hand stays near him; the paddle points from it to where the cone should be.
	const FVector Hand = Rest + Towards * 14.f * Reach + FVector(0.f, 0.f, (Offer.Z - Rest.Z) * 0.25f * Reach);
	const FVector Along = (Tip - Hand).GetSafeNormal();
	const FRotator Turn = FRotationMatrix::MakeFromXZ(Along, FVector::UpVector).Rotator();
	const FQuat Twirled = FQuat(Along, FMath::DegreesToRadians(Tease.GetTwirl())) * Turn.Quaternion();
	Paddle->SetWorldLocationAndRotation(Hand, Twirled);
	// The cone sticks to the paddle whichever way up it is. That is the whole trick.
	Cone->SetWorldLocationAndRotation(Hand + Along * LimanIceCream::PaddleLength, FRotationMatrix::MakeFromZ(Twirled.GetUpVector()).Rotator());
	Cone->SetVisibility(Tease.HasCone());

	Seller->HoldOut = 1.f;
	Seller->HeldAt = Hand;
	Seller->Watching = PlayingCat.IsValid() ? PlayingCat->GetActorLocation() : Tip;
	if (Customer)
	{
		const bool bReaching = !PlayingCat.IsValid() && (Tease.Phase == FConeTease::EPhase::Hold || Tease.Phase == FConeTease::EPhase::Give || (Tease.Phase == FConeTease::EPhase::Offer && Reach > 0.6f));
		Customer->HoldOut = bReaching ? 1.f : 0.f;
		Customer->HeldAt = GetOfferPlace() - FVector(0.f, 0.f, 4.f);
		Customer->Watching = Tease.IsPlaying() && !PlayingCat.IsValid() ? TOptional<FVector>(Tip) : TOptional<FVector>();
	}
}

#undef LOCTEXT_NAMESPACE
