#include "World/Car.h"

#include "Cat/CatCharacter.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "World/WaterReturnVolume.h"

#define LOCTEXT_NAMESPACE "Car"

namespace LimanCar
{
	constexpr float Top = 1500.f;     // cm/s
	constexpr float Back = 400.f;     // cm/s
	constexpr float Pull = 500.f;     // cm/s2
	constexpr float Drag = 450.f;     // cm/s2
	constexpr float Turn = 85.f;      // degrees/s, at speed
	constexpr float Grip = 350.f;     // cm/s at which it turns that fast
	constexpr float Clearance = 6.f;  // cm between its underside and the road
}

ACar::ACar()
{
	Prompt = LOCTEXT("Get", "Get in the car");
	Near = 280.f;
	Seat = FVector(-35.f, 0.f, 22.f);
	Hull->SetBoxExtent(FVector(125.f, 68.f, 38.f));
}

void ACar::Tell(const FGameplayTag& Tag)
{
	if (const UGameInstance* Instance = GetGameInstance())
	{
		FLimanGameEvent Event;
		Event.Tag = Tag;
		Event.Instigator = GetRider();
		Event.Target = this;
		Event.Location = GetActorLocation();
		Instance->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
	}
}

void ACar::Boarded()
{
	Tell(LimanTags::World_Event_OtherMusic_Began);
	if (Song)
	{
		if (!Radio)
		{
			Radio = UGameplayStatics::CreateSound2D(this, Song, 1.f, 1.f, 0.f, nullptr, false, false);
		}
		if (Radio)
		{
			Radio->SetVolumeMultiplier(FMath::Max(ULimanSettings::Get().GetMusicGain(), 0.0001f));
			Radio->FadeIn(0.5f, 1.f);
		}
	}
}

void ACar::Left()
{
	Tell(LimanTags::World_Event_OtherMusic_Over);
	if (Radio)
	{
		Radio->FadeOut(0.5f, 0.f);
	}
}

void ACar::Drive(float DeltaSeconds, const FVector& Want)
{
	float Off = 0.f;
	bool bBacking = false;
	if (!Want.IsZero())
	{
		Off = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Want.Rotation().Yaw);
		bBacking = FMath::Abs(Off) > 135.f;
		if (bBacking)
		{
			Off = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw + 180.f, Want.Rotation().Yaw);
		}
		const float Aim = bBacking ? -LimanCar::Back : LimanCar::Top * FMath::Max(FMath::Cos(FMath::DegreesToRadians(Off)), 0.25f);
		Speed = FMath::FInterpConstantTo(Speed, Aim, DeltaSeconds, LimanCar::Pull);
	}
	else
	{
		Speed = FMath::FInterpConstantTo(Speed, 0.f, DeltaSeconds, LimanCar::Drag);
	}
	if (FMath::Abs(Speed) < 1.f)
	{
		return;
	}
	// A car cannot turn where it stands. Backing, the wheel works the other way, so that its tail goes where it is pushed.
	const float Most = LimanCar::Turn * FMath::Min(FMath::Abs(Speed) / LimanCar::Grip, 1.f) * DeltaSeconds;
	const FRotator Before = GetActorRotation();
	AddActorWorldRotation(FRotator(0.f, FMath::Clamp(Off, -Most, Most), 0.f));

	const FVector Step = GetActorForwardVector() * Speed * DeltaSeconds;
	const FVector Nose = GetActorLocation() + Step + GetActorForwardVector() * FMath::Sign(Speed) * Hull->GetScaledBoxExtent().X;
	// Only where there is road to roll on: no kerbs higher than a wheel takes, no drops, no water.
	FHitResult Ground;
	float Surface = 0.f;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CarGround), false, this);
	const bool bRoad = GetWorld()->LineTraceSingleByObjectType(Ground, Nose + FVector(0.f, 0.f, 30.f), Nose - FVector(0.f, 0.f, 120.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		&& !Ground.bStartPenetrating && Ground.ImpactNormal.Z > 0.8f
		&& !(AWaterReturnVolume::SurfaceAt(*GetWorld(), Ground.ImpactPoint, Surface) && Ground.ImpactPoint.Z < Surface);
	if (!bRoad)
	{
		Speed = 0.f;
		SetActorRotation(Before);
		return;
	}
	FHitResult Hit;
	AddActorWorldOffset(Step, true, &Hit);
	if (Hit.bStartPenetrating)
	{
		AddActorWorldOffset(FVector(Hit.Normal.X, Hit.Normal.Y, 0.f).GetSafeNormal() * (Hit.PenetrationDepth + 1.f));
		SetActorRotation(Before);
		Speed *= 0.5f;
	}
	else if (Hit.bBlockingHit)
	{
		Speed = 0.f;
	}
	const FVector Here = GetActorLocation();
	if (GetWorld()->LineTraceSingleByObjectType(Ground, Here, Here - FVector(0.f, 0.f, 200.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		SetActorLocation(FVector(Here.X, Here.Y, FMath::FInterpTo(Here.Z, Ground.ImpactPoint.Z + Hull->GetScaledBoxExtent().Z + LimanCar::Clearance, DeltaSeconds, 12.f)));
	}
}

#undef LOCTEXT_NAMESPACE
