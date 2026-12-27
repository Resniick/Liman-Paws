#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Undergrowth.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

/** One small plant, and where and how thickly it grows. */
USTRUCT()
struct FUndergrowthKind
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	TObjectPtr<UStaticMesh> Mesh;

	/** On which ground: 1 meadow, 2 forest floor, 3 dunes, 4 at the pond, 5 lavender field, 7 the bottom of the sea. */
	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	int32 Ground = 1;

	/** How many in 100 square meters. */
	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	float Many = 50.f;

	/** 0: everywhere. Up to 1: only in patches, and the fewer of those the higher it is. */
	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	float Patchy = 0.f;

	/** Smallest and largest, as a part of the size of the mesh. */
	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	FVector2D Size = FVector2D(0.7f, 1.2f);

	/** How far away the last of it is seen, in cm. */
	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	float Seen = 4500.f;

	/** The color of its flowers, or black for the one they are painted in. */
	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	FLinearColor Petals = FLinearColor::Black;
};

/**
 * Grass, ferns and flowers. The land is far too large to plant all of it, so only what is around the player stands there. The
 * same place always grows the same plants, so nobody can tell. The map says what kind of ground there is, and a look down says
 * how high it is.
 */
UCLASS()
class LIMANPAWS_API AUndergrowth : public AActor
{
	GENERATED_BODY()

public:
	static constexpr float Patch = 500.f; // cm: plants come and go in squares of this size

	AUndergrowth();

	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	TArray<FUndergrowthKind> Kinds;

	/** What the ground is like in squares of Cell cm, row by row along Y, from Corner on. 0 is where nothing grows. */
	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	TArray<uint8> Ground;

	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	FVector2D Corner = FVector2D::ZeroVector; // cm

	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	int32 Columns = 1; // squares along Y

	UPROPERTY(EditAnywhere, Category = "Undergrowth")
	float Cell = 200.f; // cm

	/** Plants only stand on actors with this tag: on the ground, not on a rock, a road or a roof. */
	static const FName OnlyOn;

	int32 GroundAt(const FVector2D& Place) const;

	/** Whether there is loose sand at a place, in which paws leave prints. */
	static bool IsSand(const UWorld& World, const FVector& Place);

	/** How many plants stand there now. */
	int32 GetCount() const;

	/** Where all of one kind stand, in the world. */
	TArray<FTransform> GetPlants(int32 Kind) const;

	/** Plants everything around a place at once, rather than bit by bit. */
	void GrowAll(const FVector& Around);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** The plants of one kind. Those that go out of sight are put where others come into sight. */
	struct FRow
	{
		TArray<int32> Free;                    // places in the component that nobody uses
		TMap<FIntPoint, TArray<int32>> Taken;  // which ones stand in each patch
	};

	/** A square where one kind should stand and does not yet. */
	struct FBare
	{
		double Away = 0.0; // cm
		int32 Kind = 0;
		FIntPoint Where = FIntPoint::ZeroValue;
	};

	void Forget(const FVector2D& Around);
	TArray<FBare> FindBare(const FVector2D& Around) const;
	void Plant(int32 Kind, const FIntPoint& Where);

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Plants;

	TArray<FRow> Rows;
	FVector2D Done = FVector2D(UE_BIG_NUMBER); // around here everything stands
};
