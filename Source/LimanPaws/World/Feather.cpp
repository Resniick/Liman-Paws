#include "World/Feather.h"

#include "Components/StaticMeshComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

AFeather::AFeather()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetupAttachment(RootComponent);
}

void AFeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Body->AddLocalRotation(FRotator(0.f, 60.f * DeltaSeconds, 0.f));
	Body->SetRelativeLocation(FVector(0.f, 0.f, 20.f * FMath::Sin(GetGameTimeSinceCreation() * 1.3f)));
}

void AFeather::Take(AActor* By)
{
	if (bTaken)
	{
		return;
	}
	bTaken = true;
	SetActorHiddenInGame(true);

	FLimanGameEvent Event;
	Event.Tag = EventTag;
	Event.Instigator = By;
	Event.Target = this;
	Event.Location = GetActorLocation();
	Event.Magnitude = 1.f;
	GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
}

void AFeather::Return()
{
	bTaken = false;
	SetActorHiddenInGame(false);
}
