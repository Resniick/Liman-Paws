#pragma once

#include "CoreMinimal.h"
#include "World/Ride.h"
#include "HangGlider.generated.h"

/**
 * A hang glider that waits on the mountain. The button takes it, and it is away: it turns to where the cat pushes, the
 * stalk button dives, and warm air lifts it. Where it comes down it lets the cat go, and is back at its place.
 */
UCLASS()
class LIMANPAWS_API AHangGlider : public ARide
{
	GENERATED_BODY()

public:
	AHangGlider();

	/** Beyond this it comes round again. Along the ground. */
	UPROPERTY(EditAnywhere, Category = "Glider")
	FBox2D Airspace = FBox2D(FVector2D(-100000.f), FVector2D(100000.f)); // cm

	float GetSpeed() const { return Speed; } // cm/s

	virtual FText GetPrompt() const override;

protected:
	virtual void Drive(float DeltaSeconds, const FVector& Want) override;
	virtual void Boarded() override;
	virtual void Left() override;

private:
	void PutBack();

	FTransform Home;
	float Speed = 0.f;   // cm/s
	float Hop = 0.f;     // seconds left of the jump off the ledge
	bool bAway = false;
};
