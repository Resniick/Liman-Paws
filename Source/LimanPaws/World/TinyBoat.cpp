#include "World/TinyBoat.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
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
	constexpr float Stern = 170.f;      // cm from its middle
	constexpr float Churns = 60.f;      // cm/s from which its propeller leaves foam behind
	constexpr float Freeboard = 11.f;   // cm a wave may stand higher than the hull lies, before it comes over the deck
}

ATinyBoat::ATinyBoat()
{
	Prompt = LOCTEXT("Get", "Get in the boat");
	Seat = FVector(-138.f, 0.f, 36.f); // aft by the motor, behind the cabin
	Motor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Motor"));
	Motor->SetupAttachment(Body);
	Motor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATinyBoat::BeginPlay()
{
	Super::BeginPlay();
	Floats = Body->GetRelativeLocation();
	Motor->SetStaticMesh(MotorMesh);
	Motor->SetRelativeLocation(MotorPlace);
}

void ATinyBoat::Float(float DeltaSeconds)
{
	const FVector Long = GetActorForwardVector() * 150.f, Wide = GetActorRightVector() * 50.f; // cm: a hull rests on more than one wave
	const auto Wave = [this](const FVector& Off) { return AWaterReturnVolume::WaveAt(*GetWorld(), GetActorLocation() + Off); };
	const float Bow = Wave(Long), Stern = Wave(-Long), Right = Wave(Wide), Left = Wave(-Wide);
	Height = FMath::FInterpTo(Height, FMath::Max((Bow + Stern + Right + Left) / 4.f, FMath::Max3(Wave(FVector::ZeroVector), Right, Left) - LimanBoat::Freeboard), DeltaSeconds, 8.f);
	Lean.X = FMath::FInterpTo(Lean.X, FMath::RadiansToDegrees(FMath::Atan2(Bow - Stern, 240.f)), DeltaSeconds, 3.f);
	Lean.Y = FMath::FInterpTo(Lean.Y, FMath::RadiansToDegrees(FMath::Atan2(Left - Right, 100.f)) * 0.6f, DeltaSeconds, 3.f);
	const float Squat = LimanBoat::Stern * FMath::Sin(FMath::DegreesToRadians(FMath::Max(Rise, 0.f))); // It rises onto its stern, not into the water with it.
	Body->SetRelativeLocation(Floats + FVector(0.f, 0.f, Height + Squat));

	const AWaterReturnVolume* Water = FMath::Abs(Speed) > LimanBoat::Churns ? AWaterReturnVolume::At(*GetWorld(), GetActorLocation() - FVector(0.f, 0.f, 5.f)) : nullptr;
	if (Water && Water->PaddleLook)
	{
		const FVector Propeller = GetActorLocation() - GetActorForwardVector() * (LimanBoat::Stern + 50.f);
		if (!Wake)
		{
			Wake = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Water->PaddleLook, Propeller);
		}
		if (Wake)
		{
			Wake->SetWorldLocation(Propeller);
		}
	}
	else if (Wake)
	{
		Wake->Deactivate();
		Wake = nullptr;
	}
}

FVector ATinyBoat::GetSeatPlace() const
{
	return GetActorTransform().TransformPosition(Body->GetRelativeRotation().RotateVector(Seat) + Body->GetRelativeLocation() - Floats);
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
	Float(DeltaSeconds);
	Body->SetRelativeRotation(FRotator(Rise + Lean.X + 0.8f * FMath::Sin(Time * 1.7f), 0.f, Heel + Lean.Y + 1.2f * FMath::Sin(Time * 1.1f)));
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
