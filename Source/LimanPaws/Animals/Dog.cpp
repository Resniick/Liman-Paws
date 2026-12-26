#include "Animals/Dog.h"

#include "Animals/DogSenses.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

namespace LimanDog
{
	constexpr float MeowHeard = 500.f;   // cm
	constexpr float SwipeFelt = 90.f;    // cm
	constexpr float HissFelt = 170.f;    // cm
	constexpr float Thinks = 1.5f;       // seconds a hiss holds it back
	constexpr float Close = 80.f;        // cm between their middles, at which it stops and barks
	constexpr float OutOfReach = 55.f;   // cm of the cat's paws above the dog's ground
	constexpr float Girth = 18.f;        // cm
	constexpr float Lowest = 18.f;       // cm: what is lower it steps over
	constexpr float Height = 72.f;       // cm: what is lower than this it cannot get under
	constexpr float StepDown = 40.f;     // cm
	constexpr float Crumb = 30.f;        // cm between places remembered
	constexpr float Jumped = 300.f;      // cm in one frame: the cat was put somewhere else
	constexpr float BarkEvery = 0.9f;    // seconds
	constexpr float Rest = 8.f;          // seconds after giving up
	constexpr float CalmsDown = 0.5f;    // alarm lost per second

	// Where the parts hang, in cm from the middle of its paws.
	const FVector Neck(36.f, 0.f, 66.f);
	const FVector Hips[4] = { { 20.f, -11.f, 52.f }, { 20.f, 11.f, 52.f }, { -28.f, -11.f, 52.f }, { -28.f, 11.f, 52.f } };
	constexpr float Lie = 40.f;          // cm it comes down by to lie
}

ADog::ADog()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	const auto Part = [this](FName Name)
	{
		UStaticMeshComponent* Made = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Made->SetupAttachment(RootComponent);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Made;
	};
	Body = Part(TEXT("Body"));
	Head = Part(TEXT("Head"));
	Legs[0] = Part(TEXT("FrontLeft"));
	Legs[1] = Part(TEXT("FrontRight"));
	Legs[2] = Part(TEXT("HindLeft"));
	Legs[3] = Part(TEXT("HindRight"));

	Bulk = CreateDefaultSubobject<UBoxComponent>(TEXT("Bulk"));
	Bulk->SetupAttachment(RootComponent);
	Bulk->SetBoxExtent(FVector(40.f, 18.f, 18.f));
	Bulk->SetRelativeLocation(FVector(0.f, 0.f, 18.f));
	Bulk->SetCollisionProfileName(TEXT("BlockAllDynamic"));
}

void ADog::BeginPlay()
{
	Super::BeginPlay();
	Body->SetStaticMesh(BodyMesh);
	Head->SetStaticMesh(HeadMesh);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Legs[Index]->SetStaticMesh(Index < 2 ? FrontLegMesh : HindLegMesh);
	}
	Way = { GetActorLocation() };
	Pose(0.f);
	CatHandle = GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Subscribe(LimanTags::Cat_Action,
		FOnLimanEvent::FDelegate::CreateUObject(this, &ADog::HandleCat));
}

void ADog::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameEventSubsystem* Events = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameEventSubsystem>() : nullptr)
	{
		Events->Unsubscribe(CatHandle);
	}
	Super::EndPlay(Reason);
}

void ADog::Tick(float DeltaSeconds)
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
		CatWas = Cat->GetActorLocation();
	}
	const FVector There = Cat->GetActorLocation();
	const bool bCatWasMoved = FVector::Dist(There, CatWas) > LimanDog::Jumped;
	CatWas = There;
	Sated -= DeltaSeconds;
	Flinch -= DeltaSeconds;
	bMoved = false;

	if (State == EState::Chasing)
	{
		if (bCatWasMoved)
		{
			GiveUp();
		}
		else
		{
			Chase(DeltaSeconds);
		}
	}
	else
	{
		// A cat in mid-air makes no noise.
		const float Speed = Cat->GetCatMovement()->IsFalling() ? 0.f : Cat->GetVelocity().Size2D();
		const float Rate = Sated > 0.f ? 0.f : DogAlarmRate(UCatInterestComponent::GroundDistance(GetActorLocation(), There), Speed);
		Alarm = FMath::Max(0.f, Alarm + (Rate > 0.f ? Rate : -LimanDog::CalmsDown) * DeltaSeconds);
		if (Alarm >= 1.f)
		{
			Wake();
		}
		else if (State == EState::GoingHome)
		{
			GoHome(DeltaSeconds);
		}
	}
	Pose(DeltaSeconds);
}

