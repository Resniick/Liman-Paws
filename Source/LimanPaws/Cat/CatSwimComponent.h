#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CatSwimComponent.generated.h"

class ACatCharacter;
class AWaterReturnVolume;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraComponent;

/** Swimming: afloat with the head up, under water any way it looks for as long as the breath lasts, and clambering out. */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatSwimComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr float SwimSpeed = 250.f;     // cm/s
	static constexpr float HurriedSpeed = 350.f;  // cm/s at the surface, when it sprints
	static constexpr float DiveSpeed = 300.f;     // cm/s under water
	static constexpr float DartSpeed = 460.f;     // cm/s under water, when it sprints. That takes twice the breath.
	static constexpr float BreathSeconds = 30.f;

	UCatSwimComponent();

	bool IsSwimming() const { return bSwimming; }
	bool IsUnder() const { return bUnder; }

	/** It steers up and down too, instead of floating. */
	bool IsDiving() const;

	/** How the wave under it tips it: degrees nose up, and degrees over to the right. */
	const FVector2D& GetLean() const { return Lean; }

	/** Where it swims under water when it goes forward, for someone who looks this way. A camera that hangs a little above it, as it always does, means straight on. */
	static FVector WayFrom(const FRotator& View);

	/** cm/s, for how it swims now. */
	float GetMaxSpeed() const;

	/** 1 is full lungs, 0 none. */
	float GetBreath() const { return Breath; }

	/** Comes up if it is diving, and otherwise tries to clamber out onto what is ahead. */
	void Jump();

	/** What the camera sees through while it is in the water. Its number Surface is the height of that, in cm. */
	UPROPERTY(EditAnywhere, Category = "Swimming")
	TObjectPtr<UMaterialInterface> UnderWater;

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Begin(const AWaterReturnVolume& Water);
	void End();
	bool ClimbOut();
	void Tint(float Surface);
	void Bubble();

	/** The height of the ground under a place in the water, if there is any within reach. */
	TOptional<float> GroundAt(const FVector& Place, float From, float To) const;

	UPROPERTY()
	TObjectPtr<ACatCharacter> Cat;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> Ripples;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> Bubbles;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Look;

	bool bSwimming = false;
	bool bUnder = false;
	bool bWasDiving = false;
	float Sinking = 0.f;        // seconds left of the first plunge, which nobody has to steer
	float Breath = 1.f;
	float Time = 0.f;           // seconds in the water
	float ClimbingOut = 0.f;    // seconds left of a clamber, in which nothing takes it back
	float LedgeHeight = 0.f;    // cm, what it clambers onto
	FVector Out = FVector::ZeroVector;
	FVector2D Lean = FVector2D::ZeroVector; // degrees
};
