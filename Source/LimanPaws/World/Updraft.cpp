#include "World/Updraft.h"

#include "Components/SceneComponent.h"
#include "EngineUtils.h"

AUpdraft::AUpdraft()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

bool AUpdraft::IsAt(const UWorld& World, const FVector& Place)
{
	for (TActorIterator<AUpdraft> It(&World); It; ++It)
	{
		const FVector Off = Place - It->GetActorLocation();
		if (Off.Size2D() < It->Radius && Off.Z >= 0.f && Off.Z < It->Height)
		{
			return true;
		}
	}
	return false;
}
