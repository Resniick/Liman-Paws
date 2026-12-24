#pragma once

#include "CoreMinimal.h"
#include "Cat/CatFooting.h"
#include "Components/ActorComponent.h"
#include "CatBalanceComponent.generated.h"

/**
 * Keeps the cat on narrow things: the rail of a boat, the back of a bench, a post. It turns along them, walks in their
 * middle however roughly it is steered, and hops down when it is clearly pushed to the side.
 */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatBalanceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** The fastest the cat walks on something narrow, in cm/s: at ease, and in a hurry. */
	UPROPERTY(EditAnywhere, Category = "Balance")
	float Pace = 75.f;

	UPROPERTY(EditAnywhere, Category = "Balance")
	float HurriedPace = 120.f;

	/** Seconds of being pushed to the side before the cat steps off. */
	UPROPERTY(EditAnywhere, Category = "Balance")
	float SecondsToStepOff = 0.3f;

	/** Feels what the cat stands on. On something narrow it turns a velocity along it. Called by the cat's movement for every step it takes. TopSpeed is in cm/s. */
	void Lead(FVector& Velocity, const FVector& Push, float TopSpeed, float Seconds);

	/** Forgets about it, for a cat that has left the ground. */
	void Leave();

	bool IsBalancing() const { return Footing.IsNarrow(); }

	/** On its way along something that goes on ahead. Then there is no edge to stop at. */
	bool IsUnderWay() const { return bUnderWay; }

	/** The way a push takes the cat: along what it balances on, if that is what is meant. */
	FVector Turn(const FVector& Push) const;

	/** How wide the narrow thing is, in cm. */
	float GetWidth() const { return Footing.Width; }

	/** Which way the cat turns, a little at a time. */
	FRotator Face(const FRotator& Now, const FVector& Push, float Seconds) const;

private:
	FCatFooting Footing;
	float Going = 0.f; // cm/s along it
	float Aside = 0.f; // seconds of being pushed to the side
	bool bUnderWay = false;
};
