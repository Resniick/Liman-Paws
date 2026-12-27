#pragma once

#include "CoreMinimal.h"
#include "World/Ride.h"
#include "HangGlider.generated.h"

/**
 * A hang glider that waits on the mountain. The button puts it on, and the cat goes about with it. A running jump takes off,
 * from any ground: A and D lean it into turns, W puts its nose down and S pulls it up, and warm air lifts it. Near the ground
 * it flares, touches down at a run and is still worn.
 */
UCLASS()
class LIMANPAWS_API AHangGlider : public ARide
{
	GENERATED_BODY()

public:
	static constexpr float Waits = 8.f; // seconds it lies about when left far behind

	AHangGlider();

	/** Beyond this it comes round again. Along the ground. */
	UPROPERTY(EditAnywhere, Category = "Glider")
	FBox2D Airspace = FBox2D(FVector2D(-100000.f), FVector2D(100000.f)); // cm

	bool IsFlying() const { return bFlying; }
	float GetSpeed() const { return Speed; } // cm/s

	virtual FText GetPrompt() const override;
	virtual void Interact(AActor* By) override;
	virtual void BeginPlay() override;

protected:
	virtual void Drive(float DeltaSeconds, const FVector2D& Push) override;
	virtual bool Carries() const override { return bFlying; }
	virtual float GetPace() const override { return Speed; }
	virtual void Boarded() override;
	virtual void Left() override;

private:
	/** On the back of a cat that walks, runs and jumps. */
	void Wear(float DeltaSeconds, ACatCharacter& Cat, const FVector2D& Push);
	void TakeOff(ACatCharacter& Cat);
	void Fly(float DeltaSeconds, ACatCharacter& Cat, const FVector2D& Push);
	void TouchDown(ACatCharacter& Cat, bool bRuns);
	void PutBack();

	/** Lets go of the cat, wherever that is, and is gone from there. */
	void LetGo(ACatCharacter& Cat);

	/** How far below the cat's paws the ground is, or a large number. */
	float HeightOver(const FVector& Place) const;

	FTransform Home;
	bool bFlying = false;
	float Speed = 0.f;     // cm/s through the air
	float Climb = 0.f;     // cm/s, up
	float Lift = 0.f;      // seconds left of the push from the jump
	float Bank = 0.f;      // degrees, to the right
	float Nose = 0.f;      // degrees, up
	float InAir = 0.f;     // seconds since the cat's paws left the ground
	float RunOut = 0.f;    // seconds the cat still runs after touching down
	float Alone = 0.f;     // seconds it has been left behind
	bool bHeldSprint = false;
};
