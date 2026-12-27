#include "Animals/DancingCat.h"

#include "Cat/CatPoseComponent.h"
#include "Engine/World.h"
#include "World/Club.h"

ADancingCat::ADancingCat()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Pose = CreateDefaultSubobject<UCatPoseComponent>(TEXT("Pose"));
	Pose->SetupAttachment(RootComponent);
}

FCatDance ADancingCat::Move(float Beat, int32 Style)
{
	// The actor is at its feet. Each style starts on another beat.
	const float Own = Beat + Style % 2;
	const float Within = FMath::Frac(Beat);
	const float Swing = FMath::Sin(UE_PI * Within);
	FCatDance Dance;
	Dance.Height = 8.f * Swing;
	Dance.Paw = FMath::FloorToInt32(Own) % 2 == 0 ? Swing : 0.f;
	Dance.Rear = Style % 3 == 2 && FMath::FloorToInt32(Beat / 4.f) % 2 == 1 ? 0.6f * Swing : 0.f;
	Dance.Turn = (20.f + 8.f * (Style % 3)) * FMath::Sin(UE_PI * (Beat + Style) / 2.f);
	return Dance;
}

void ADancingCat::BeginPlay()
{
	Super::BeginPlay();
	Yaw = GetActorRotation().Yaw;
	Pose->bSits = bDisc;
}

void ADancingCat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FCatDance Dance = Move(AClub::BeatNow(*GetWorld()), Style);
	Pose->Act(0.f, 0.f, Dance.Paw, false, bDisc ? 0.f : Dance.Rear);
	if (!bDisc)
	{
		Pose->SetRelativeLocation(FVector(0.f, 0.f, Dance.Height));
		SetActorRotation(FRotator(0.f, Yaw + Dance.Turn, 0.f));
	}
}
