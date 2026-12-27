#include "World/Car.h"

#include "Cat/CatCharacter.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "World/WaterReturnVolume.h"

#define LOCTEXT_NAMESPACE "Car"

namespace LimanCar
{
	constexpr float Top = 2000.f;     // cm/s
	constexpr float Back = 550.f;     // cm/s
	constexpr float Pull = 620.f;     // cm/s2
	constexpr float PullBack = 380.f; // cm/s2
	constexpr float Brake = 1500.f;   // cm/s2
	constexpr float Drag = 330.f;     // cm/s2, when the throttle is let go
	constexpr float Base = 210.f;     // cm between the axles
	constexpr float Track = 135.f;    // cm between the wheels of an axle
	constexpr float Round = 29.f;     // cm, the radius of a wheel
	constexpr float MostWheel = 34.f; // degrees
	constexpr float Grip = 1150.f;    // cm/s2 sideways. At speed the wheel turns no further than the tires hold.
	constexpr float WheelRate = 95.f; // degrees/s
	constexpr float Steepest = 0.68f; // the ground's normal, upwards
}

ACar::ACar()
{
	Prompt = LOCTEXT("Get", "Get in the car");
	Near = 280.f;
	Seat = FVector(-38.f, -30.f, 24.f);
	ViewAway = 260.f;
	ViewUp = 55.f;
	Hull->SetBoxExtent(FVector(165.f, 75.f, 26.f));
	Body->SetRelativeLocation(FVector(0.f, 0.f, -RideHeight));
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Wheels[Index] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wheel%d"), Index));
		Wheels[Index]->SetupAttachment(Hull);
		Wheels[Index]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheels[Index]->SetRelativeLocation(FVector(Index < 2 ? LimanCar::Base / 2.f : -LimanCar::Base / 2.f, Index % 2 ? LimanCar::Track / 2.f : -LimanCar::Track / 2.f, LimanCar::Round - RideHeight));
	}
	Helm = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Helm"));
	Helm->SetupAttachment(Body);
	Helm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Helm->SetRelativeLocationAndRotation(FVector(14.f, -30.f, 86.f), FRotator(-28.f, 0.f, 0.f));
}

void ACar::BeginPlay()
{
	Super::BeginPlay();
	for (UStaticMeshComponent* One : Wheels)
	{
		One->SetStaticMesh(WheelMesh);
	}
	Helm->SetStaticMesh(HelmMesh);
	Rest();
}

void ACar::Tell(const FGameplayTag& Tag)
{
	if (const UGameInstance* Instance = GetGameInstance())
	{
		FLimanGameEvent Event;
		Event.Tag = Tag;
		Event.Instigator = GetRider();
		Event.Target = this;
		Event.Location = GetActorLocation();
		Instance->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
	}
}

void ACar::Boarded()
{
	Tell(LimanTags::World_Event_OtherMusic_Began);
	if (Song)
	{
		if (!Radio)
		{
			Radio = UGameplayStatics::CreateSound2D(this, Song, 1.f, 1.f, 0.f, nullptr, false, false);
		}
		if (Radio)
		{
			Radio->SetVolumeMultiplier(FMath::Max(ULimanSettings::Get().GetMusicGain(), 0.0001f));
			Radio->FadeIn(0.5f, 1.f);
		}
	}
}

void ACar::Left()
{
	Tell(LimanTags::World_Event_OtherMusic_Over);
	if (Radio)
	{
		Radio->FadeOut(0.5f, 0.f);
	}
}

