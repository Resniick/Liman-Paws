#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "LimanParticleLibrary.generated.h"

class UMaterialInterface;
class UNiagaraSystem;

/** One kind of particle, described by a line of shader code for each thing about it. */
USTRUCT(BlueprintType)
struct FLimanParticles
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	TObjectPtr<UMaterialInterface> Material;

	/** How many appear at once when it starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	int32 Burst = 0;

	/** How many more appear each second, as a number or as shader code. Empty is none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	FString Rate;

	/** How long new ones keep coming, in seconds. 0 is for ever. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	float Seconds = 1.f;

	/** What a new particle is like: "Particles.Velocity" and so on, each with its code. Set in this order, so later ones may use earlier ones. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	TMap<FName, FString> Born;

	/** What happens to it every frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	TMap<FName, FString> Lives;

	/** Lies flat on the water instead of facing the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	bool bFlat = false;

	/** Drawn out along the way it flies. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	bool bStretched = false;

	/** Moves and grows with the whole. Otherwise each particle stays where it is in the world while the whole moves on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	bool bTogether = false;

	/** How far from the middle it can get, in cm. Nothing is drawn when all of that is out of sight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Liman Paws")
	FVector Reach = FVector(300.f);
};

/** Builds particle systems from what Tools/make_particles.py says, so nobody has to click them together. */
UCLASS()
class ULimanParticleLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Makes a particle system, without saving it. Gives an empty text, or what went wrong. */
	UFUNCTION(BlueprintCallable, Category = "Liman Paws")
	static FString MakeParticles(const FString& Path, const TArray<FLimanParticles>& Kinds);
};
