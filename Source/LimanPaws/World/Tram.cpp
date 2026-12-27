#include "World/Tram.h"

#include "Algo/BinarySearch.h"
#include "Components/StaticMeshComponent.h"
#include "Core/LimanSettings.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"

namespace LimanTram
{
	constexpr float Town = 450.f;       // cm/s
	constexpr float Bogies = 250.f;     // cm from its middle to where it turns on its wheels, at either end
	constexpr float Sideways = 230.f;   // cm/s2 in a bend, which standing passengers put up with
	constexpr float Gap = 130.f;        // cm it keeps from someone on the rails
	constexpr float Sees = 1500.f;      // cm
	constexpr float BellPause = 2.5f;   // seconds
	constexpr float Heard = 4500.f;     // cm
	constexpr float Creep = 25.f;       // cm/s, the last bit up to a stop
}

ATram::ATram()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionProfileName(TEXT("BlockAll")); // As solid as the ground, for paws, eyes and jumps.
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	RootComponent = Body;
}

void ATram::BeginPlay()
{
	Super::BeginPlay();
	Hearing = NewObject<USoundAttenuation>(this);
	Hearing->Attenuation.AttenuationShapeExtents = FVector(400.f);
	Hearing->Attenuation.FalloffDistance = LimanTram::Heard;
	Far.Reset();
	Bends.Reset();
	for (int32 Index = 0; Index < Route.Num(); ++Index)
	{
		Far.Add(Index ? Far[Index - 1] + FVector::Dist(Route[Index - 1], Route[Index]) : 0.f);
		float Limit = Limits.IsValidIndex(Index) ? Limits[Index] : LimanTram::Town;
		if (Index > 0 && Index + 1 < Route.Num())
		{
			const FVector In = Route[Index] - Route[Index - 1], Out = Route[Index + 1] - Route[Index];
			const float Turn = FMath::Acos(FMath::Clamp(FVector::DotProduct(In.GetSafeNormal2D(), Out.GetSafeNormal2D()), -1.0, 1.0));
			const float Radius = (In.Size2D() + Out.Size2D()) / 2.f / FMath::Max(Turn, 0.001f);
			Limit = FMath::Min(Limit, FMath::Max(FMath::Sqrt(LimanTram::Sideways * Radius), 120.f));
		}
		Bends.Add(Limit);
	}
	if (Stops.Num() > 0 && Route.IsValidIndex(Stops[0]))
	{
		At = Far[Stops[0]];
		Place();
	}
}

FVector ATram::PointAt(float Distance) const
{
	int32 Next = Algo::UpperBound(Far, Distance);
	Next = FMath::Clamp(Next, 1, Route.Num() - 1);
	const float Long = FMath::Max(Far[Next] - Far[Next - 1], 1.f);
	return Route[Next - 1] + (Route[Next] - Route[Next - 1]) * ((Distance - Far[Next - 1]) / Long); // Past the ends, straight on.
}

float ATram::Allowed() const
{
	const float Left = FMath::Max((Far[Stops[Target]] - At) * Way, 0.f);
	float Most = FMath::Sqrt(2.f * Acceleration * Left);
	int32 Index = Algo::UpperBound(Far, At) - (Way > 0 ? 0 : 1);
	const float Sight = FMath::Square(Speed) / (2.f * Acceleration) + 400.f;
	for (; Bends.IsValidIndex(Index); Index += Way)
	{
		const float Away = FMath::Max(FMath::Abs(Far[Index] - At) - Half, 0.f);
		if (Away > Sight)
		{
			break;
		}
		Most = FMath::Min(Most, FMath::Sqrt(FMath::Square(Bends[Index]) + 2.f * Acceleration * Away));
	}
	return Most;
}

float ATram::Clear() const
{
	const float Sight = FMath::Min(FMath::Square(Speed) / (2.f * Brake) + LimanTram::Gap + 250.f, LimanTram::Sees);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(TramAhead), false, this);
	for (float Away = 70.f; Away < Sight; Away += 90.f)
	{
		TArray<FOverlapResult> Found;
		GetWorld()->OverlapMultiByObjectType(Found, PointAt(At + Way * (Half + Away)) + FVector(0.f, 0.f, 75.f), FQuat::Identity,
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(85.f), Query);
		if (!Found.IsEmpty())
		{
			return Away;
		}
	}
	return UE_BIG_NUMBER;
}

void ATram::Ring()
{
	if (Bell && SinceBell > LimanTram::BellPause)
	{
		SinceBell = 0.f;
		UGameplayStatics::PlaySoundAtLocation(this, Bell, GetActorLocation() + FVector(0.f, 0.f, 200.f), ULimanSettings::Get().GetEffectsGain(), 1.f, 0.f, Hearing);
	}
}

void ATram::Place()
{
	const FVector Front = PointAt(At + LimanTram::Bogies), Back = PointAt(At - LimanTram::Bogies);
	SetActorLocationAndRotation((Front + Back) / 2.f, (Front - Back).Rotation());
}

void ATram::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceBell += DeltaSeconds;
	if (Far.Num() < 2 || Stops.Num() < 2)
	{
		return;
	}
	if (Waiting > 0.f)
	{
		Waiting -= DeltaSeconds;
		if (Waiting <= 0.f)
		{
			Way = Target == 0 ? 1 : Target == Stops.Num() - 1 ? -1 : Way;
			Target += Way;
			Ring();
		}
		return;
	}

	float Most = Allowed();
	const float Free = Clear();
	if (Free < UE_BIG_NUMBER)
	{
		Most = FMath::Min(Most, FMath::Sqrt(2.f * Brake * FMath::Max(Free - LimanTram::Gap, 0.f)));
		Ring();
	}
	else
	{
		Most = FMath::Max(Most, LimanTram::Creep);
	}
	Speed = Most > Speed ? FMath::Min(Speed + Acceleration * DeltaSeconds, Most) : FMath::Max(Speed - Brake * 1.6f * DeltaSeconds, Most);

	const float Stop = Far[Stops[Target]];
	At += Way * Speed * DeltaSeconds;
	if ((Stop - At) * Way <= 0.5f)
	{
		At = Stop;
		Speed = 0.f;
		Waiting = Wait;
	}
	Place();
}
