#include "World/Traffic.h"

#include "Algo/BinarySearch.h"
#include "Cat/CatCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/LimanSettings.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "World/Car.h"

namespace LimanTraffic
{
	constexpr float Pull = 260.f;       // cm/s2
	constexpr float Brake = 420.f;      // cm/s2, as one brakes for what one has seen coming
	constexpr float Hardest = 2400.f;   // cm/s2, for a cat that jumps out
	constexpr float Gap = 230.f;        // cm between two that stand
	constexpr float Headway = 0.7f;     // seconds behind the one in front
	constexpr float Sees = 6000.f;      // cm
	constexpr float Aside = 190.f;      // cm/s sideways when changing lanes
	constexpr float Behind = 1500.f;    // cm that must be free behind, to move over
	constexpr float Axles = 0.62f;      // of its half length, from its middle to where it stands on the road
	constexpr float Patience = 1.6f;    // seconds before the horn
	constexpr float HornPause = 4.f;    // seconds
	constexpr float HeardFrom = 3600.f; // cm
	constexpr int32 HumCount = 5;       // of the nearest are heard
	constexpr float Half = 860.f;       // cm from the middle to the edge of the road
}

ATraffic::ATraffic()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATraffic::BeginPlay()
{
	Super::BeginPlay();
	if (!Route.IsValidIndex(Begin) || !Route.IsValidIndex(End) || End <= Begin || Kinds.IsEmpty())
	{
		return;
	}
	Far.Reset();
	for (int32 Index = 0; Index < Route.Num(); ++Index)
	{
		Far.Add(Index ? Far[Index - 1] + FVector::Dist(Route[Index - 1], Route[Index]) : 0.f);
	}
	const float First = Far[Begin];
	for (float& One : Far)
	{
		One -= First;
	}
	Round = Far[End];

	Hearing = NewObject<USoundAttenuation>(this);
	Hearing->Attenuation.AttenuationShapeExtents = FVector(250.f);
	Hearing->Attenuation.FalloffDistance = LimanTraffic::HeardFrom;

	// The same traffic every time, so that what is tried out can be tried again.
	FRandomStream Dice(2026);
	float All = 0.f;
	for (const FTrafficKind& Kind : Kinds)
	{
		All += Kind.Share;
	}
	int32 Rows[2][2] = {};
	for (int32 Index = 0; Index < Count; ++Index)
	{
		float Drawn = Dice.FRand() * All;
		const FTrafficKind* Kind = &Kinds[0];
		for (const FTrafficKind& Each : Kinds)
		{
			Kind = &Each;
			if ((Drawn -= Each.Share) <= 0.f) { break; }
		}
		if (!Kind->Mesh)
		{
			continue;
		}
		UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(this);
		Body->SetMobility(EComponentMobility::Movable);
		Body->SetStaticMesh(Kind->Mesh);
		Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Body->SetGenerateOverlapEvents(false);
		Body->SetUsingAbsoluteLocation(true);
		Body->SetUsingAbsoluteRotation(true);
		Body->SetupAttachment(RootComponent);
		Body->RegisterComponent();
		if (!Kind->Colors.IsEmpty())
		{
			const FLinearColor& Color = Kind->Colors[Dice.RandHelper(Kind->Colors.Num())];
			Body->SetCustomPrimitiveDataVector4(0, FVector4(Color.R, Color.G, Color.B, 1.f));
		}
		Bodies.Add(Body);

		FVehicle& One = Vehicles.AddDefaulted_GetRef();
		const FBoxSphereBounds Size = Kind->Mesh->GetBounds();
		One.Body = Body;
		One.Half = Size.BoxExtent.X;
		One.Wide = Size.BoxExtent.Y;
		One.bOvertakes = Kind->bOvertakes;
		One.Way = Index % 2 ? -1 : 1;
		One.Lane = One.bOvertakes && Dice.FRand() < 0.45f ? 0 : 1;
		One.Likes = Kind->Speed * Dice.FRandRange(0.9f, 1.12f) * (One.Lane ? 1.f : 1.12f);
		One.Speed = One.Likes;
		One.Aside = Lanes[One.Lane];
		One.Thinks = Dice.FRandRange(0.f, 2.f);
		++Rows[One.Way > 0][One.Lane];
	}

	// Evenly in each lane, give or take.
	int32 Placed[2][2] = {};
	for (FVehicle& One : Vehicles)
	{
		const int32 Row = Rows[One.Way > 0][One.Lane];
		const float Room = Round / Row;
		const float Slack = FMath::Max(Room / 2.f - 700.f, 0.f);
		One.At = FMath::Fmod((Placed[One.Way > 0][One.Lane]++ + 0.5f) * Room + Dice.FRandRange(-Slack, Slack), Round);
	}
	FindOthers();
	for (FVehicle& One : Vehicles) // Nobody begins on top of a cat.
	{
		for (const FOther& Other : Others)
		{
			if (FMath::Min(Ahead(One.At, Other.At, 1), Ahead(Other.At, One.At, 1)) < One.Half + Other.Half + 400.f)
			{
				One.Speed = 0.f;
			}
		}
	}
	Show();
}

