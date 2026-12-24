#include "World/WaterReturnVolume.h"

#include "Components/BoxComponent.h"
#include "Core/LimanSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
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

void AWaterReturnVolume::HandleEntered(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool bFromSweep, const FHitResult& Hit)
{
	ACharacter* Character = Cast<ACharacter>(Other);
	if (!Character || Swimmers.ContainsByPredicate([Character](const FSwimmer& Swimmer) { return Swimmer.Character == Character; }))
	{
		return;
	}
	Swimmers.Add({ Character, PaddleSeconds });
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
			Swimmers.RemoveAtSwap(Index);
			continue;
		}
		Swimmers[Index].Left -= DeltaSeconds;
		if (Swimmers[Index].Left <= 0.f && ARecoveryPoint::Recover(*Character))
		{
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
