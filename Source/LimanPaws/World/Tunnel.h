#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Tunnel.generated.h"

/**
 * The two tunnels at the ends of the road, which are the same inside. Whoever is halfway through one of them goes on in the
 * other. Both are bent, so that no daylight is seen from there, and nobody can tell.
 */
UCLASS()
class LIMANPAWS_API ATunnel : public AActor
{
	GENERATED_BODY()

public:
	ATunnel();

	/** Where the tunnel at the end of the road stands, and the one that leads out at its beginning. */
	UPROPERTY(EditAnywhere, Category = "Tunnel")
	FTransform AtTheEnd;

	UPROPERTY(EditAnywhere, Category = "Tunnel")
	FTransform AtTheBeginning;

	/** Its middle, seen from where it stands. X leads on through it. */
	UPROPERTY(EditAnywhere, Category = "Tunnel")
	FTransform Halfway;

	virtual void Tick(float DeltaSeconds) override;
};
