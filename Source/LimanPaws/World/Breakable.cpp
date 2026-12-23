#include "World/Breakable.h"

#include "Cat/CatCharacter.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSettings.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

ABreakable::ABreakable()
{
	GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Rest = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rest"));
	Rest->SetupAttachment(GetStaticMeshComponent());
	Rest->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rest->SetUsingAbsoluteLocation(true);
	Rest->SetUsingAbsoluteRotation(true);
	Rest->SetUsingAbsoluteScale(true);
	Rest->SetVisibility(false);
}

void ABreakable::BeginPlay()
{
	Super::BeginPlay();
	OnActorHit.AddUniqueDynamic(this, &ABreakable::HandleHit);
	SetUp();
}

void ABreakable::SetUp()
{
	Place = GetActorTransform();
	bBroken = false;
	UStaticMeshComponent* Body = GetStaticMeshComponent();
	Body->SetCollisionProfileName(TEXT("PhysicsActor"));
	Body->SetNotifyRigidBodyCollision(true);
	Body->SetVisibility(true);
	if (Body->GetStaticMesh())
	{
		Body->SetSimulatePhysics(true);
		Body->PutAllRigidBodiesToSleep(); // Until the cat touches it.
	}
}

void ABreakable::HandleHit(AActor* Me, AActor* Other, FVector Push, const FHitResult& Hit)
{
	if (!bBroken && Place.GetLocation().Z - GetActorLocation().Z > BreakingFall)
	{
		Break(Hit.ImpactPoint);
	}
}

void ABreakable::Break(const FVector& Ground)
{
	bBroken = true;
	UStaticMeshComponent* Body = GetStaticMeshComponent();
	Body->SetVisibility(false);
	Body->SetSimulatePhysics(false);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rest->SetStaticMesh(Pieces);
	Rest->SetWorldLocationAndRotation(Ground, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f));
	Rest->SetVisibility(true);
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Ground, ULimanSettings::Get().GetEffectsGain());
	}
	GetWorldTimerManager().SetTimer(Wait, this, &ABreakable::TryToReturn, BackAfter);

	if (const UGameInstance* Game = GetGameInstance())
	{
		FLimanGameEvent Event;
		Event.Tag = EventTag;
		Event.Target = this;
		Event.Location = Ground;
		Event.Magnitude = 1.f;
		Game->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
	}
}

void ABreakable::TryToReturn()
{
	for (TActorIterator<ACatCharacter> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), Place.GetLocation()) < BackDistance)
		{
			constexpr float LookAgainAfter = 3.f; // seconds
			GetWorldTimerManager().SetTimer(Wait, this, &ABreakable::TryToReturn, LookAgainAfter);
			return;
		}
	}
	Rest->SetVisibility(false);
	SetActorTransform(Place, false, nullptr, ETeleportType::ResetPhysics);
	SetUp();
}