FVector ATraffic::PointAt(float Distance) const
{
	const int32 Next = FMath::Clamp(Algo::UpperBound(Far, Distance), 1, Route.Num() - 1);
	return Route[Next - 1] + (Route[Next] - Route[Next - 1]) * ((Distance - Far[Next - 1]) / FMath::Max(Far[Next] - Far[Next - 1], 1.f)); // Past the ends, straight on.
}

float ATraffic::Ahead(float From, float To, int32 Way) const
{
	const float Away = FMath::Fmod((To - From) * Way, Round);
	return Away < 0.f ? Away + Round : Away;
}

void ATraffic::FindOthers()
{
	Others.Reset();
	const auto Add = [this](const FVector& Place, const FVector& Velocity, float Half, float Wide)
	{
		float Best = FMath::Square(LimanTraffic::Half + Wide);
		int32 Nearest = INDEX_NONE;
		for (int32 Index = 0; Index + 1 < Route.Num(); ++Index)
		{
			const float Away = FMath::PointDistToSegmentSquared(FVector(Place.X, Place.Y, 0.f), FVector(Route[Index].X, Route[Index].Y, 0.f), FVector(Route[Index + 1].X, Route[Index + 1].Y, 0.f));
			if (Away < Best)
			{
				Best = Away;
				Nearest = Index;
			}
		}
		if (Nearest == INDEX_NONE)
		{
			return;
		}
		const FVector Along = (Route[Nearest + 1] - Route[Nearest]).GetSafeNormal();
		const FVector From = Place - Route[Nearest];
		if (FMath::Abs(From.Z - Along.Z * FVector::DotProduct(From, Along)) > 260.f)
		{
			return; // On a bridge over it, or under one.
		}
		FOther& Other = Others.AddDefaulted_GetRef();
		Other.At = FMath::Fmod(Far[Nearest] + FVector::DotProduct(From, Along) + Round, Round);
		Other.Aside = FVector::DotProduct(From, FVector(-Along.Y, Along.X, 0.f).GetSafeNormal());
		Other.Half = Half;
		Other.Wide = Wide;
		Other.Speed = FVector::DotProduct(Velocity, Along);
	};
	for (TActorIterator<ACar> Car(GetWorld()); Car; ++Car)
	{
		const FVector Ahead = Car->GetActorForwardVector();
		Add(Car->GetActorLocation(), Ahead * Car->GetSpeed(), 175.f, 90.f);
	}
	for (TActorIterator<ACatCharacter> Cat(GetWorld()); Cat; ++Cat)
	{
		const UPrimitiveComponent* Under = Cat->GetMovementBase();
		if (!Cat->IsSettled() && (!Under || Under->GetOwner() != this)) // One that rides on a roof is in nobody's way.
		{
			Add(Cat->GetActorLocation(), FVector::ZeroVector, 25.f, 45.f);
		}
	}
}

