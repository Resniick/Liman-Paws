#include "Animals/Butterflies.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace LimanButterflies
{
	constexpr float Speed = 95.f;   // cm/s
	constexpr float Seen = 2500.f;  // cm
	constexpr float Scared = 90.f;  // cm between one that rests and whoever comes
}

AButterflies::AButterflies()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	for (int32 Index = 0; Index < Count * 2; ++Index)
	{
		UStaticMeshComponent* Side = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wing%d"), Index));
		Side->SetupAttachment(RootComponent);
		Side->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Side->SetCastShadow(false);
		Side->SetCullDistance(LimanButterflies::Seen);
		Sides.Add(Side);
	}
}

void AButterflies::Choose(FFly& Fly) const
{
	const FVector2D Off = FMath::RandPointInCircle(Roam);
	Fly.Goal = GetActorLocation() + FVector(Off, FMath::FRandRange(0.25f, 1.f) * High);
}

void AButterflies::BeginPlay()
{
	Super::BeginPlay();
	Flies.SetNum(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Choose(Flies[Index]);
		Flies[Index].Place = Flies[Index].Goal;
		Flies[Index].Beat = FMath::FRandRange(0.f, UE_TWO_PI);
		Choose(Flies[Index]);
		if (!Wings.IsEmpty())
		{
			Sides[Index * 2]->SetStaticMesh(Wings[Index % Wings.Num()]);
			Sides[Index * 2 + 1]->SetStaticMesh(Wings[Index % Wings.Num()]);
		}
	}
}

void AButterflies::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Who = Player ? Player->GetActorLocation() : FVector(UE_BIG_NUMBER);
	const bool bFar = FVector::Dist(Who, GetActorLocation()) > LimanButterflies::Seen + Roam;
	SetActorTickInterval(bFar ? 0.5f : 0.f);
	if (bFar)
	{
		return;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FFly& Fly = Flies[Index];
		const bool bScared = FVector::DistSquared(Who, Fly.Place) < FMath::Square(LimanButterflies::Scared);
		if (Fly.Rest > 0.f && !bScared)
		{
			Fly.Rest -= DeltaSeconds;
			Fly.Way = FVector::ZeroVector;
		}
		else
		{
			if (bScared && Fly.Rest > 0.f)
			{
				Fly.Rest = 0.f;
				Choose(Fly);
			}
			const FVector To = Fly.Goal - Fly.Place;
			if (To.SizeSquared() < 100.f)
			{
				Fly.Rest = FMath::FRand() < 0.4f ? FMath::FRandRange(1.5f, 5.f) : 0.f;
				Choose(Fly);
			}
			// It never flies straight.
			const FVector Swerves(FMath::Sin(Fly.Beat * 0.23f), FMath::Cos(Fly.Beat * 0.17f), 0.9f * FMath::Sin(Fly.Beat * 0.41f));
			Fly.Way = FMath::VInterpTo(Fly.Way, (To.GetSafeNormal() + Swerves * 0.9f) * LimanButterflies::Speed, DeltaSeconds, 3.f);
			Fly.Place += Fly.Way * DeltaSeconds;
		}
		Fly.Beat += DeltaSeconds * (Fly.Rest > 0.f ? 2.2f : 34.f);
		const float Open = Fly.Rest > 0.f ? 62.f + 20.f * FMath::Sin(Fly.Beat) : 12.f + 55.f * FMath::Sin(Fly.Beat);
		const FQuat Heading = FRotator(12.f, Fly.Way.IsNearlyZero(1.f) ? Sides[Index * 2]->GetComponentRotation().Yaw : Fly.Way.Rotation().Yaw, 0.f).Quaternion();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			// Raised about the line of its body. The left wing is the right one mirrored.
			const FQuat Raised = Heading * FRotator(0.f, 0.f, (Side ? -1.f : 1.f) * Open).Quaternion();
			Sides[Index * 2 + Side]->SetWorldTransform(FTransform(Raised, Fly.Place, FVector(1.f, Side ? 1.f : -1.f, 1.f)));
		}
	}
}
