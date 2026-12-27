#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Ride.generated.h"

class ACatCharacter;
class UBoxComponent;
class UStaticMeshComponent;

/**
 * Something the cat drives: the boat, a car, the hang glider. The button gets it on and off. While it is on, it sits at the
 * seat and what it pushes is passed to Drive: a throttle and a wheel. The camera swings round with it.
 */
UCLASS(Abstract)
class LIMANPAWS_API ARide : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ARide();

	/** Where the middle of the cat is, seen from the ride. Not ahead of its middle, or the button would not find it. */
	UPROPERTY(EditAnywhere, Category = "Ride")
	FVector Seat = FVector(-20.f, 0.f, 20.f); // cm

	/** How near the cat must be to get on. */
	UPROPERTY(EditAnywhere, Category = "Ride")
	float Near = 220.f; // cm

	UPROPERTY(EditAnywhere, Category = "Ride")
	FText Prompt;

	UPROPERTY(VisibleAnywhere, Category = "Ride")
	TObjectPtr<UBoxComponent> Hull;

	UPROPERTY(VisibleAnywhere, Category = "Ride")
	TObjectPtr<UStaticMeshComponent> Body;

	ACatCharacter* GetRider() const { return Rider.Get(); }
	void GetOn(ACatCharacter& Cat);

	/** Onto whatever one can stand on beside it, or else just over the side. */
	void GetOff();

	virtual bool CanInteract(const AActor* By) const override;
	virtual FText GetPrompt() const override;
	virtual void Interact(AActor* By) override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	/** Moves it. Push is what the rider pushes, X to the right and Y forward, and zero without a rider. */
	virtual void Drive(float DeltaSeconds, const FVector2D& Push) {}

	/** Whether the rider sits in the seat, rather than going about with it. */
	virtual bool Carries() const { return true; }

	/** How fast it goes, in cm/s. While it moves, the camera comes to look the way it goes. */
	virtual float GetPace() const { return 0.f; }

	/** How steeply the camera looks down on it when left alone, in degrees. */
	float ViewPitch = -13.f;

	/** How much further away the camera stands than from a cat on foot, and how much higher, in cm. */
	float ViewAway = 120.f;
	float ViewUp = 20.f;

	virtual void Boarded() {}
	virtual void Left() {}

	virtual FVector GetSeatPlace() const;

	/** Lets the rider go without looking for a place to put it. */
	void Release();

private:
	void TurnView(float DeltaSeconds, float Turned) const;

	TWeakObjectPtr<ACatCharacter> Rider;
};
