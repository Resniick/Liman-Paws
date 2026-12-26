#include "World/FurTufts.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace LimanTufts
{
	constexpr int32 Count = 18;
	constexpr float Lasts = 1.1f;  // seconds
	constexpr float Falls = 160.f; // cm/s2: fur is light
	constexpr float Drag = 3.f;    // 1/s
	const FVector Size(0.022f, 0.006f, 0.006f); // of the engine's ball, which is 100 cm across
}

AFurTufts::AFurTufts()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
	Shape = Ball.Object;
	Paint = Plain.Object;
}

void AFurTufts::Burst(UWorld& World, const FVector& At, const FVector& Toward, const FLinearColor& Color)
{
	AFurTufts* Made = World.SpawnActor<AFurTufts>(At, FRotator::ZeroRotator);
	if (!Made)
	{
		return;
	}
	UMaterialInstanceDynamic* Coat = UMaterialInstanceDynamic::Create(Made->Paint, Made);
	Coat->SetVectorParameterValue(TEXT("Color"), Color);
	for (int32 Index = 0; Index < LimanTufts::Count; ++Index)
	{
		UStaticMeshComponent* Bit = NewObject<UStaticMeshComponent>(Made);
		Bit->SetStaticMesh(Made->Shape);
		Bit->SetMaterial(0, Coat);
		Bit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bit->SetCastShadow(false);
		Bit->SetupAttachment(Made->RootComponent);
		Bit->RegisterComponent();
		Bit->SetWorldScale3D(LimanTufts::Size * FMath::FRandRange(0.7f, 1.5f));
		Bit->SetWorldRotation(FMath::VRand().Rotation());
		Made->Bits.Add(Bit);
		Made->Speeds.Add((FMath::VRand() + Toward * 0.6f + FVector(0.f, 0.f, 0.7f)) * FMath::FRandRange(40.f, 110.f));
	}
}

void AFurTufts::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= LimanTufts::Lasts)
	{
		Destroy();
		return;
	}
	for (int32 Index = 0; Index < Bits.Num(); ++Index)
	{
		Speeds[Index] *= FMath::Max(1.f - LimanTufts::Drag * DeltaSeconds, 0.f);
		Speeds[Index].Z -= LimanTufts::Falls * DeltaSeconds;
		Bits[Index]->AddWorldOffset(Speeds[Index] * DeltaSeconds);
		Bits[Index]->AddWorldRotation(FRotator(200.f * DeltaSeconds, 140.f * DeltaSeconds, 0.f));
	}
}
