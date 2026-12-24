#include "World/WaterReturnVolume.h"

#include "Components/BoxComponent.h"
#include "Core/LimanSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "World/RecoveryPoint.h"

AWaterReturnVolume::AWaterReturnVolume()
{
	PrimaryActorTick.bCanEverTick = true;
	Water = CreateDefaultSubobject<UBoxComponent>(TEXT("Water"));
	Water->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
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

void AWaterReturnVolume::HandleEntered(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool bFromSweep, const FHitResult& Hit)
{
	ACharacter* Character = Cast<ACharacter>(Other);
	if (!Character || Swimmers.ContainsByPredicate([Character](const FSwimmer& Swimmer) { return Swimmer.Character == Character; }))
	{
		return;
	}
	FSwimmer& Swimmer = Swimmers.Add_GetRef({ Character, PaddleSeconds });
	const FVector Here = Character->GetActorLocation();
	const FVector Surface(Here.X, Here.Y, Water->Bounds.GetBox().Max.Z);
	if (SplashLook)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, SplashLook, Surface, FRotator::ZeroRotator, FVector(SplashSize(-Character->GetVelocity().Z)));
	}
	if (PaddleLook)
	{
		Swimmer.Ripples = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, PaddleLook, Surface);
	}
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying); // Held up by the water rather than the ground.
	Character->GetCharacterMovement()->Velocity *= 0.25f;
	if (Splash)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Splash, Character->GetActorLocation(), ULimanSettings::Get().GetEffectsGain());
	}
}

void AWaterReturnVolume::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Surface = Water->Bounds.Origin.Z + Water->Bounds.BoxExtent.Z;
	for (int32 Index = Swimmers.Num() - 1; Index >= 0; --Index)
	{
		ACharacter* Character = Swimmers[Index].Character.Get();
		if (!Character)
		{
			if (UNiagaraComponent* Left = Swimmers[Index].Ripples.Get()) { Left->Deactivate(); }
			Swimmers.RemoveAtSwap(Index);
			continue;
		}
		Swimmers[Index].Left -= DeltaSeconds;
		UNiagaraComponent* Ripples = Swimmers[Index].Ripples.Get();
		if (Ripples)
		{
			Ripples->SetWorldLocation(FVector(Character->GetActorLocation().X, Character->GetActorLocation().Y, Surface));
		}
		if (Swimmers[Index].Left <= 0.f && ARecoveryPoint::Recover(*Character))
		{
			if (Ripples)
			{
				Ripples->Deactivate(); // What is there already spreads out and fades.
			}
			Swimmers.RemoveAtSwap(Index);
			continue;
		}

		// Bob at the surface, with the head above it.
		constexpr float Depth = 6.f; // cm
		const float Wanted = Surface - Depth + 2.f * FMath::Sin(GetGameTimeSinceCreation() * 8.f);
		FVector& Velocity = Character->GetCharacterMovement()->Velocity;
		Velocity.Z = FMath::Clamp((Wanted - Character->GetActorLocation().Z) * 8.f, -250.f, 250.f);
	}
}
