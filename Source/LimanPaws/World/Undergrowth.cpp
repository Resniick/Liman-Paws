#include "World/Undergrowth.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

const FName AUndergrowth::OnlyOn = TEXT("Land");

namespace LimanUndergrowth
{
	constexpr int32 LooksPerFrame = 260; // for the height of the ground. Each takes about a thousandth of a millisecond.
	constexpr float Beyond = 1.25f;      // of how far it is seen: there it is taken away
	constexpr float Steepest = 0.70f;    // the ground's normal, upwards
	constexpr float Headroom = 160.f;    // cm: a plant does not grow under anything lower than this
	constexpr float Highest = 9000.f, Deepest = -1500.f; // cm: where it looks for the ground
	constexpr int32 SeaBed = 7;

	/** Out of sight, for those that are not needed. */
	const FTransform Nowhere(FQuat::Identity, FVector(0.f, 0.f, -90000.f), FVector(0.001f));

	/** Slow waves over the land, from 0 to 1, by which plants keep together. */
	float Waves(const FVector2D& Place, int32 Kind, int32 Ground)
	{
		if (Ground == SeaBed)
		{
			// The bottom of the sea is painted green by the same formula: see country() in Tools/import_town.py.
			return 0.5 + 0.25 * (FMath::Sin(Place.X / 610.0 + 1.6 * FMath::Sin(Place.Y / 870.0)) + FMath::Sin(Place.Y / 530.0 + 1.4 * FMath::Sin(Place.X / 790.0 + 1.3)));
		}
		const FVector2D At = Place / 1500.0 + FVector2D(Kind * 17.31, Kind * 5.77);
		return 0.5f + 0.5f * FMath::PerlinNoise2D(At) + 0.28f * FMath::PerlinNoise2D(At * 3.1);
	}
}

AUndergrowth::AUndergrowth()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

int32 AUndergrowth::GroundAt(const FVector2D& Place) const
{
	const int32 Row = FMath::FloorToInt32((Place.X - Corner.X) / Cell), Column = FMath::FloorToInt32((Place.Y - Corner.Y) / Cell);
	return Row >= 0 && Column >= 0 && Column < Columns && Ground.IsValidIndex(Row * Columns + Column) ? Ground[Row * Columns + Column] : 0;
}

bool AUndergrowth::IsSand(const UWorld& World, const FVector& Place)
{
	constexpr int32 Dunes = 3, BareSand = 6;
	for (TActorIterator<AUndergrowth> It(&World); It; ++It)
	{
		const int32 Ground = It->GroundAt(FVector2D(Place));
		return Ground == Dunes || Ground == BareSand;
	}
	return false;
}

int32 AUndergrowth::GetCount() const
{
	int32 All = 0;
	for (int32 Kind = 0; Kind < Rows.Num(); ++Kind)
	{
		All += Plants[Kind]->GetInstanceCount() - Rows[Kind].Free.Num();
	}
	return All;
}

TArray<FTransform> AUndergrowth::GetPlants(int32 Kind) const
{
	TArray<FTransform> Found;
	for (const TPair<FIntPoint, TArray<int32>>& Each : Rows[Kind].Taken)
	{
		for (const int32 Index : Each.Value)
		{
			Plants[Kind]->GetInstanceTransform(Index, Found.AddDefaulted_GetRef(), true);
		}
	}
	return Found;
}

void AUndergrowth::BeginPlay()
{
	Super::BeginPlay();
	for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
	{
		UInstancedStaticMeshComponent* Many = NewObject<UInstancedStaticMeshComponent>(this);
		Many->SetMobility(EComponentMobility::Movable);
		Many->SetStaticMesh(Kinds[Kind].Mesh);
		Many->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Many->SetCastShadow(false);
		Many->bAffectDistanceFieldLighting = false; // or each clump stands in the shade of itself, and is black
		Many->NumCustomDataFloats = 2;
		Many->WorldPositionOffsetDisableDistance = 2500;
		Many->SetupAttachment(RootComponent);
		if (Kinds[Kind].Petals != FLinearColor::Black)
		{
			Many->SetDefaultCustomPrimitiveDataVector4(0, FVector4(Kinds[Kind].Petals.R, Kinds[Kind].Petals.G, Kinds[Kind].Petals.B, 1.f));
		}
		Many->RegisterComponent();
		Plants.Add(Many);
		Rows.AddDefaulted();
	}
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		GrowAll(Player->GetActorLocation());
	}
}

