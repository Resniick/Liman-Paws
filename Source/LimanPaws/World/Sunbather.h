#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sunbather.generated.h"

class UBoxComponent;
class UHumanPoseComponent;

/** Someone lying on their back in the sun. Scenery: they do nothing, and a cat can jump up and walk across them. */
UCLASS()
class LIMANPAWS_API ASunbather : public AActor
{
	GENERATED_BODY()

public:
	ASunbather();

	/** What to bump into. */
	UPROPERTY(VisibleAnywhere, Category = "Sunbather")
	TObjectPtr<UBoxComponent> Bulk;

	UPROPERTY(VisibleAnywhere, Category = "Sunbather")
	TObjectPtr<UHumanPoseComponent> Person;
};
