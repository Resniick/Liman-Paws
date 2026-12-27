#include "World/Tunnel.h"

#include "Cat/CatCharacter.h"
#include "Cat/CatMovementComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "World/Ride.h"
#include "World/Traffic.h"

ATunnel::ATunnel()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // After everyone has moved, and before the camera looks.
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATunnel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	constexpr float Reach = 1500.f; // cm past the middle, and to each side of it
	for (TActorIterator<ACatCharacter> Cat(GetWorld()); Cat; ++Cat)
	{
		ARide* Ride = nullptr;
		for (TActorIterator<ARide> Each(GetWorld()); Each && !Ride; ++Each)
		{
			Ride = Each->GetRider() == *Cat ? *Each : nullptr;
		}
		const FVector Place = Ride ? Ride->GetActorLocation() : Cat->GetActorLocation();
		const auto Past = [&](const FTransform& Tunnel) // cm past the middle, or nothing outside of it
		{
			const FVector Seen = (Halfway * Tunnel).InverseTransformPosition(Place);
			return FVector2D(Seen.Y, Seen.Z).GetAbsMax() < Reach && FMath::Abs(Seen.X) < Reach ? Seen.X : 0.0;
		};
		FTransform Change;
		if (Past(AtTheEnd) > 0.0)
		{
			Change = AtTheEnd.Inverse() * AtTheBeginning;
		}
		else if (Past(AtTheBeginning) < 0.0)
		{
			Change = AtTheBeginning.Inverse() * AtTheEnd;
		}
		else
		{
			continue;
		}
		if (Ride)
		{
			Ride->SetActorTransform(Ride->GetActorTransform() * Change, false, nullptr, ETeleportType::TeleportPhysics);
		}
		Cat->Carry(Change);
		for (TActorIterator<ATraffic> Traffic(GetWorld()); Traffic; ++Traffic)
		{
			Traffic->Show(); // All that is seen in the one is now seen in the other.
		}
		Cat->GetCatMovement()->SaveBaseLocation(); // On the roof of a lorry, that has moved as well.
	}
}
