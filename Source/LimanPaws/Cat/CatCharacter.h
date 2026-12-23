#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CatCharacter.generated.h"

class UCameraComponent;
class UCatBehaviorComponent;
class UCatControls;
class UCatMovementComponent;
class UCatPoseComponent;
class UCatStaminaComponent;
class UCatVoiceComponent;
class UInteractionComponent;
class USpringArmComponent;
struct FInputActionValue;

/** The player's cat. Turns button presses into requests; the components do the work. */
UCLASS()
class LIMANPAWS_API ACatCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	explicit ACatCharacter(const FObjectInitializer& ObjectInitializer);

	UCatMovementComponent* GetCatMovement() const;
	UCatBehaviorComponent* GetBehavior() const { return Behavior; }
	UCatStaminaComponent* GetStamina() const { return Stamina; }
	UCatPoseComponent* GetPose() const { return Pose; }
	UInteractionComponent* GetInteraction() const { return Interaction; }
	const UCatControls& GetControls() const { return *Controls; }

	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

private:
	void HandleMove(const FInputActionValue& Value);
	void HandleLook(const FInputActionValue& Value);
	void HandleLookStick(const FInputActionValue& Value);
	void Look(const FVector2D& Turn); // degrees
	void CircleLegs(const AActor& Person);

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatBehaviorComponent> Behavior;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatStaminaComponent> Stamina;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatPoseComponent> Pose;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatVoiceComponent> Voice;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UInteractionComponent> Interaction;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<USpringArmComponent> CameraArm;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<UCatControls> Controls;
};
