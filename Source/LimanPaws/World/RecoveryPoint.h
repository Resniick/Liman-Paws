#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RecoveryPoint.generated.h"

class ACharacter;

/** A dry, safe place. Whoever falls in the water or out of the world is put back at the nearest one. */
UCLASS()
class LIMANPAWS_API ARecoveryPoint : public AActor
{
	GENERATED_BODY()

public:
	ARecoveryPoint();

	/** Moves a character to the nearest recovery point, standing still. Returns false if the level has none. */
	static bool Recover(ACharacter& Character);
};
