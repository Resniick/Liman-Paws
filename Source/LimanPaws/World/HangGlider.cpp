#include "World/HangGlider.h"

#include "Cat/CatCharacter.h"
#include "Cat/CatMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "World/Feather.h"
#include "World/Updraft.h"
#include "World/WaterReturnVolume.h"

#define LOCTEXT_NAMESPACE "Glider"

namespace LimanGlider
{
	constexpr float Cruise = 900.f;   // cm/s
	constexpr float Dive = 1600.f;    // cm/s
	constexpr float Sink = 150.f;     // cm/s
	constexpr float DiveSink = 600.f; // cm/s
	constexpr float Drag = 0.8f;      // how fast the speed comes to what it is heading for, per second
	constexpr float Updraft = 400.f;  // cm/s
	constexpr float Turn = 60.f;      // degrees/s
	constexpr float Jump = 250.f;     // cm/s, up off the ledge
	constexpr float Catch = 170.f;    // cm, to a feather
}

AHangGlider::AHangGlider()
{
	Prompt = LOCTEXT("Take", "Take the hang glider");
	Seat = FVector(-15.f, 0.f, 0.f);
	Hull->SetBoxExtent(FVector(50.f, 50.f, 28.f));
}

FText AHangGlider::GetPrompt() const
{
	return GetRider() ? LOCTEXT("LetGo", "Let go") : Prompt;
}

void AHangGlider::Boarded()
{
	Home = GetActorTransform();
	Speed = LimanGlider::Cruise;
	Hop = 0.8f;
	bAway = false;
}

void AHangGlider::Left()
{
	bAway = true;
}

void AHangGlider::PutBack()
{
	bAway = false;
	Speed = 0.f;
	SetActorTransform(Home);
	Body->SetRelativeRotation(FRotator::ZeroRotator);
	for (TActorIterator<AFeather> It(GetWorld()); It; ++It)
	{
		It->Return();
	}
}

void AHangGlider::Drive(float DeltaSeconds, const FVector& Want)
{
	ACatCharacter* Cat = GetRider();
	if (!Cat)
	{
		if (bAway)
		{
			PutBack();
		}
		return;
	}

	const bool bDiving = Cat->GetCatMovement()->bWantsToStalk;
	FVector To = Want;
	const FVector Here = GetActorLocation();
	if (!Airspace.IsInside(FVector2D(Here)))
	{
		To = FVector(Airspace.GetCenter() - FVector2D(Here), 0.f).GetSafeNormal();
	}
	float Bank = 0.f;
	if (!To.IsZero())
	{
		const float Off = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, To.Rotation().Yaw);
		const float Most = LimanGlider::Turn * DeltaSeconds;
		AddActorWorldRotation(FRotator(0.f, FMath::Clamp(Off, -Most, Most), 0.f));
		Bank = FMath::Clamp(Off, -30.f, 30.f);
	}
	Speed = FMath::FInterpTo(Speed, bDiving ? LimanGlider::Dive : LimanGlider::Cruise, DeltaSeconds, LimanGlider::Drag);
	Body->SetRelativeRotation(FMath::RInterpTo(Body->GetRelativeRotation(), FRotator(bDiving ? -20.f : 0.f, 0.f, Bank), DeltaSeconds, 3.f));

	float Climb = bDiving ? -LimanGlider::DiveSink : -LimanGlider::Sink;
	if (Hop > 0.f)
	{
		Hop -= DeltaSeconds;
		Climb = LimanGlider::Jump;
	}
	else if (AUpdraft::IsAt(*GetWorld(), Here) && !bDiving)
	{
		Climb = LimanGlider::Updraft;
	}

	for (TActorIterator<AFeather> It(GetWorld()); It; ++It)
	{
		if (!It->IsTaken() && FVector::Dist(It->GetActorLocation(), Here) < LimanGlider::Catch)
		{
			It->Take(Cat);
		}
	}

	FHitResult Hit;
	AddActorWorldOffset((GetActorForwardVector() * Speed + FVector(0.f, 0.f, Climb)) * DeltaSeconds, true, &Hit);
	float Surface = 0.f;
	const bool bWet = AWaterReturnVolume::SurfaceAt(*GetWorld(), GetActorLocation(), Surface) && GetActorLocation().Z - 40.f < Surface;
	if (Hit.bBlockingHit || bWet)
	{
		Cat->GetCatMovement()->bWantsToStalk = false;
		GetOff();
	}
}

#undef LOCTEXT_NAMESPACE
