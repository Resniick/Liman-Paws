#include "World/TinyBoat.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "World/WaterReturnVolume.h"

#define LOCTEXT_NAMESPACE "Boat"

namespace LimanBoat
{
	constexpr float Pull = 120.f; // cm/s2
	constexpr float Drag = 90.f;  // cm/s2
	constexpr float Turn = 80.f;  // degrees/s
}

ATinyBoat::ATinyBoat()
{
	Prompt = LOCTEXT("Get", "Get in the boat");
	Seat = FVector(-25.f, 0.f, 22.f);
}

void ATinyBoat::Drive(float DeltaSeconds, const FVector& Want)
{
	Time += DeltaSeconds;
	Body->SetRelativeRotation(FRotator(1.2f * FMath::Sin(Time * 1.7f), 0.f, 2.f * FMath::Sin(Time * 1.1f)));
	if (Want.IsZero())
	{
		Speed = FMath::FInterpConstantTo(Speed, 0.f, DeltaSeconds, LimanBoat::Drag);
	}
	else
	{
		// It comes round to where it is pushed, and gathers way as it does.
		const float Off = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Want.Rotation().Yaw);
		AddActorWorldRotation(FRotator(0.f, FMath::Clamp(Off, -LimanBoat::Turn * DeltaSeconds, LimanBoat::Turn * DeltaSeconds), 0.f));
		Speed = FMath::FInterpConstantTo(Speed, TopSpeed * FMath::Max(FMath::Cos(FMath::DegreesToRadians(Off)), 0.15f), DeltaSeconds, LimanBoat::Pull);
	}
	if (Speed < 1.f)
	{
		return;
	}
	const FVector Step = GetActorForwardVector() * Speed * DeltaSeconds;
	float Surface = 0.f;
	const FVector Bow = GetActorLocation() + Step + GetActorForwardVector() * Hull->GetScaledBoxExtent().X;
	if (!AWaterReturnVolume::SurfaceAt(*GetWorld(), Bow, Surface))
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
