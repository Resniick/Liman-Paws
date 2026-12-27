#include "Cat/CatTracksComponent.h"

#include "Cat/CatPoseComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "World/Undergrowth.h"
#include "World/WaterReturnVolume.h"

namespace LimanTracks
{
	constexpr float WavesReach = 38.f;   // cm above the water: up to there the sand is wet
	constexpr float Fading = 25.f;       // seconds, at the end
	constexpr float FadeEvery = 0.25f;   // seconds
	const FTransform Nowhere(FQuat::Identity, FVector(0.f, 0.f, -90000.f), FVector(0.001f));
}

UCatTracksComponent::UCatTracksComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCatTracksComponent::BeginPlay()
{
	Super::BeginPlay();
	Pose = GetOwner()->FindComponentByClass<UCatPoseComponent>();
	if (Pose)
	{
		AddTickPrerequisiteComponent(Pose);
	}
	AActor* Ground = GetWorld()->SpawnActor<AActor>();
	Marks = NewObject<UInstancedStaticMeshComponent>(Ground);
	Marks->SetMobility(EComponentMobility::Movable);
	Marks->SetStaticMesh(Print);
	Marks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marks->SetCastShadow(false);
	Marks->bAffectDistanceFieldLighting = false;
	Ground->SetRootComponent(Marks);
	Marks->RegisterComponent();
}

void UCatTracksComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Marks && Marks->GetOwner())
	{
		Marks->GetOwner()->Destroy();
	}
	Super::EndPlay(Reason);
}

void UCatTracksComponent::Press(const FVector& Place)
{
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatTracks), false, GetOwner());
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, Place + FVector(0.f, 0.f, 12.f), Place - FVector(0.f, 0.f, 14.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		|| !Hit.GetActor() || !Hit.GetActor()->ActorHasTag(AUndergrowth::OnlyOn)) // Not on a towel or a plank.
	{
		return;
	}
	const float Yaw = GetOwner()->GetActorRotation().Yaw + FMath::FRandRange(-9.f, 9.f);
	const FQuat Lies = FQuat::FindBetweenNormals(FVector::UpVector, Hit.ImpactNormal) * FRotator(0.f, Yaw, 0.f).Quaternion();
	FPrint Made;
	Made.At = FTransform(Lies, Hit.ImpactPoint, FVector(FMath::FRandRange(0.92f, 1.08f)));
	float Surface = 0.f;
	const bool bWaves = AWaterReturnVolume::SurfaceAt(*GetWorld(), Hit.ImpactPoint, Surface) && Hit.ImpactPoint.Z < Surface + LimanTracks::WavesReach;
	Made.Left = bWaves ? StayInWaves : Stay;

	if (Prints.Num() < Most)
	{
		Prints.Add(Made);
		Marks->AddInstance(Made.At, true);
		return;
	}
	Gone -= Prints[Next].Left <= 0.f ? 1 : 0;
	Prints[Next] = Made;
	Marks->UpdateInstanceTransform(Next, Made.At, true, true, true);
	Next = (Next + 1) % Most;
}

void UCatTracksComponent::Fade(float DeltaTime)
{
	bool bAny = false;
	for (int32 Index = 0; Index < Prints.Num(); ++Index)
	{
		FPrint& Each = Prints[Index];
		if (Each.Left <= 0.f)
		{
			continue;
		}
		Each.Left -= DeltaTime;
		if (Each.Left > LimanTracks::Fading)
		{
			continue;
		}
		// The wind fills it up again: it gets flatter and sinks away.
		bAny = true;
		if (Each.Left <= 0.f)
		{
			++Gone;
			Marks->UpdateInstanceTransform(Index, LimanTracks::Nowhere, true, false, true);
			continue;
		}
		const float Share = FMath::Min(Each.Left / LimanTracks::Fading, 1.f);
		FTransform Now = Each.At;
		Now.SetScale3D(Now.GetScale3D() * FVector(1.f, 1.f, Share));
		Now.AddToTranslation(FVector(0.f, 0.f, -0.35f * (1.f - Share)));
		Marks->UpdateInstanceTransform(Index, Now, true, false, true);
	}
	if (bAny)
	{
		Marks->MarkRenderInstancesDirty();
	}
}

void UCatTracksComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Pose || !Marks)
	{
		return;
	}
	const FCatSteps& Steps = Pose->GetSteps();
	const bool bSwims = Pose->GetInput().Swim > 0.1f;
	for (int32 Paw = 0; Paw < 4; ++Paw)
	{
		const bool bDown = Steps.Paws[Paw].bDown && Pose->GetInput().Air < 0.3f && !bSwims;
		if (bDown && !bWasDown[Paw] && AUndergrowth::IsSand(*GetWorld(), Steps.InTheWorld(Paw)))
		{
			Press(Steps.InTheWorld(Paw));
		}
		bWasDown[Paw] = bDown;
	}
	SinceFade += DeltaTime;
	if (SinceFade >= LimanTracks::FadeEvery)
	{
		Fade(SinceFade);
		SinceFade = 0.f;
	}
}