float ATraffic::Allowed(const FVehicle& One, int32 Lane, float& OutRoom, bool& bOutOther) const
{
	float Most = One.Likes;
	OutRoom = LimanTraffic::Sees;
	bOutOther = false;
	for (const FVehicle& Each : Vehicles)
	{
		// One that is changing lanes takes up both.
		if (&Each == &One || Each.Way != One.Way || (Each.Lane != Lane && FMath::Abs(Each.Aside - Lanes[Lane]) > Each.Wide + One.Wide))
		{
			continue;
		}
		const float Room = Ahead(One.At, Each.At, One.Way) - One.Half - Each.Half;
		if (Room < LimanTraffic::Sees && Room > -One.Half)
		{
			const float Left = FMath::Max(Room - LimanTraffic::Gap - One.Speed * LimanTraffic::Headway, 0.f);
			Most = FMath::Min(Most, FMath::Sqrt(FMath::Square(Each.Speed) + 2.f * LimanTraffic::Brake * Left));
			if (Room < LimanTraffic::Gap)
			{
				Most = FMath::Min(Most, Each.Speed * FMath::Clamp(Room / LimanTraffic::Gap, 0.f, 1.f));
			}
			OutRoom = FMath::Min(OutRoom, Room);
		}
	}
	for (const FOther& Other : Others)
	{
		if (FMath::Abs(Other.Aside * One.Way - Lanes[Lane]) > Other.Wide + One.Wide + 25.f)
		{
			continue;
		}
		const float Room = Ahead(One.At, Other.At, One.Way) - One.Half - Other.Half;
		if (Room < LimanTraffic::Sees && Room > -One.Half)
		{
			const float Going = FMath::Max(Other.Speed * One.Way, 0.f);
			Most = FMath::Min(Most, FMath::Sqrt(FMath::Square(Going) + 2.f * LimanTraffic::Brake * FMath::Max(Room - LimanTraffic::Gap, 0.f)));
			bOutOther |= Room < OutRoom && Going < 100.f;
			OutRoom = FMath::Min(OutRoom, Room);
		}
	}
	return Most;
}

bool ATraffic::IsFree(const FVehicle& One, int32 Lane) const
{
	for (const FVehicle& Each : Vehicles)
	{
		if (&Each == &One || Each.Way != One.Way || (Each.Lane != Lane && FMath::Abs(Each.Aside - Lanes[Lane]) > Each.Wide + One.Wide))
		{
			continue;
		}
		const float Both = One.Half + Each.Half + LimanTraffic::Gap;
		if (Ahead(One.At, Each.At, One.Way) < Both + 500.f || Ahead(Each.At, One.At, One.Way) < Both + LimanTraffic::Behind * FMath::Clamp((Each.Speed - One.Speed) / 400.f + 0.4f, 0.1f, 1.4f))
		{
			return false;
		}
	}
	for (const FOther& Other : Others)
	{
		if (FMath::Abs(Other.Aside * One.Way - Lanes[Lane]) < Other.Wide + One.Wide + 40.f && (Ahead(One.At, Other.At, One.Way) < One.Half + 1400.f || Ahead(Other.At, One.At, One.Way) < One.Half + 900.f))
		{
			return false;
		}
	}
	return true;
}

void ATraffic::Show()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const float Before = -Far[0], After = Far.Last() - Round; // cm of the route that look the same as the other end
	for (FVehicle& One : Vehicles)
	{
		const auto Seen = [&](float At) { return PointAt(At); };
		float At = One.At;
		if (Player)
		{
			const float Same = At < After ? At + Round : At > Round - Before ? At - Round : At;
			if (Same != At && FVector::DistSquared(Seen(Same), Player->GetActorLocation()) < FVector::DistSquared(Seen(At), Player->GetActorLocation()))
			{
				At = Same;
			}
		}
		const float Axle = One.Half * LimanTraffic::Axles;
		const FVector Front = PointAt(At + Axle * One.Way), Back = PointAt(At - Axle * One.Way);
		const FVector Along = (Front - Back).GetSafeNormal();
		const FVector Right = FVector(-Along.Y, Along.X, 0.f).GetSafeNormal();
		FRotator Turn = Along.Rotation();
		Turn.Yaw += FMath::RadiansToDegrees(FMath::Atan2(FMath::Clamp(Lanes[One.Lane] - One.Aside, -1.f, 1.f) * LimanTraffic::Aside * FMath::Min(FMath::Abs(Lanes[One.Lane] - One.Aside) / 60.f, 1.f), FMath::Max(One.Speed, 600.f)));
		One.Body->SetWorldLocationAndRotation((Front + Back) / 2.f + Right * One.Aside, Turn);
	}
}

