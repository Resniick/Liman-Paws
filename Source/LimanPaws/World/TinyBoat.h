#pragma once

#include "CoreMinimal.h"
#include "World/Ride.h"
#include "TinyBoat.generated.h"

class UStaticMesh;

/** A little boat with an outboard motor: a throttle that also goes astern, and a rudder. On water only. Its origin is on the surface. */
UCLASS()
class LIMANPAWS_API ATinyBoat : public ARide
{
	GENERATED_BODY()

public:
	ATinyBoat();

	UPROPERTY(EditAnywhere, Category = "Boat")
	float TopSpeed = 480.f; // cm/s

	/** Turns with the rudder. Its origin is where it is hung on the stern. */
	UPROPERTY(EditAnywhere, Category = "Boat")
	TObjectPtr<UStaticMesh> MotorMesh;

	/** Where the motor hangs, seen from the body. */
	UPROPERTY(EditAnywhere, Category = "Boat")
	FVector MotorPlace = FVector(-150.f, 0.f, 60.f); // cm

	float GetSpeed() const { return Speed; } // cm/s, negative astern

	virtual void BeginPlay() override;

protected:
	virtual void Drive(float DeltaSeconds, const FVector2D& Push) override;
	virtual float GetPace() const override { return Speed; }

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Motor;

	float Speed = 0.f;  // cm/s, along the way it points
	float Rudder = 0.f; // -1 to 1, to the right
	float Rise = 0.f;   // degrees its bow is up
	float Heel = 0.f;   // degrees it leans into a turn
	float Time = 0.f;   // seconds, for the rocking
};
