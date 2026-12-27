#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Ride.generated.h"

class ACatCharacter;
class UBoxComponent;
class UStaticMeshComponent;

/**
 * Something the cat rides: the boat, the tram, a car. The button gets it on and off. While it is on, it sits at the seat
 * and what it pushes is passed to Drive. What each of them does with that is up to it.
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
	/** Moves it. Want is what the rider pushes, along the ground, and zero without a rider. */
	virtual void Drive(float DeltaSeconds, const FVector& Want) {}

	virtual void Boarded() {}
	virtual void Left() {}

private:
	FVector GetSeatPlace() const;

	TWeakObjectPtr<ACatCharacter> Rider;
};
