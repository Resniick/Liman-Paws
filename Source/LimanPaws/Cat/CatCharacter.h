#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CatCharacter.generated.h"

class UCameraComponent;
class UCatBalanceComponent;
class UCatBehaviorComponent;
class UCatClimbComponent;
class UCatControls;
class UCatEdgeComponent;
class UCatFightComponent;
class UCatLeapComponent;
class UCatMovementComponent;
class UCatPoseComponent;
class UCatStaminaComponent;
class UCatSwimComponent;
class UCatTracksComponent;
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
	UCatLeapComponent* GetLeap() const { return Leap; }
	UCatEdgeComponent* GetEdge() const { return Edge; }
	UCatClimbComponent* GetClimb() const { return Climb; }
	UInteractionComponent* GetInteraction() const { return Interaction; }
	UCatFightComponent* GetFight() const { return Fight; }
	UCatSwimComponent* GetSwim() const { return Swim; }
	const UCatControls& GetControls() const { return *Controls; }

	/** Gathers itself first, then leaps. On a wall or a trunk it lets go, and in a fight it hops back. */
	virtual void Jump() override;

	/** Sits still at a place, on a chair or a seat, until Unsettle. Nothing moves the cat meanwhile. */
	void Settle(const FVector& At, const FRotator& Facing);

	/** The keys or the stick as they are pushed: X to the right and Y forward, from -1 to 1, wherever the camera looks. */
	void Push(const FVector2D& Way);
	FVector2D GetPush() const { return Pushed; }

	/** Seconds since the player last turned the camera. */
	float GetSinceLook() const { return SinceLook; }

	/** Looks from further away and a little higher, in cm, from something larger than a cat. 0 is as usual. */
	void StandBack(float Away, float Up = 0.f, float Wider = 0.f);
	void Unsettle(const FVector& DownAt);

	/** Takes it to another place that looks the same, in the middle of what it is doing: its speed, its view and its paws go along. */
	void Carry(const FTransform& Change);
	bool IsSettled() const { return bSettled; }

	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

private:
	void HandleMove(const FInputActionValue& Value);
	void HandleLook(const FInputActionValue& Value);
	void HandleLookStick(const FInputActionValue& Value);
	void Look(const FVector2D& Turn);

	/** Closer the further up it looks, so that the ground never pushes it into the cat. */
	void PlaceCamera(); // degrees

	/** While the cat floats or sits in a boat, the camera does not dip into the water, however far up one looks. */
	void KeepCameraDry();

	/** Follows the outline of someone's legs with one side against them. */
	void RubAgainst(const AActor& Who, float DeltaSeconds);

	/** A person takes up more room than their legs do. While rubbing, the cat may come closer than that. */
	void AllowClose(AActor& Who);
	void EndClose();

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatBehaviorComponent> Behavior;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatStaminaComponent> Stamina;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatLeapComponent> Leap;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatEdgeComponent> Edge;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatBalanceComponent> Balance;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatClimbComponent> Climb;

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

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatFightComponent> Fight;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatSwimComponent> Swim;

	UPROPERTY(VisibleAnywhere, Category = "Cat")
	TObjectPtr<UCatTracksComponent> Tracks;

	UPROPERTY()
	TObjectPtr<UCatControls> Controls;

	/** Whose legs the cat may come close to. Until it has walked away again, also after rubbing. */
	TWeakObjectPtr<AActor> CloseTo;
	float RubDirection = 1.f; // 1 keeps them on the right, -1 on the left
	float BlockedFor = 0.f;   // seconds of rubbing without getting anywhere
	bool bSettled = false;

	FVector2D Pushed = FVector2D::ZeroVector;
	float SinceLook = 0.f;                                      // seconds
	float FurtherAway = 0.f, FurtherUp = 0.f, FurtherWide = 0.f; // cm, cm and degrees the camera is heading for
	float Away = 0.f, Up = 0.f, Wide = 0.f;                     // and where it is
};