bool ACar::Under(const FVector& Place, FHitResult& OutHit) const
{
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CarGround), false, this);
	return GetWorld()->LineTraceSingleByObjectType(OutHit, Place + FVector(0.f, 0.f, 70.f), Place - FVector(0.f, 0.f, 190.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		&& !OutHit.bStartPenetrating;
}

bool ACar::Footing(FVector& OutPlace, FRotator& OutTurn) const
{
	const FTransform Here = GetActorTransform();
	float High[4];
	for (int32 Index = 0; Index < 4; ++Index)
	{
		FHitResult Hit;
		if (!Under(Here.TransformPosition(FVector(Index < 2 ? LimanCar::Base / 2.f : -LimanCar::Base / 2.f, Index % 2 ? LimanCar::Track / 2.f : -LimanCar::Track / 2.f, 0.f)), Hit))
		{
			return false;
		}
		High[Index] = Hit.ImpactPoint.Z;
	}
	OutPlace = Here.GetLocation();
	OutPlace.Z = (High[0] + High[1] + High[2] + High[3]) / 4.f + RideHeight;
	OutTurn.Yaw = Here.Rotator().Yaw;
	OutTurn.Pitch = FMath::RadiansToDegrees(FMath::Atan2((High[0] + High[1] - High[2] - High[3]) / 2.f, LimanCar::Base));
	OutTurn.Roll = FMath::RadiansToDegrees(FMath::Atan2((High[0] + High[2] - High[1] - High[3]) / 2.f, LimanCar::Track));
	return true;
}

void ACar::Rest()
{
	FVector Place;
	FRotator Turn;
	if (Footing(Place, Turn))
	{
		SetActorLocationAndRotation(Place, Turn);
	}
}

void ACar::Drive(float DeltaSeconds, const FVector2D& Push)
{
	const float Before = Speed;
	const bool bAgainst = Push.Y * Speed < 0.f && FMath::Abs(Speed) > 15.f;
	if (FMath::Abs(Push.Y) < 0.1)
	{
		Speed = FMath::FInterpConstantTo(Speed, 0.f, DeltaSeconds, LimanCar::Drag);
	}
	else if (bAgainst)
	{
		Speed = FMath::FInterpConstantTo(Speed, 0.f, DeltaSeconds, LimanCar::Brake * FMath::Abs(Push.Y));
	}
	else
	{
		Speed = FMath::FInterpConstantTo(Speed, Push.Y > 0.0 ? LimanCar::Top * Push.Y : LimanCar::Back * Push.Y, DeltaSeconds, Push.Y > 0.0 ? LimanCar::Pull : LimanCar::PullBack);
	}

	const float Holds = FMath::RadiansToDegrees(FMath::Atan(LimanCar::Grip * LimanCar::Base / FMath::Max(FMath::Square(Speed), 1.f)));
	Wheel = FMath::FInterpConstantTo(Wheel, Push.X * FMath::Min(LimanCar::MostWheel, Holds), DeltaSeconds, LimanCar::WheelRate);
	Show(DeltaSeconds, (Speed - Before) / FMath::Max(DeltaSeconds, 0.001f));
	if (FMath::Abs(Speed) < 1.f)
	{
		return;
	}

	// The front wheels lead, the back wheels follow. So a car that stands does not turn, and one that backs swings its tail.
	const FRotator Turn = GetActorRotation();
	SetActorRotation(FRotator(Turn.Pitch, Turn.Yaw + FMath::RadiansToDegrees(Speed / LimanCar::Base * FMath::Tan(FMath::DegreesToRadians(Wheel)) * DeltaSeconds), Turn.Roll));

	// Only where there is something to roll on: no drops, no cliffs, no water.
	const FVector Step = GetActorForwardVector() * Speed * DeltaSeconds;
	const FVector Nose = GetActorLocation() + Step + GetActorForwardVector() * FMath::Sign(Speed) * (Hull->GetScaledBoxExtent().X + 8.f);
	FHitResult Ground;
	float Surface = 0.f;
	if (!Under(Nose, Ground) || Ground.ImpactNormal.Z < LimanCar::Steepest || (AWaterReturnVolume::SurfaceAt(*GetWorld(), Ground.ImpactPoint, Surface) && Ground.ImpactPoint.Z < Surface - 12.f))
	{
		Speed = 0.f;
		SetActorRotation(Turn);
		return;
	}

	FHitResult Hit;
	AddActorWorldOffset(Step, true, &Hit);
	if (Hit.bStartPenetrating)
	{
		AddActorWorldOffset(FVector(Hit.Normal.X, Hit.Normal.Y, 0.f).GetSafeNormal() * (Hit.PenetrationDepth + 1.f));
		SetActorRotation(Turn);
		Speed *= 0.5f;
	}
	else if (Hit.bBlockingHit)
	{
		Speed = FMath::Abs(Speed) > 300.f ? Speed * -0.12f : 0.f; // A bump, and it stands.
	}

	FVector Place;
	FRotator Tilt;
	if (Footing(Place, Tilt))
	{
		const FVector Here = GetActorLocation();
		SetActorLocation(FVector(Here.X, Here.Y, FMath::FInterpTo(Here.Z, Place.Z, DeltaSeconds, 16.f)));
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Tilt, DeltaSeconds, 11.f));
	}
}

void ACar::Show(float DeltaSeconds, float Pulled)
{
	Rolled = FMath::Fmod(Rolled + FMath::RadiansToDegrees(Speed * DeltaSeconds / LimanCar::Round), 360.f);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Wheels[Index]->SetRelativeRotation(FRotator(0.f, Index < 2 ? Wheel : 0.f, 0.f).Quaternion() * FRotator(-Rolled, 0.f, 0.f).Quaternion());
	}
	Helm->SetRelativeRotation(FRotator(-28.f, 0.f, 0.f).Quaternion() * FRotator(0.f, 0.f, Wheel * 3.f).Quaternion());
	// It sits on springs.
	Dive = FMath::FInterpTo(Dive, FMath::Clamp(Pulled / 500.f, -2.6f, 1.6f), DeltaSeconds, 5.f);
	Lean = FMath::FInterpTo(Lean, -FMath::Clamp(Speed * Speed / LimanCar::Base * FMath::Tan(FMath::DegreesToRadians(Wheel)) / 450.f, -3.2f, 3.2f), DeltaSeconds, 5.f);
	const float Hum = FMath::Clamp(FMath::Abs(Speed) / 900.f, 0.f, 1.f) * 0.12f * FMath::Sin(GetWorld()->GetTimeSeconds() * 41.f);
	Body->SetRelativeRotation(FRotator(Dive + Hum, 0.f, Lean));
	if (ACatCharacter* Cat = GetRider())
	{
		Cat->StandBack(ViewAway + FMath::Abs(Speed) * 0.05f, ViewUp, FMath::Clamp(Speed / LimanCar::Top, 0.f, 1.f) * 12.f);
	}
}

#undef LOCTEXT_NAMESPACE
