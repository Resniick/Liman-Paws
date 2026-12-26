#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FurTufts.generated.h"

class UMaterialInterface;
class UStaticMesh;

/** A handful of fur knocked off a cat: it flies, drifts down and is gone. */
UCLASS()
class LIMANPAWS_API AFurTufts : public AActor
{
	GENERATED_BODY()

public:
	AFurTufts();

	/** At a place in the world, thrown mostly the way given. */
	static void Burst(UWorld& World, const FVector& At, const FVector& Toward, const FLinearColor& Color);

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TObjectPtr<UStaticMesh> Shape;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Paint;

	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Bits;

	TArray<FVector> Speeds; // cm/s
	float Age = 0.f;        // seconds
};
