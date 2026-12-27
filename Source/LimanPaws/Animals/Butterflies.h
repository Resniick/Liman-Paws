#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Butterflies.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/** A few butterflies that flutter from flower to flower and rest on them. */
UCLASS()
class LIMANPAWS_API AButterflies : public AActor
{
	GENERATED_BODY()

public:
	static constexpr int32 Count = 5;

	AButterflies();

	/** The right wing, seen from above: X is forward. One look for each butterfly, taking turns. */
	UPROPERTY(EditAnywhere, Category = "Butterflies")
	TArray<TObjectPtr<UStaticMesh>> Wings;

	/** How far from the middle they go, and how high above the ground, in cm. */
	UPROPERTY(EditAnywhere, Category = "Butterflies")
	float Roam = 320.f;

	UPROPERTY(EditAnywhere, Category = "Butterflies")
	float High = 90.f;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Where one of them is, in the world. */
	FVector GetPlace(int32 Index) const { return Flies[Index].Place; }

private:
	struct FFly
	{
		FVector Place = FVector::ZeroVector;
		FVector Way = FVector::ZeroVector; // cm/s
		FVector Goal = FVector::ZeroVector;
		float Rest = 0.f; // seconds left on a flower
		float Beat = 0.f; // radians
	};

	void Choose(FFly& Fly) const;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Sides; // left and right of each

	TArray<FFly> Flies;
};
