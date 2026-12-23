#include "World/RecoveryPoint.h"

#include "Components/SceneComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

ARecoveryPoint::ARecoveryPoint()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

bool ARecoveryPoint::Recover(ACharacter& Character)
{
	const ARecoveryPoint* Nearest = nullptr;
	double NearestDistance = TNumericLimits<double>::Max();
	for (TActorIterator<ARecoveryPoint> It(Character.GetWorld()); It; ++It)
	{
		const double Distance = FVector::DistSquared2D(It->GetActorLocation(), Character.GetActorLocation());
		if (Distance < NearestDistance)
		{
			Nearest = *It;
			NearestDistance = Distance;
		}
	}
	if (!Nearest)
	{
		return false;
	}

	const FVector Where = Nearest->GetActorLocation();
	const FRotator Facing(0.f, Nearest->GetActorRotation().Yaw, 0.f);
	if (!Character.TeleportTo(Where, Facing))
	{
		Character.TeleportTo(Where, Facing, false, /*bNoCheck*/ true); // Someone is standing there. Squeeze in.
	}
	Character.GetCharacterMovement()->StopMovementImmediately();
	Character.GetCharacterMovement()->SetMovementMode(MOVE_Falling); // Down onto the ground, whatever it was doing before.
	if (AController* Controller = Character.GetController())
	{
		Controller->SetControlRotation(Facing);
	}
	return true;
}
