#pragma once

#include "CoreMinimal.h"
#include "World/Ride.h"
#include "TinyBoat.generated.h"

class UNiagaraComponent;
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

	virtual FVector GetSeatPlace() const override;
	virtual void BeginPlay() override;

protected:
	virtual void Drive(float DeltaSeconds, const FVector2D& Push) override;
	virtual float GetPace() const override { return Speed; }

private:
	/** Up and down with the waves. */
	void Float(float DeltaSeconds);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Motor;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> Wake;

	float Speed = 0.f;  // cm/s, along the way it points
	float Rudder = 0.f; // -1 to 1, to the right
	float Rise = 0.f;   // degrees its bow is up
	float Heel = 0.f;   // degrees it leans into a turn
	float Time = 0.f;   // seconds, for the rocking
	float Height = 0.f; // cm the waves lift it
	FVector Floats = FVector::ZeroVector; // where its body lies on still water, seen from the actor
	FVector2D Lean = FVector2D::ZeroVector; // degrees they tip it: bow up, and over to the right
};
