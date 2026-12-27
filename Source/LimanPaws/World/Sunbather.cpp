#include "World/Sunbather.h"

#include "Components/BoxComponent.h"
#include "NPC/HumanPoseComponent.h"

ASunbather::ASunbather()
{
	// The actor is at the ground, under the middle of them. The head is towards -X.
	Bulk = CreateDefaultSubobject<UBoxComponent>(TEXT("Bulk"));
	Bulk->SetBoxExtent(FVector(80.f, 20.f, 9.f));
	Bulk->SetCollisionProfileName(TEXT("BlockAll"));
	Bulk->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	RootComponent = Bulk;
	Person = CreateDefaultSubobject<UHumanPoseComponent>(TEXT("Person"));
	Person->SetupAttachment(Bulk);
	Person->SetRelativeLocationAndRotation(FVector(85.f, 0.f, 2.f), FRotator(90.f, 0.f, 0.f));
}
