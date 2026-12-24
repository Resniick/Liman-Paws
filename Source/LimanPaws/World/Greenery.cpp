#include "World/Greenery.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"

AGreenery::AGreenery()
{
	Plants = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Plants"));
	Plants->SetMobility(EComponentMobility::Static);
	Plants->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName); // The cat walks through grass and under bushes.
	Plants->NumCustomDataFloats = 2;
	RootComponent = Plants;
}
