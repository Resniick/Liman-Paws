#include "World/Ride.h"

#include "Cat/CatCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "World/WaterReturnVolume.h"

#define LOCTEXT_NAMESPACE "Ride"

ARide::ARide()
{
	PrimaryActorTick.bCanEverTick = true;
	Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
	Hull->InitBoxExtent(FVector(80.f, 40.f, 20.f));
	Hull->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Hull->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	RootComponent = Hull;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Hull);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

FVector ARide::GetSeatPlace() const
{
	return GetActorTransform().TransformPosition(Seat);
}

void ARide::GetOn(ACatCharacter& Cat)
{
	Rider = &Cat;
	if (Carries())
	{
		Cat.Settle(GetSeatPlace(), FRotator(0.f, GetActorRotation().Yaw, 0.f));
		Cat.StandBack(ViewAway, ViewUp);
	}
	Boarded();
}

void ARide::Release()
{
	if (ACatCharacter* Cat = Rider.Get())
	{
		Cat->StandBack(0.f);
	}
	Rider = nullptr;
	Left();
}

void ARide::GetOff()
{
	ACatCharacter* Cat = Rider.Get();
	if (!Cat)
	{
		return;
	}
	Release();

	const FVector From = GetSeatPlace();
	const float Half = Cat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(GetOff), false, this);
	Query.AddIgnoredActor(Cat);
	const FVector Room = Hull->GetScaledBoxExtent() + Cat->GetCapsuleComponent()->GetScaledCapsuleRadius() + 8.f;
	for (float Further = 0.f; Further <= 180.f; Further += 30.f)
	{
		for (const float Turn : { -90.f, 90.f, 180.f, 135.f, -135.f, 45.f, -45.f, 0.f })
		{
			// From the seat to just outside of it: a car is wide, and under it is no place to be put.
			const FVector Way = FRotator(0.f, Turn, 0.f).Vector();
			const float AlongX = FMath::Abs(Way.X) > 0.01 ? (FMath::Sign(Way.X) * Room.X - Seat.X) / Way.X : UE_BIG_NUMBER;
			const float AlongY = FMath::Abs(Way.Y) > 0.01 ? (FMath::Sign(Way.Y) * Room.Y - Seat.Y) / Way.Y : UE_BIG_NUMBER;
			const FVector To = From + GetActorRotation().RotateVector(Way) * (FMath::Min(AlongX, AlongY) + Further);
			FHitResult Hit;
			float Surface = 0.f;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, To + FVector(0.f, 0.f, 150.f), To - FVector(0.f, 0.f, 150.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
				&& !Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.7f
				&& !(AWaterReturnVolume::SurfaceAt(*GetWorld(), Hit.ImpactPoint, Surface) && Hit.ImpactPoint.Z < Surface))
			{
				const FVector Down = Hit.ImpactPoint + FVector(0.f, 0.f, Half + 2.f);
				if (!GetWorld()->OverlapAnyTestByObjectType(Down, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
						FCollisionShape::MakeCapsule(Cat->GetCapsuleComponent()->GetScaledCapsuleRadius(), Half), Query))
				{
					Cat->Unsettle(Down);
					return;
				}
			}
		}
	}
	Cat->Unsettle(From + GetActorRightVector() * (Hull->GetScaledBoxExtent().Y + 30.f));
}

bool ARide::CanInteract(const AActor* By) const
{
	if (Rider.IsValid())
	{
		return By == Rider.Get();
	}
	const ACatCharacter* Cat = Cast<ACatCharacter>(By);
	return Cat && !Cat->IsSettled() && FVector::Dist(Cat->GetActorLocation(), GetActorLocation()) < Near;
}

FText ARide::GetPrompt() const
{
	return Rider.IsValid() ? LOCTEXT("Off", "Get off") : Prompt;
}

void ARide::Interact(AActor* By)
{
	if (Rider.IsValid())
	{
		GetOff();
	}
	else if (ACatCharacter* Cat = Cast<ACatCharacter>(By))
	{
		GetOn(*Cat);
	}
}

void ARide::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Before = GetActorRotation().Yaw;
	Drive(DeltaSeconds, Rider.IsValid() ? Rider->GetPush() : FVector2D::ZeroVector);
	if (Rider.IsValid() && Carries())
	{
		Rider->SetActorLocationAndRotation(GetSeatPlace(), GetActorRotation());
		TurnView(DeltaSeconds, FMath::FindDeltaAngleDegrees(Before, GetActorRotation().Yaw));
	}
}

void ARide::TurnView(float DeltaSeconds, float Turned) const
{
	APlayerController* Player = Rider->GetController<APlayerController>();
	if (!Player)
	{
		return;
	}
	FRotator View = Player->GetControlRotation();
	View.Yaw += Turned;
	// Left alone for a moment, it comes to look over the rider's shoulder again.
	const float Lead = FMath::Clamp((Rider->GetSinceLook() - 1.2f) / 1.5f, 0.f, 1.f) * FMath::Clamp(FMath::Abs(GetPace()) / 250.f, 0.f, 1.f);
	const float Share = 1.f - FMath::Exp(-2.2f * Lead * DeltaSeconds);
	View.Yaw += FMath::FindDeltaAngleDegrees(View.Yaw, GetActorRotation().Yaw) * Share;
	View.Pitch += FMath::FindDeltaAngleDegrees(View.Pitch, FMath::Clamp(GetActorRotation().Pitch * 0.5 + ViewPitch, -45.0, 10.0)) * Share;
	Player->SetControlRotation(View);
}

#undef LOCTEXT_NAMESPACE
