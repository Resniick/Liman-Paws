#include "World/Ride.h"

#include "Cat/CatCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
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
	Cat.Settle(GetSeatPlace(), FRotator(0.f, GetActorRotation().Yaw, 0.f));
	Boarded();
}

void ARide::GetOff()
{
	ACatCharacter* Cat = Rider.Get();
	if (!Cat)
	{
		return;
	}
	Rider = nullptr;
	Left();

	const FVector From = GetSeatPlace();
	const float Half = Cat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(GetOff), false, this);
	Query.AddIgnoredActor(Cat);
	for (float Far = 70.f; Far <= 250.f; Far += 30.f)
	{
		for (const float Turn : { 90.f, -90.f, 180.f, 135.f, -135.f, 45.f, -45.f, 0.f })
		{
			const FVector To = From + GetActorRotation().RotateVector(FRotator(0.f, Turn, 0.f).Vector()) * Far;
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
	ACatCharacter* Cat = Rider.Get();
	Drive(DeltaSeconds, Cat ? Cat->GetLastMovementInputVector().GetSafeNormal2D() : FVector::ZeroVector);
	if (Cat)
	{
		Cat->SetActorLocationAndRotation(GetSeatPlace(), FRotator(0.f, GetActorRotation().Yaw, 0.f));
	}
}

#undef LOCTEXT_NAMESPACE
