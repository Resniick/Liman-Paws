#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CatSwimComponent.generated.h"

class ACatCharacter;
class AWaterReturnVolume;
class UNiagaraComponent;

/** Swimming: afloat with the head up, diving for as long as the breath lasts, and clambering out. */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatSwimComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr float SwimSpeed = 250.f;     // cm/s
	static constexpr float BreathSeconds = 20.f;

	UCatSwimComponent();

	bool IsSwimming() const { return bSwimming; }
	bool IsUnder() const { return bUnder; }

	/** 1 is full lungs, 0 none. */
	float GetBreath() const { return Breath; }

	/** Comes up if it is diving, and otherwise tries to clamber out onto what is ahead. */
	void Jump();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Begin(const AWaterReturnVolume& Water);
	void End();
	bool ClimbOut();
	void Tint(float Surface) const;

	/** The height of the ground under a place in the water, if there is any within reach. */
	TOptional<float> GroundAt(const FVector& Place, float From, float To) const;

	UPROPERTY()
	TObjectPtr<ACatCharacter> Cat;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> Ripples;

	bool bSwimming = false;
	bool bUnder = false;
	float Breath = 1.f;
	float Time = 0.f;           // seconds in the water
	float ClimbingOut = 0.f;    // seconds left of a clamber, in which nothing takes it back
	float LedgeHeight = 0.f;    // cm, what it clambers onto
	FVector Out = FVector::ZeroVector;
};
