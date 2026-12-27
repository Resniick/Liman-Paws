#include "World/TinyBoat.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "World/WaterReturnVolume.h"

#define LOCTEXT_NAMESPACE "Boat"

namespace LimanBoat
{
	constexpr float Pull = 170.f;       // cm/s2
	constexpr float Drag = 110.f;       // cm/s2, from the water
	constexpr float Astern = 150.f;     // cm/s
	constexpr float Turn = 58.f;        // degrees/s, with the rudder all the way over
	constexpr float Steers = 200.f;     // cm/s at which the rudder bites fully
	constexpr float RudderRate = 2.6f;  // per second
}

ATinyBoat::ATinyBoat()
{
	Prompt = LOCTEXT("Get", "Get in the boat");
	Seat = FVector(-25.f, 0.f, 22.f);
	Motor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Motor"));
	Motor->SetupAttachment(Body);
	Motor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATinyBoat::BeginPlay()
{
	Super::BeginPlay();
	Motor->SetStaticMesh(MotorMesh);
	Motor->SetRelativeLocation(MotorPlace);
}

void ATinyBoat::Drive(float DeltaSeconds, const FVector2D& Push)
{
	Time += DeltaSeconds;
	const float Aim = Push.Y > 0.0 ? TopSpeed * Push.Y : LimanBoat::Astern * Push.Y;
	const bool bPower = FMath::Abs(Push.Y) > 0.1;
	Speed = FMath::FInterpConstantTo(Speed, bPower ? Aim : 0.f, DeltaSeconds, bPower ? LimanBoat::Pull : LimanBoat::Drag);
	Rudder = FMath::FInterpConstantTo(Rudder, Push.X, DeltaSeconds, LimanBoat::RudderRate);

	const float Bite = FMath::Clamp(Speed / LimanBoat::Steers, -1.f, 1.f);
	Rise = FMath::FInterpTo(Rise, 5.f * FMath::Clamp(Speed / TopSpeed, 0.f, 1.f) + (bPower ? 1.5f * Push.Y : 0.f), DeltaSeconds, 1.6f);
	Heel = FMath::FInterpTo(Heel, 9.f * Rudder * FMath::Abs(Bite), DeltaSeconds, 2.f);
	Body->SetRelativeRotation(FRotator(Rise + 1.2f * FMath::Sin(Time * 1.7f), 0.f, Heel + 2.f * FMath::Sin(Time * 1.1f)));
	Motor->SetRelativeRotation(FRotator(0.f, Rudder * 32.f, bPower ? 0.7f * FMath::Sin(Time * 60.f) : 0.f));

	// A rudder needs water that runs past it.
	const FRotator Turn = GetActorRotation();
	SetActorRotation(FRotator(0.f, Turn.Yaw + Rudder * Bite * LimanBoat::Turn * DeltaSeconds, 0.f));
	if (FMath::Abs(Speed) < 1.f)
	{
		return;
	}
	const FVector Step = GetActorForwardVector() * Speed * DeltaSeconds;
	float Surface = 0.f;
	const FVector End = GetActorLocation() + Step + GetActorForwardVector() * Hull->GetScaledBoxExtent().X * FMath::Sign(Speed);
	if (!AWaterReturnVolume::SurfaceAt(*GetWorld(), End, Surface))
	{
		Speed = 0.f;
		return;
	}
	FHitResult Hit;
	AddActorWorldOffset(Step, true, &Hit);
	if (Hit.bStartPenetrating)
	{
		// Turning swung it into something. It pushes off.
		AddActorWorldOffset(FVector(Hit.Normal.X, Hit.Normal.Y, 0.f).GetSafeNormal() * (Hit.PenetrationDepth + 1.f));
		Speed *= 0.5f;
	}
	else if (Hit.bBlockingHit)
	{
		Speed = 0.f;
	}
}

#undef LOCTEXT_NAMESPACE
