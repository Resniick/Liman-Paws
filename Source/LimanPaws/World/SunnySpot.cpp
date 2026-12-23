#include "World/SunnySpot.h"

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"

ASunnySpot::ASunnySpot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetMobility(EComponentMobility::Static);
	Mesh->SetCollisionProfileName(TEXT("BlockAll")); // Counts as ground, for walking as well as for where paws go.
	RootComponent = Mesh;
}

bool ASunnySpot::Contains(const FVector& Place) const
{
	constexpr float Height = 60.f; // cm
	const FVector Away = Place - GetActorLocation();
	return Away.SizeSquared2D() < Radius * Radius && FMath::Abs(Away.Z) < Height;
}

const ASunnySpot* ASunnySpot::FindAt(const UWorld* World, const FVector& Place)
{
	for (TActorIterator<ASunnySpot> It(World); It; ++It)
	{
		if (It->Contains(Place))
		{
			return *It;
		}
	}
	return nullptr;
}

void ASunnySpot::BeginPlay()
{
	Super::BeginPlay();
	LoafHandle = GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Subscribe(LimanTags::Cat_Action_Loaf,
		FOnLimanEvent::FDelegate::CreateUObject(this, &ASunnySpot::HandleLoaf));
}

void ASunnySpot::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameEventSubsystem* Events = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameEventSubsystem>() : nullptr)
	{
		Events->Unsubscribe(LoafHandle);
	}
	Super::EndPlay(Reason);
}

void ASunnySpot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UCatBehaviorComponent* Here = nullptr;
	for (TActorIterator<ACatCharacter> It(GetWorld()); It; ++It)
	{
		if (Contains(It->GetActorLocation()))
		{
			Here = It->GetBehavior();
		}
	}
	if (Guest.IsValid() && Guest != Here)
	{
		Guest->bComfortable = false;
	}
	Guest = Here;
	if (Here)
	{
		Here->bComfortable = true;
	}
	bResting &= Here && Here->GetCurrentAction() == ECatAction::Loaf;
}

void ASunnySpot::HandleLoaf(const FLimanGameEvent& Event)
{
	if (bResting || !Contains(Event.Location))
	{
		return;
	}
	bResting = true;
	FLimanGameEvent Rested = Event;
	Rested.Tag = EventTag;
	Rested.Target = this;
	Rested.Magnitude = 1.f;
	GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast(Rested);
}
