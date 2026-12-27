#include "World/WaterReturnVolume.h"

#include "Components/BoxComponent.h"
#include "Core/LimanSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "World/Swell.h"

AWaterReturnVolume::AWaterReturnVolume()
{
	Water = CreateDefaultSubobject<UBoxComponent>(TEXT("Water"));
	Water->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
	Water->SetCollisionResponseToAllChannels(ECR_Ignore); // Water stops nothing: it only notices who goes in.
	Water->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Water->OnComponentBeginOverlap.AddDynamic(this, &AWaterReturnVolume::HandleEntered);
	RootComponent = Water;
}

bool AWaterReturnVolume::IsBelow(const UWorld& World, const FVector& Place, const AActor* Look)
{
	for (TActorIterator<AWaterReturnVolume> It(&World); It; ++It)
	{
		const FBox Box = It->Water->Bounds.GetBox();
		if (Place.Z > Box.Max.Z && Box.IsInsideXY(Place))
		{
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(WaterBelow), false, Look);
			return !World.LineTraceTestByObjectType(Place, FVector(Place.X, Place.Y, Box.Max.Z), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
		}
	}
	return false;
}

bool AWaterReturnVolume::Covers(const UWorld& World, const FVector& Place)
{
	for (TActorIterator<AWaterReturnVolume> It(&World); It; ++It)
	{
		if (It->Water->Bounds.GetBox().IsInsideOrOn(Place))
		{
			return true;
		}
	}
	return false;
}

float AWaterReturnVolume::SplashSize(float FallSpeed)
{
	return FMath::GetMappedRangeValueClamped(FVector2f(0.f, 450.f), FVector2f(0.55f, 1.f), FallSpeed) + FMath::GetMappedRangeValueClamped(FVector2f(450.f, 1200.f), FVector2f(0.f, 0.5f), FallSpeed);
}

const AWaterReturnVolume* AWaterReturnVolume::At(const UWorld& World, const FVector& Place)
{
	for (TActorIterator<AWaterReturnVolume> It(&World); It; ++It)
	{
		if (It->Water->Bounds.GetBox().IsInsideOrOn(Place))
		{
			return *It;
		}
	}
	return nullptr;
}

bool AWaterReturnVolume::SurfaceAt(const UWorld& World, const FVector& Place, float& OutSurface)
{
	for (TActorIterator<AWaterReturnVolume> It(&World); It; ++It)
	{
		const FBox Box = It->Water->Bounds.GetBox();
		// A cat that floats is partly above it, and a wave lifts it higher.
		if (Box.IsInsideXY(Place) && Place.Z > Box.Min.Z && Place.Z < Box.Max.Z + (It->bWaves ? 75.f : 25.f))
		{
			OutSurface = Box.Max.Z;
			return true;
		}
	}
	return false;
}

float AWaterReturnVolume::WaveAt(const UWorld& World, const FVector& Place, float InSeconds)
{
	for (TActorIterator<AWaterReturnVolume> It(&World); It; ++It)
	{
		if (It->bWaves && It->Water->Bounds.GetBox().IsInsideXY(Place))
		{
			return LimanSwell::HeightAt(FVector2D(Place), World.GetTimeSeconds() + InSeconds);
		}
	}
	return 0.f;
}

void AWaterReturnVolume::HandleEntered(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool bFromSweep, const FHitResult& Hit)
{
	const ACharacter* Character = Cast<ACharacter>(Other);
	if (!Character)
	{
		return;
	}
	const FVector Here = Character->GetActorLocation();
	const FVector Surface(Here.X, Here.Y, Water->Bounds.GetBox().Max.Z);
	if (SplashLook)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, SplashLook, Surface, FRotator::ZeroRotator, FVector(SplashSize(-Character->GetVelocity().Z)));
	}
	if (Splash)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Splash, Here, ULimanSettings::Get().GetEffectsGain());
	}
}
