#pragma once

#include "CoreMinimal.h"
#include "World/Ride.h"
#include "TinyBoat.generated.h"

/** A little boat that goes where the cat pushes, on water only. Its origin is on the surface. */
UCLASS()
class LIMANPAWS_API ATinyBoat : public ARide
{
	GENERATED_BODY()

public:
	ATinyBoat();

	UPROPERTY(EditAnywhere, Category = "Boat")
	float TopSpeed = 260.f; // cm/s

protected:
	virtual void Drive(float DeltaSeconds, const FVector& Want) override;

private:
	float Speed = 0.f; // cm/s, along the way it points
	float Time = 0.f;  // seconds, for the rocking
};
