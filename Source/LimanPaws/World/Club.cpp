#include "World/Club.h"

#include "Cat/CatCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Sound/SoundAttenuation.h"

namespace LimanClub
{
	constexpr int32 Lamps = 6;
	constexpr float Ring = 380.f;   // cm from the middle
	constexpr float Hung = 320.f;   // cm up
	constexpr float Heard = 2600.f; // cm, beyond which the music is gone
}

AClub::AClub()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	for (int32 Index = 0; Index < LimanClub::Lamps; ++Index)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Light%d"), Index));
		const float Angle = 2.f * UE_PI * Index / LimanClub::Lamps;
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(FVector(FMath::Cos(Angle) * LimanClub::Ring, FMath::Sin(Angle) * LimanClub::Ring, LimanClub::Hung));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(30.f);
		Light->SetAttenuationRadius(700.f);
		Light->SetCastShadows(false);
		Lights.Add(Light);
	}
}

float AClub::BeatNow(const UWorld& World)
{
	return World.GetTimeSeconds() * Tempo / 60.f;
}

void AClub::BeginPlay()
{
	Super::BeginPlay();
	if (Music)
	{
		Player = NewObject<UAudioComponent>(this);
		Player->SetupAttachment(RootComponent);
		Player->bOverrideAttenuation = true;
		Player->AttenuationOverrides.bAttenuate = true;
		Player->AttenuationOverrides.bSpatialize = false;
		Player->AttenuationOverrides.AttenuationShapeExtents = FVector(Radius);
		Player->AttenuationOverrides.FalloffDistance = LimanClub::Heard - Radius;
		Player->SetSound(Music);
		Player->SetVolumeMultiplier(FMath::Max(ULimanSettings::Get().GetMusicGain(), 0.0001f));
		Player->RegisterComponent();
		Player->Play();
	}
}

void AClub::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Beat = BeatNow(*GetWorld());
	const float Hit = FMath::Exp(-4.f * FMath::Frac(Beat));
	for (int32 Index = 0; Index < Lights.Num(); ++Index)
	{
		const uint8 Hue = static_cast<uint8>((FMath::FloorToInt32(Beat) + Index * 2) * 43);
		Lights[Index]->SetLightColor(FLinearColor::MakeFromHSV8(Hue, 220, 255));
		Lights[Index]->SetIntensity(18.f + 60.f * Hit * ((Index + FMath::FloorToInt32(Beat)) % 2 == 0 ? 1.f : 0.3f));
	}

	const TActorIterator<ACatCharacter> Cat(GetWorld());
	const bool bNow = Cat && FVector::Dist(Cat->GetActorLocation(), GetActorLocation()) < Radius;
	if (bNow != bInside)
	{
		bInside = bNow;
		FLimanGameEvent Event;
		Event.Tag = bNow ? LimanTags::World_Event_OtherMusic_Began : LimanTags::World_Event_OtherMusic_Over;
		Event.Instigator = Cat ? *Cat : nullptr;
		Event.Target = this;
		Event.Location = GetActorLocation();
		GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
	}
}
