#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Greenery.generated.h"

class UInstancedStaticMeshComponent;

/**
 * Many copies of one plant, drawn together. Each has two numbers of its own: how much its color leans to yellow (above 0)
 * or blue (below 0), and how much lighter or darker it is. The leaf material reads them.
 */
UCLASS()
class LIMANPAWS_API AGreenery : public AActor
{
	GENERATED_BODY()

public:
	AGreenery();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Greenery")
	TObjectPtr<UInstancedStaticMeshComponent> Plants;
};
