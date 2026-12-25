#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CatStaminaComponent.generated.h"

/** The cat's energy. Sprinting spends it; moving normally restores it, and resting restores it faster. */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatStaminaComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Stamina")
	float Max = 100.f;

	/** Per second. */
	UPROPERTY(EditAnywhere, Category = "Stamina")
	float SprintCost = 6.f;

	/** Per second. */
	UPROPERTY(EditAnywhere, Category = "Stamina")
	float Recovery = 10.f;

	/** Per second, while grooming or loafing. */
	UPROPERTY(EditAnywhere, Category = "Stamina")
	float RestingRecovery = 30.f;

	/** After running out, the cat needs this much back before it can sprint again. Prevents stuttering at zero. */
	UPROPERTY(EditAnywhere, Category = "Stamina")
	float SprintAgainAt = 20.f;

	/** Moves time forward. Called once per frame by the cat's movement. */
	void Advance(float Seconds, bool bSprinting, bool bResting);

	/** Uses some at once, for anything but sprinting. */
	void Spend(float Amount);

	/** Strong enough for sprinting and climbing. */
	bool CanSprint() const { return !bExhausted; }
	float Get() const { return Current; }

private:
	float Current = 100.f;
	bool bExhausted = false;
};
