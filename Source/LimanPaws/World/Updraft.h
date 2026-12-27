#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Updraft.generated.h"

/** A column of warm air that rises from its foot, and lifts a glider. */
UCLASS()
class LIMANPAWS_API AUpdraft : public AActor
{
	GENERATED_BODY()

public:
	AUpdraft();

	UPROPERTY(EditAnywhere, Category = "Updraft")
	float Radius = 500.f; // cm

	UPROPERTY(EditAnywhere, Category = "Updraft")
	float Height = 2500.f; // cm

	/** Whether there is warm air at a place. */
	static bool IsAt(const UWorld& World, const FVector& Place);
};