void ADog::HandleCat(const FLimanGameEvent& Event)
{
	const AActor* Who = Event.Instigator.Get();
	if (!Who)
	{
		return;
	}
	const float Distance = UCatInterestComponent::GroundDistance(GetActorLocation(), Who->GetActorLocation());
	if (State == EState::Chasing)
	{
		if (Event.Tag.MatchesTag(LimanTags::Cat_Action_Meow_Hiss) && Distance <= LimanDog::HissFelt)
		{
			Flinch = LimanDog::Thinks;
		}
		return;
	}
	const bool bLoud = Event.Tag.MatchesTag(LimanTags::Cat_Action_Meow) && Distance <= LimanDog::MeowHeard;
	const bool bPoked = Event.Tag.MatchesTag(LimanTags::Cat_Action_Swipe) && Distance <= LimanDog::SwipeFelt;
	if ((bLoud || bPoked) && Sated <= 0.f)
	{
		Wake();
	}
}

void ADog::Wake()
{
	State = EState::Chasing;
	Alarm = Lost = Barking = 0.f;
	NextBark = 0.f;
	Trail.Reset();
	Bulk->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Up and about, it must not shut the cat in.
	if (!Interest)
	{
		Interest = NewObject<UCatInterestComponent>(this);
		Interest->Kind = ECatInterest::Rival;
	}
	if (!Interest->IsRegistered())
	{
		Interest->RegisterComponent();
	}
}

void ADog::GiveUp()
{
	State = EState::GoingHome;
	Sated = LimanDog::Rest;
	Trail.Reset();
	if (Interest && Interest->IsRegistered())
	{
		Interest->UnregisterComponent();
	}
}

void ADog::Chase(float DeltaSeconds)
{
	NextBark -= DeltaSeconds;
	if (NextBark <= 0.f)
	{
		Woof();
	}
	if (Up < 1.f)
	{
		return; // It gets up first.
	}

	const FVector Here = GetActorLocation();
	const FVector There = Cat->GetActorLocation();
	const float Paws = There.Z - Cat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Here.Z;
	const bool bInAir = Cat->GetCatMovement()->IsFalling();
	const bool bHigh = !bInAir && Paws > LimanDog::OutOfReach;
	const float Distance = FVector::Dist2D(Here, There);

	if (!bInAir && !bHigh && (Trail.IsEmpty() || FVector::Dist2D(Trail.Last(), There) > LimanDog::Crumb))
	{
		Trail.Add(FVector(There.X, There.Y, Here.Z));
	}

	FVector Ground;
	const bool bSeesWay = Fits(Here, Here + (There - Here).GetSafeNormal2D() * FMath::Max(Distance - LimanDog::Close, 0.f), Ground);
	bool bStuck = bHigh;
	if (bSeesWay && Distance <= LimanDog::Close && !bHigh)
	{
		Barking += DeltaSeconds;
		SetActorRotation(FRotator(0.f, (There - Here).Rotation().Yaw, 0.f));
	}
	else if (Flinch <= 0.f)
	{
		if (bSeesWay)
		{
			Trail.Reset(); // Straight at it.
		}
		while (!Trail.IsEmpty() && FVector::Dist2D(Trail[0], Here) < 10.f)
		{
			Trail.RemoveAt(0);
		}
		const FVector To = Trail.IsEmpty() ? There : Trail[0];
		// Under something high up, it stands below and barks.
		if (FVector::Dist2D(Here, To) > (bHigh ? LimanDog::Close : 1.f))
		{
			bStuck |= !Step(To, ChaseSpeed, DeltaSeconds);
		}
	}

	Lost = bStuck ? Lost + DeltaSeconds : 0.f;
	if (Lost >= GivesUpAfter || Barking >= BarksAtMost || FVector::Dist2D(GetActorLocation(), Way[0]) > Leash)
	{
		GiveUp();
	}
}

