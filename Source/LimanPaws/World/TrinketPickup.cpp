#include "World/TrinketPickup.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "Trinket"

ATrinketPickup::ATrinketPickup()
{
	PrimaryActorTick.bCanEverTick = true;
	Reach = CreateDefaultSubobject<USphereComponent>(TEXT("Reach"));
	Reach->InitSphereRadius(15.f);
	Reach->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	RootComponent = Reach;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetupAttachment(Reach);
}

void ATrinketPickup::BeginPlay()
{
	Super::BeginPlay();
	SaveHandle = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->OnSaveReplaced.AddUObject(this, &ATrinketPickup::Refresh);
	Refresh();
}

void ATrinketPickup::EndPlay(const EEndPlayReason::Type Reason)
{
	if (ULimanSaveSubsystem* Save = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>() : nullptr)
	{
		Save->OnSaveReplaced.Remove(SaveHandle);
	}
	Super::EndPlay(Reason);
}

void ATrinketPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Turning and bobbing, so it catches the eye.
	constexpr float TurnSpeed = 70.f; // degrees/s
	Mesh->AddLocalRotation(FRotator(0.f, TurnSpeed * DeltaSeconds, 0.f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 3.f * FMath::Sin(GetGameTimeSinceCreation() * 2.f)));
}

bool ATrinketPickup::CanInteract(const AActor* By) const
{
	return !IsTaken();
}

FText ATrinketPickup::GetPrompt() const
{
	return LOCTEXT("Take", "Take trinket");
}

void ATrinketPickup::Interact(AActor* By)
{
	if (IsTaken())
	{
		return;
	}
	ULimanSaveSubsystem* Save = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>();
	Save->Get().CollectedTrinkets.Add(GetSaveName());
	++Save->Get().TrinketsHeld;
	Save->Write();
	Refresh();

	FLimanGameEvent Event;
	Event.Tag = LimanTags::World_Event_Trinket_Collected;
	Event.Instigator = By;
	Event.Target = this;
	Event.Location = GetActorLocation();
	Event.Magnitude = 1.f;
	GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
}

FName ATrinketPickup::GetSaveName() const
{
	return TrinketId.IsNone() ? GetFName() : TrinketId;
}

void ATrinketPickup::Refresh()
{
	const bool bTaken = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Get().CollectedTrinkets.Contains(GetSaveName());
	SetActorHiddenInGame(bTaken);
	SetActorEnableCollision(!bTaken);
}

#undef LOCTEXT_NAMESPACE
