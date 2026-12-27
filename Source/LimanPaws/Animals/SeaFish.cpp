#include "Animals/SeaFish.h"

#include "Cat/CatCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

namespace LimanFish
{
	constexpr float Cruise = 45.f;   // cm/s
	constexpr float Flee = 190.f;    // cm/s, slower than a swimming cat
	constexpr float Sees = 90.f;     // cm
	constexpr float PawReach = 48.f; // cm
	constexpr float Mouth = 18.f;    // cm: swum right into
}

ASeaFish::ASeaFish()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Body;
}

void ASeaFish::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	Angle = FMath::Fmod(Home.X * 0.011f + Home.Y * 0.017f, 2.f * UE_PI); // No two swim as one.
	if (UGameInstance* Instance = GetGameInstance())
	{
		SwipeHandle = Instance->GetSubsystem<UGameEventSubsystem>()->Subscribe(LimanTags::Cat_Action_Swipe,
			FOnLimanEvent::FDelegate::CreateUObject(this, &ASeaFish::HandleSwipe));
	}
}

void ASeaFish::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameEventSubsystem* Events = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameEventSubsystem>() : nullptr)
	{
		Events->Unsubscribe(SwipeHandle);
	}
	Super::EndPlay(Reason);
}

void ASeaFish::HandleSwipe(const FLimanGameEvent& Event)
{
	AActor* By = Event.Instigator.Get();
	if (By && !IsGone() && FVector::Dist(By->GetActorLocation(), GetActorLocation()) < LimanFish::PawReach)
	{
		Catch(By);
	}
}

void ASeaFish::Catch(AActor* By)
{
	Gone = Respawn;
	SetActorHiddenInGame(true);
	FLimanGameEvent Event;
	Event.Tag = LimanTags::World_Event_Caught_Fish;
	Event.Instigator = By;
	Event.Target = this;
	Event.Location = GetActorLocation();
	Event.Magnitude = 1.f;
	GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
}

void ASeaFish::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsGone())
	{
		Gone -= DeltaSeconds;
		if (IsGone())
		{
			return;
		}
		SetActorHiddenInGame(false);
		SetActorLocation(Home + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Circle);
	}

	const APawn* Cat = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Here = GetActorLocation();
	const float Near = Cat ? FVector::Dist(Cat->GetActorLocation(), Here) : UE_BIG_NUMBER;
	if (Cat && Near < LimanFish::Mouth)
	{
		Catch(const_cast<APawn*>(Cat));
		return;
	}
	FVector Next;
	if (Near < LimanFish::Sees)
	{
		// Away from the cat, but not far from home: there it turns along the edge of its patch.
		Next = Here + (Here - Cat->GetActorLocation()).GetSafeNormal2D() * LimanFish::Flee * DeltaSeconds;
		const FVector FromHome = (Next - Home).GetClampedToMaxSize2D(Circle);
		Next = FVector(Home.X + FromHome.X, Home.Y + FromHome.Y, Here.Z);
		Angle = FMath::Atan2(FromHome.Y, FromHome.X);
	}
	else
	{
		Angle += LimanFish::Cruise / Circle * DeltaSeconds;
		const FVector Wanted = Home + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Circle;
		Next = FMath::VInterpConstantTo(Here, Wanted, DeltaSeconds, LimanFish::Cruise * 2.f);
	}
	const FVector Heading = Next - Here;
	if (Heading.SizeSquared2D() > UE_KINDA_SMALL_NUMBER)
	{
		const float Wag = 9.f * FMath::Sin(GetGameTimeSinceCreation() * (Near < LimanFish::Sees ? 22.f : 8.f));
		SetActorRotation(FRotator(0.f, Heading.Rotation().Yaw + Wag, 0.f));
	}
	SetActorLocation(Next);
}
