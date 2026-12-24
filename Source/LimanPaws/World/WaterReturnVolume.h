#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WaterReturnVolume.generated.h"

class ACharacter;
class UBoxComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UPrimitiveComponent;
class USoundBase;

/** Water, until the cat learns to swim: it paddles for a moment and is put back on shore. */
UCLASS()
class LIMANPAWS_API AWaterReturnVolume : public AActor
{
	GENERATED_BODY()

public:
	AWaterReturnVolume();

	/** How long the cat paddles before it is back on shore, in seconds. */
	UPROPERTY(EditAnywhere, Category = "Water")
	float PaddleSeconds = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Water")
	TObjectPtr<USoundBase> Splash;

	/** Drops, foam and a ring where something goes in. */
	UPROPERTY(EditAnywhere, Category = "Water")
	TObjectPtr<UNiagaraSystem> SplashLook;

	/** Ripples and foam around something that paddles, for as long as it does. */
	UPROPERTY(EditAnywhere, Category = "Water")
	TObjectPtr<UNiagaraSystem> PaddleLook;

	/** How large a splash is when something falls in at this speed in cm/s. 1 is a jump off the quay. */
	static float SplashSize(float FallSpeed);

	/** Whether something falling from a place would end up in water, with nothing solid in between. Look is left out of it. */
	static bool IsBelow(const UWorld& World, const FVector& Place, const AActor* Look = nullptr);

	/** Whether a place is under water. */
	static bool Covers(const UWorld& World, const FVector& Place);

	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void HandleEntered(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool bFromSweep, const FHitResult& Hit);

	/** The top of the box is the surface. */
	UPROPERTY(VisibleAnywhere, Category = "Water")
	TObjectPtr<UBoxComponent> Water;

	struct FSwimmer
	{
		TWeakObjectPtr<ACharacter> Character;
		float Left = 0.f; // seconds
		TWeakObjectPtr<UNiagaraComponent> Ripples;
	};
	TArray<FSwimmer> Swimmers;
};