void AUndergrowth::Plant(int32 Kind, const FIntPoint& Where)
{
	const FUndergrowthKind& What = Kinds[Kind];
	FRow& Row = Rows[Kind];
	TArray<int32>& Mine = Row.Taken.Add(Where);
	FRandomStream Dice(HashCombine(HashCombine(GetTypeHash(Where.X), GetTypeHash(Where.Y)), GetTypeHash(Kind * 7919 + 13)));
	const float Room = What.Many * FMath::Square(Patch / 1000.f);
	const int32 Count = FMath::FloorToInt32(Room + Dice.FRand());
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(Undergrowth), false, this);
	TArray<FHitResult> Hits;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D Place((Where.X + Dice.FRand()) * Patch, (Where.Y + Dice.FRand()) * Patch);
		const float Yaw = Dice.FRand() * 360.f, Size = Dice.FRandRange(What.Size.X, What.Size.Y), High = Dice.FRandRange(0.85f, 1.15f), Lean = Dice.FRandRange(-0.18f, 0.18f), Light = Dice.FRandRange(-0.2f, 0.2f);
		if (GroundAt(Place) != What.Ground || (What.Patchy > 0.f && LimanUndergrowth::Waves(Place, Kind, What.Ground) < What.Patchy))
		{
			continue;
		}
		// Boughs may hang over it, but nothing may lie on it.
		GetWorld()->LineTraceMultiByObjectType(Hits, FVector(Place, LimanUndergrowth::Highest), FVector(Place, LimanUndergrowth::Deepest), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
		const int32 Land = Hits.IndexOfByPredicate([](const FHitResult& Each) { return Each.GetActor() && Each.GetActor()->ActorHasTag(OnlyOn); });
		if (Land == INDEX_NONE || Hits[Land].ImpactNormal.Z < LimanUndergrowth::Steepest
			|| (Land > 0 && Hits[Land - 1].ImpactPoint.Z < Hits[Land].ImpactPoint.Z + LimanUndergrowth::Headroom))
		{
			continue;
		}
		const FHitResult& Hit = Hits[Land];
		// Upright, but leaning a little with the slope.
		const FQuat Slope = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(FVector::UpVector, Hit.ImpactNormal), 0.5f);
		const FTransform Stands(Slope * FRotator(0.f, Yaw, 0.f).Quaternion(), Hit.ImpactPoint - FVector(0.f, 0.f, 1.5f), FVector(Size, Size, Size * High));
		int32 Slot;
		if (Row.Free.IsEmpty())
		{
			Slot = Plants[Kind]->AddInstance(Stands, true);
		}
		else
		{
			Slot = Row.Free.Pop(EAllowShrinking::No);
			Plants[Kind]->UpdateInstanceTransform(Slot, Stands, true, false, true);
		}
		Plants[Kind]->SetCustomData(Slot, { Lean, Light }, false);
		Mine.Add(Slot);
	}
	Plants[Kind]->MarkRenderInstancesDirty();
}

void AUndergrowth::Forget(const FVector2D& Around)
{
	for (int32 Kind = 0; Kind < Rows.Num(); ++Kind)
	{
		FRow& Row = Rows[Kind];
		bool bAny = false;
		for (auto Each = Row.Taken.CreateIterator(); Each; ++Each)
		{
			if (FVector2D::Distance((FVector2D(Each.Key()) + 0.5) * Patch, Around) > Kinds[Kind].Seen * LimanUndergrowth::Beyond + Patch)
			{
				for (const int32 Slot : Each.Value())
				{
					Plants[Kind]->UpdateInstanceTransform(Slot, LimanUndergrowth::Nowhere, true, false, true);
					Row.Free.Add(Slot);
					bAny = true;
				}
				Each.RemoveCurrent();
			}
		}
		if (bAny)
		{
			Plants[Kind]->MarkRenderInstancesDirty();
		}
	}
}

TArray<AUndergrowth::FBare> AUndergrowth::FindBare(const FVector2D& Around) const
{
	TArray<FBare> Bare;
	const FIntPoint Middle(FMath::FloorToInt32(Around.X / Patch), FMath::FloorToInt32(Around.Y / Patch));
	for (int32 Kind = 0; Kind < Rows.Num(); ++Kind)
	{
		const int32 Reach = FMath::CeilToInt32(Kinds[Kind].Seen / Patch);
		for (int32 X = -Reach; X <= Reach; ++X)
		{
			for (int32 Y = -Reach; Y <= Reach; ++Y)
			{
				const FIntPoint Where = Middle + FIntPoint(X, Y);
				const double Away = FVector2D::Distance((FVector2D(Where) + 0.5) * Patch, Around);
				if (Away < Kinds[Kind].Seen && !Rows[Kind].Taken.Contains(Where))
				{
					Bare.Add({ Away, Kind, Where });
				}
			}
		}
	}
	return Bare;
}

void AUndergrowth::GrowAll(const FVector& Around)
{
	Forget(FVector2D(Around));
	for (const FBare& Each : FindBare(FVector2D(Around)))
	{
		Plant(Each.Kind, Each.Where);
	}
}

void AUndergrowth::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera || Rows.IsEmpty())
	{
		return;
	}
	const FVector2D Here(Camera->GetCameraLocation());
	if (FVector2D::Distance(Here, Done) < Patch / 4.f)
	{
		return;
	}
	Forget(Here);
	TArray<FBare> Bare = FindBare(Here);
	Bare.Sort([](const FBare& A, const FBare& B) { return A.Away < B.Away; });
	int32 Looks = 0;
	for (const FBare& Each : Bare)
	{
		if (Looks > LimanUndergrowth::LooksPerFrame)
		{
			return;
		}
		Looks += 1 + FMath::CeilToInt32(Kinds[Each.Kind].Many * FMath::Square(Patch / 1000.f));
		Plant(Each.Kind, Each.Where);
	}
	Done = Here;
}
