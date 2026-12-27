#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WaterReturnVolume.generated.h"

class ACharacter;
class UBoxComponent;
class UNiagaraSystem;
class UPrimitiveComponent;
class USoundBase;

/** The sea, the river: the surface of water. What goes in splashes; a cat swims there, see UCatSwimComponent. */
UCLASS()
class LIMANPAWS_API AWaterReturnVolume : public AActor
{
	GENERATED_BODY()

public:
	AWaterReturnVolume();

	UPROPERTY(EditAnywhere, Category = "Water")
	TObjectPtr<USoundBase> Splash;

	/** Drops, foam and a ring where something goes in. */
	UPROPERTY(EditAnywhere, Category = "Water")
	TObjectPtr<UNiagaraSystem> SplashLook;

	/** Ripples and foam around something that paddles, for as long as it does. */
	UPROPERTY(EditAnywhere, Category = "Water")
	TObjectPtr<UNiagaraSystem> PaddleLook;

	/** Bubbles from something that swims under it. */
	UPROPERTY(EditAnywhere, Category = "Water")
	TObjectPtr<UNiagaraSystem> BubblesLook;

	/** The sea has waves, a pond has none. */
	UPROPERTY(EditAnywhere, Category = "Water")
	bool bWaves = false;

	/** How large a splash is when something falls in at this speed in cm/s. 1 is a jump off the quay. */
	static float SplashSize(float FallSpeed);

	/** Whether something falling from a place would end up in water, with nothing solid in between. Look is left out of it. */
	static bool IsBelow(const UWorld& World, const FVector& Place, const AActor* Look = nullptr);

	/** Whether a place is under water. */
	static bool Covers(const UWorld& World, const FVector& Place);

	/** The water around a place, or null. */
	static const AWaterReturnVolume* At(const UWorld& World, const FVector& Place);

	/** The height of the still water around a place, without its waves. False where there is none. */
	static bool SurfaceAt(const UWorld& World, const FVector& Place, float& OutSurface);

	/** How far a wave has lifted that surface right now, or in a moment. Negative in a trough. */
	static float WaveAt(const UWorld& World, const FVector& Place, float InSeconds = 0.f); // cm

private:
	UFUNCTION()
	void HandleEntered(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent, int32 BodyIndex, bool bFromSweep, const FHitResult& Hit);

	/** The top of the box is the surface. */
	UPROPERTY(VisibleAnywhere, Category = "Water")
	TObjectPtr<UBoxComponent> Water;
};