void ATraffic::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Vehicles.IsEmpty() || DeltaSeconds <= 0.f)
	{
		return;
	}
	SinceHorn += DeltaSeconds;
	FindOthers();
	for (FVehicle& One : Vehicles)
	{
		float Room = 0.f;
		bool bOther = false;
		const float Most = Allowed(One, One.Lane, Room, bOther);
		One.Speed = Most > One.Speed
			? FMath::Min(One.Speed + LimanTraffic::Pull * DeltaSeconds, Most)
			: FMath::Max(One.Speed - LimanTraffic::Hardest * DeltaSeconds, Most);
		const float Step = FMath::Min(One.Speed * DeltaSeconds, FMath::Max(Room - 40.f, 0.f)); // Never into anyone, however late they came.
		if (Step < One.Speed * DeltaSeconds)
		{
			One.Speed = 0.f;
		}
		One.At = FMath::Fmod(One.At + Step * One.Way + Round, Round);

		One.Stood = bOther && One.Speed < 30.f ? One.Stood + DeltaSeconds : 0.f;
		if (One.Stood > LimanTraffic::Patience && SinceHorn > LimanTraffic::HornPause && Horn)
		{
			SinceHorn = 0.f;
			UGameplayStatics::PlaySoundAtLocation(this, Horn, One.Body->GetComponentLocation(), ULimanSettings::Get().GetEffectsGain() * 0.7f, 0.9f + 0.05f * (One.Body->GetUniqueID() % 6), 0.f, Hearing);
		}

		// Past slow ones on the left, and back to the right when there is room.
		One.Thinks -= DeltaSeconds;
		if (One.Thinks <= 0.f && One.bOvertakes && FMath::Abs(One.Aside - Lanes[One.Lane]) < 5.f && One.Speed > 300.f)
		{
			One.Thinks = 1.2f;
			const int32 Other = 1 - One.Lane;
			float There = 0.f;
			bool bCat = false;
			const float Better = Allowed(One, Other, There, bCat);
			if (One.Lane == 1 ? Room < 2200.f && Most < One.Likes * 0.93f && There > Room + 1200.f && Better > Most : There > 5200.f && Room < LimanTraffic::Sees)
			{
				if (IsFree(One, Other))
				{
					One.Lane = Other;
					One.Thinks = 5.f;
				}
			}
		}
		One.Aside = FMath::FInterpConstantTo(One.Aside, Lanes[One.Lane], DeltaSeconds, LimanTraffic::Aside * FMath::Clamp(One.Speed / 900.f, 0.f, 1.f) * FMath::Clamp(FMath::Abs(Lanes[One.Lane] - One.Aside) / 60.f, 0.15f, 1.f));
	}
	Show();
	Listen(DeltaSeconds);
}

void ATraffic::Listen(float DeltaSeconds)
{
	const APawn* Player = Hum ? UGameplayStatics::GetPlayerPawn(this, 0) : nullptr;
	if (!Player || !Player->IsLocallyControlled())
	{
		return;
	}
	while (Hums.Num() < LimanTraffic::HumCount)
	{
		UAudioComponent* Made = UGameplayStatics::SpawnSoundAtLocation(this, Hum, GetActorLocation(), FRotator::ZeroRotator, 0.f, 1.f, 0.f, Hearing, nullptr, false);
		if (!Made)
		{
			return;
		}
		Hums.Add(Made);
		Heard.Add(INDEX_NONE);
	}

	// Each hum stays with its vehicle for as long as that is among the nearest.
	TArray<TPair<float, int32>, TInlineAllocator<128>> Near;
	for (int32 Index = 0; Index < Vehicles.Num(); ++Index)
	{
		const float Away = FVector::Dist(Vehicles[Index].Body->GetComponentLocation(), Player->GetActorLocation());
		if (Away < LimanTraffic::HeardFrom)
		{
			Near.Emplace(Away, Index);
		}
	}
	Near.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
	Near.SetNum(FMath::Min(Near.Num(), LimanTraffic::HumCount));
	for (int32& Whose : Heard)
	{
		const int32 Place = Near.IndexOfByPredicate([&](const TPair<float, int32>& One) { return One.Value == Whose; });
		if (Place == INDEX_NONE) { Whose = INDEX_NONE; } else { Near.RemoveAt(Place); }
	}
	for (int32 Index = 0; Index < Hums.Num(); ++Index)
	{
		if (Heard[Index] == INDEX_NONE && !Near.IsEmpty())
		{
			Heard[Index] = Near[0].Value;
			Near.RemoveAt(0);
		}
		if (!Hums[Index])
		{
			continue;
		}
		if (Heard[Index] == INDEX_NONE)
		{
			Hums[Index]->SetVolumeMultiplier(0.f);
			continue;
		}
		const FVehicle& One = Vehicles[Heard[Index]];
		const float Fast = One.Speed / 1500.f;
		Hums[Index]->SetWorldLocation(One.Body->GetComponentLocation());
		Hums[Index]->SetVolumeMultiplier(ULimanSettings::Get().GetEffectsGain() * (0.18f + 0.5f * Fast));
		Hums[Index]->SetPitchMultiplier((0.7f + 0.4f * Fast) * FMath::GetMappedRangeValueClamped(FVector2f(150.f, 420.f), FVector2f(1.25f, 0.75f), One.Half));
	}
}