void ADog::GoHome(float DeltaSeconds)
{
	const FVector Here = GetActorLocation();
	while (Way.Num() > 1 && FVector::Dist2D(Way.Last(), Here) < 5.f)
	{
		Way.Pop();
	}
	if (FVector::Dist2D(Way.Last(), Here) >= 5.f)
	{
		// The way it came is known to be clear.
		const FVector Next = FMath::VInterpConstantTo(Here, Way.Last(), DeltaSeconds, HomeSpeed);
		Stride += FVector::Dist2D(Here, Next);
		SetActorLocationAndRotation(Next, FRotator(0.f, (Way.Last() - Here).Rotation().Yaw, 0.f));
		bMoved = true;
		return;
	}
	State = EState::Asleep;
	if (FVector::Dist2D(Here, Cat->GetActorLocation()) > 80.f)
	{
		Bulk->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
}

bool ADog::Fits(const FVector& From, const FVector& To, FVector& OutGround) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(Dog), false, this);
	const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	constexpr float HalfHeight = (LimanDog::Height - LimanDog::Lowest) / 2.f;
	const FVector Middle(0.f, 0.f, LimanDog::Lowest + HalfHeight);
	if (GetWorld()->SweepTestByObjectType(From + Middle, To + Middle, FQuat::Identity, Solid, FCollisionShape::MakeCapsule(LimanDog::Girth, HalfHeight), Query))
	{
		return false;
	}
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, To + FVector(0.f, 0.f, LimanDog::Lowest + 2.f), To - FVector(0.f, 0.f, LimanDog::StepDown), Solid, Query))
	{
		return false; // Water, or a long way down.
	}
	OutGround = Hit.ImpactPoint;
	return true;
}

bool ADog::Step(const FVector& To, float Speed, float DeltaSeconds)
{
	const FVector Here = GetActorLocation();
	const FVector Towards = (To - Here).GetSafeNormal2D();
	const float Far = FMath::Min(Speed * DeltaSeconds, FVector::Dist2D(Here, To));
	FVector Ground;
	if (!Fits(Here, Here + Towards * Far, Ground))
	{
		return false;
	}
	SetActorLocationAndRotation(Ground, FRotator(0.f, Towards.Rotation().Yaw, 0.f));
	Stride += Far;
	bMoved = true;
	if (FVector::Dist2D(Way.Last(), Ground) > LimanDog::Crumb)
	{
		Way.Add(Ground);
	}
	return true;
}

void ADog::Woof()
{
	NextBark = LimanDog::BarkEvery;
	if (Bark)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Bark, GetActorLocation(), ULimanSettings::Get().GetEffectsGain());
	}
	FLimanGameEvent Event;
	Event.Tag = LimanTags::World_Event_Dog_Bark;
	Event.Instigator = this;
	Event.Location = GetActorLocation();
	Event.Magnitude = 1.f;
	GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
}

void ADog::Pose(float DeltaSeconds)
{
	constexpr float GetsUpIn = 0.4f; // seconds
	Up = FMath::Clamp(Up + (State == EState::Asleep ? -DeltaSeconds : DeltaSeconds) / GetsUpIn, 0.f, 1.f);
	const float Down = (1.f - Up) * LimanDog::Lie;
	const FVector Drop(0.f, 0.f, -Down);

	// The head jerks up with each bark, and rests low in sleep.
	const float SinceBark = LimanDog::BarkEvery - NextBark;
	const float Jerk = State == EState::Chasing && SinceBark < 0.2f ? FMath::Sin(SinceBark / 0.2f * UE_PI) : 0.f;
	Body->SetRelativeLocation(Drop);
	Head->SetRelativeLocationAndRotation(LimanDog::Neck + Drop, FRotator(FMath::Lerp(-35.f, 0.f, Up) + 22.f * Jerk, 0.f, 0.f));

	const float Swing = bMoved ? 32.f * FMath::Sin(Stride * UE_PI / 40.f) : 0.f; // A stride of 80 cm.
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const float Opposite = Index == 0 || Index == 3 ? 1.f : -1.f; // Diagonal pairs.
		Legs[Index]->SetRelativeLocationAndRotation(LimanDog::Hips[Index] + Drop, FRotator(FMath::Lerp(80.f, Swing * Opposite, Up), 0.f, 0.f));
	}
}
