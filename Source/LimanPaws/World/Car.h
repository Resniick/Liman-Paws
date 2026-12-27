#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "World/Ride.h"
#include "Car.generated.h"

class UAudioComponent;
class USoundBase;
class UStaticMesh;

/** A little open car: a throttle, a brake that becomes reverse, a wheel to turn, and a radio. It follows the ground. */
UCLASS()
class LIMANPAWS_API ACar : public ARide
{
	GENERATED_BODY()

public:
	ACar();

	UPROPERTY(EditAnywhere, Category = "Car")
	TObjectPtr<USoundBase> Song;

	/** One wheel of the car, with its axle along Y through its origin. Four are put on it. */
	UPROPERTY(EditAnywhere, Category = "Car")
	TObjectPtr<UStaticMesh> WheelMesh;

	/** What the driver holds, seen along X. */
	UPROPERTY(EditAnywhere, Category = "Car")
	TObjectPtr<UStaticMesh> HelmMesh;

	static constexpr float RideHeight = 48.f; // cm from the ground to its middle

	float GetSpeed() const { return Speed; } // cm/s, negative backing
	float GetWheel() const { return Wheel; } // degrees the front wheels are turned, to the right

	/** Puts it down on the ground under it at once, tilted as the ground is. */
	void Rest();

	virtual void BeginPlay() override;

protected:
	virtual void Drive(float DeltaSeconds, const FVector2D& Push) override;
	virtual float GetPace() const override { return Speed; }
	virtual void Boarded() override;
	virtual void Left() override;

private:
	void Tell(const FGameplayTag& Tag);

	/** The ground under a place, seen from the car. */
	bool Under(const FVector& Place, FHitResult& OutHit) const;

	/** How high and how tilted it should be, from what its four wheels stand on. */
	bool Footing(FVector& OutPlace, FRotator& OutTurn) const;

	void Show(float DeltaSeconds, float Pulled);

	UPROPERTY()
	TObjectPtr<UAudioComponent> Radio;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Wheels[4];

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Helm;

	float Speed = 0.f;
	float Wheel = 0.f;
	float Rolled = 0.f; // degrees the wheels have rolled
	float Dive = 0.f;   // degrees its nose goes down in braking
	float Lean = 0.f;   // degrees it leans out of a turn
};
