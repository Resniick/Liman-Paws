#pragma once

#include "CoreMinimal.h"
#include "Core/EventSource.h"
#include "GameFramework/Actor.h"
#include "Mouse.generated.h"

class ACatCharacter;
class UStaticMeshComponent;
struct FLimanGameEvent;

/**
 * Potters about near its burrows, notices the cat a little at a time and bolts. It is caught when the cat lands on it or
 * swipes it, and is then let go: it runs home. Its place in the level is where it potters.
 */
UCLASS()
class LIMANPAWS_API AMouse : public AActor, public IEventSource
{
	GENERATED_BODY()

public:
	AMouse();

	enum class EState : uint8 { Pottering, Fleeing, Hidden };

	/** Where it can hide, from where it stands in the level, in cm. On the same level ground. */
	UPROPERTY(EditAnywhere, Category = "Mouse", meta = (MakeEditWidget))
	TArray<FVector> Burrows;

	/** How far from home it potters, in cm, and how fast it goes, in cm/s. */
	UPROPERTY(EditAnywhere, Category = "Mouse")
	float Roam = 70.f;

	UPROPERTY(EditAnywhere, Category = "Mouse")
	float PotterSpeed = 25.f;

	UPROPERTY(EditAnywhere, Category = "Mouse")
	float FleeSpeed = 300.f;

	/** Seconds in the burrow, and how far off the cat must be before it comes out, in cm. */
	UPROPERTY(EditAnywhere, Category = "Mouse")
	float BackAfter = 15.f;

	UPROPERTY(EditAnywhere, Category = "Mouse")
	float BackDistance = 300.f;

	EState GetState() const { return State; }

	/** Where the burrows are in the world. */
	TArray<FVector> GetBurrowPlaces() const;

	virtual FGameplayTag GetPossibleEvent() const override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void HandleCat(const FLimanGameEvent& Event);
	void Catch();
	void Flee();

	/** Goes towards a place. Returns true once there. */
	bool Scurry(const FVector& To, float Speed, float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Mouse")
	TObjectPtr<UStaticMeshComponent> Body;

	TWeakObjectPtr<ACatCharacter> Cat;
	FDelegateHandle CatHandle;
	FDelegateHandle BarkHandle;
	EState State = EState::Pottering;
	FVector Home = FVector::ZeroVector;
	FVector Goal = FVector::ZeroVector;
	float Alarm = 0.f;   // bolts at 1
	float Wait = 0.f;    // seconds of sitting still, or of hiding
	float Scamper = 0.f; // for the bob of its run
	bool bCatWasInAir = false;
};
