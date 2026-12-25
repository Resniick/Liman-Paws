#include "Cat/CatCharacter.h"

#include "Camera/CameraComponent.h"
#include "Cat/CatBalanceComponent.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatControls.h"
#include "Cat/CatEdgeComponent.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatLeapComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "Cat/CatVoiceComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputMappingContext.h"
#include "Core/LimanSettings.h"
#include "Interaction/InteractionComponent.h"
#include "World/RecoveryPoint.h"

namespace
{
	constexpr float CapsuleRadius = 12.f;
	constexpr float CapsuleHalfHeight = 14.f;

	/** Between the cat's middle and a leg it rubs against, in cm: half its width, and what the pose leans over. */
	constexpr float RubGap = UCatPoseComponent::Flank + 1.4f;
	constexpr float TurnRoundAfter = 0.5f; // seconds

	/** Camera turning speed for the gamepad stick, in degrees per second. */
	constexpr float StickTurnSpeed = 170.f;
	constexpr float MouseTurnSpeed = 1.8f;
}

ACatCharacter::ACatCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCatMovementComponent>(CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
	BaseEyeHeight = 10.f;
	bUseControllerRotationYaw = false; // The cat turns towards where it walks, not where the camera looks.

	Behavior = CreateDefaultSubobject<UCatBehaviorComponent>(TEXT("Behavior"));
	Stamina = CreateDefaultSubobject<UCatStaminaComponent>(TEXT("Stamina"));
	Leap = CreateDefaultSubobject<UCatLeapComponent>(TEXT("Leap"));
	Edge = CreateDefaultSubobject<UCatEdgeComponent>(TEXT("Edge"));
	Balance = CreateDefaultSubobject<UCatBalanceComponent>(TEXT("Balance"));
	Climb = CreateDefaultSubobject<UCatClimbComponent>(TEXT("Climb"));
	Voice = CreateDefaultSubobject<UCatVoiceComponent>(TEXT("Voice"));
	Interaction = CreateDefaultSubobject<UInteractionComponent>(TEXT("Interaction"));

	Pose = CreateDefaultSubobject<UCatPoseComponent>(TEXT("Pose"));
	Pose->SetupAttachment(GetCapsuleComponent());
	Pose->SetRelativeLocation(FVector(0.f, 0.f, -CapsuleHalfHeight));

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(GetCapsuleComponent());
	CameraArm->TargetArmLength = 210.f;
	CameraArm->SocketOffset = FVector(0.f, 0.f, 35.f);
	CameraArm->ProbeSize = 8.f;
	CameraArm->bUsePawnControlRotation = true;
	CameraArm->bEnableCameraLag = true;
	CameraArm->CameraLagSpeed = 12.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm);
	Camera->SetFieldOfView(80.f);
}

void ACatCharacter::Jump()
{
	if (Climb->IsClimbing())
	{
		Climb->LetGo();
		return;
	}
	Leap->Request(/*bPlain*/ Climb->SeesHold(Leap->GetWay()));
}

void ACatCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	Controls = UCatControls::Create(this);
}

void ACatCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
	if (!ARecoveryPoint::Recover(*this))
	{
		Super::FellOutOfWorld(DamageType);
	}
}

UCatMovementComponent* ACatCharacter::GetCatMovement() const
{
	return CastChecked<UCatMovementComponent>(GetCharacterMovement());
}

void ACatCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AActor* Who = Behavior->GetTarget();
	if (CloseTo.IsStale() || (Who && Who != CloseTo))
	{
		EndClose();
	}
	if (Who)
	{
		if (!CloseTo.IsValid())
		{
			AllowClose(*Who);
		}
		RubAgainst(*Who, DeltaSeconds);
		return;
	}

	Pose->SetRubSide(0.f);
	if (const AActor* Left = CloseTo.Get())
	{
		FVector Out;
		if (UCatInterestComponent::GapToLegs(*Left, GetActorLocation(), Out) < UCatPoseComponent::Flank)
		{
			AddMovementInput(Out * 2.f); // Around the legs, not through them.
		}
		if (FVector::Dist2D(GetActorLocation(), Left->GetActorLocation()) > Left->GetSimpleCollisionRadius() + CapsuleRadius + 1.f)
		{
			EndClose();
		}
	}
}

void ACatCharacter::AllowClose(AActor& Who)
{
	CloseTo = &Who;
	BlockedFor = 0.f;
	GetCapsuleComponent()->IgnoreActorWhenMoving(&Who, true);
	if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Who.GetRootComponent()))
	{
		Body->IgnoreActorWhenMoving(this, true);
	}

	// Go round the way the cat is already heading.
	FVector Out;
	UCatInterestComponent::GapToLegs(Who, GetActorLocation(), Out);
	RubDirection = FVector::CrossProduct(Out, GetActorForwardVector()).Z < 0.f ? -1.f : 1.f;
}

void ACatCharacter::EndClose()
{
	GetCapsuleComponent()->ClearMoveIgnoreActors();
	if (AActor* Who = CloseTo.Get())
	{
		if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Who->GetRootComponent()))
		{
			Body->IgnoreActorWhenMoving(this, false);
		}
	}
	CloseTo = nullptr;
}

void ACatCharacter::RubAgainst(const AActor& Who, float DeltaSeconds)
{
	BlockedFor = GetVelocity().Size2D() < 5.f ? BlockedFor + DeltaSeconds : 0.f;
	if (BlockedFor > TurnRoundAfter)
	{
		RubDirection = -RubDirection; // Something is in the way. Perhaps it is free on the other side.
		BlockedFor = 0.f;
	}
	FVector Out;
	const float TooFar = UCatInterestComponent::GapToLegs(Who, GetActorLocation(), Out) - RubGap;
	const FVector Around = FVector(-Out.Y, Out.X, 0.f) * RubDirection;
	AddMovementInput((Around - Out * FMath::Clamp(TooFar / 5.f, -1.5f, 3.f)).GetSafeNormal());
	GetCatMovement()->LegSpeed = Who.GetVelocity().Size2D();
	Behavior->bAtTarget = TooFar < 8.f;
	Pose->SetRubSide(RubDirection * FMath::Clamp(1.f - TooFar / 12.f, 0.f, 1.f));
}

void ACatCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (UEnhancedInputLocalPlayerSubsystem* Input = Player ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()) : nullptr)
	{
		Input->ClearAllMappings();
		Input->AddMappingContext(Controls->Mapping, 0);
	}
}

void ACatCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	Input->BindAction(Controls->Move, ETriggerEvent::Triggered, this, &ACatCharacter::HandleMove);
	Input->BindAction(Controls->Look, ETriggerEvent::Triggered, this, &ACatCharacter::HandleLook);
	Input->BindAction(Controls->LookStick, ETriggerEvent::Triggered, this, &ACatCharacter::HandleLookStick);
	Input->BindAction(Controls->Jump, ETriggerEvent::Started, this, &ACharacter::Jump);
	Input->BindAction(Controls->Jump, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

	Input->BindActionValueLambda(Controls->Sprint, ETriggerEvent::Started, [this](const FInputActionValue&) { GetCatMovement()->bWantsToSprint = true; });
	Input->BindActionValueLambda(Controls->Sprint, ETriggerEvent::Completed, [this](const FInputActionValue&) { GetCatMovement()->bWantsToSprint = false; });
	Input->BindActionValueLambda(Controls->Stalk, ETriggerEvent::Started, [this](const FInputActionValue&) { GetCatMovement()->bWantsToStalk ^= true; });
	Input->BindActionValueLambda(Controls->Hurry, ETriggerEvent::Started, [this](const FInputActionValue&) { GetCatMovement()->bWantsToHurry ^= true; });

	Input->BindActionValueLambda(Controls->Meow, ETriggerEvent::Started, [this](const FInputActionValue&) { Behavior->RequestAction(ECatAction::Meow); });
	Input->BindActionValueLambda(Controls->Swipe, ETriggerEvent::Started, [this](const FInputActionValue&) { Behavior->RequestAction(ECatAction::Swipe); });
	Input->BindActionValueLambda(Controls->Interact, ETriggerEvent::Started, [this](const FInputActionValue&) { Interaction->Interact(); });

	// Held: asked for every frame, so the cat starts as soon as it can.
	for (const TPair<UInputAction*, ECatAction>& Held : { TPair<UInputAction*, ECatAction>(Controls->Purr, ECatAction::Purr), TPair<UInputAction*, ECatAction>(Controls->Groom, ECatAction::Groom) })
	{
		const ECatAction Action = Held.Value;
		Input->BindActionValueLambda(Held.Key, ETriggerEvent::Triggered, [this, Action](const FInputActionValue&) { Behavior->RequestAction(Action); });
		Input->BindActionValueLambda(Held.Key, ETriggerEvent::Completed, [this, Action](const FInputActionValue&)
		{
			if (Behavior->GetCurrentAction() == Action)
			{
				Behavior->StopAction();
			}
		});
	}
}

void ACatCharacter::HandleMove(const FInputActionValue& Value)
{
	if (Behavior->GetTarget())
	{
		return; // Busy with someone's legs.
	}
	const FVector2D Push = Value.Get<FVector2D>();
	if (const APlayerController* Player = GetController<APlayerController>())
	{
		float X = 0.f, Y = 0.f;
		Player->GetInputAnalogStickState(EControllerAnalogStick::CAS_LeftStick, X, Y);
		if (const float Out = FVector2D(X, Y).Size(); Out > 0.25f) // A stick tells how much of a hurry the cat is in.
		{
			bool& bHurry = GetCatMovement()->bWantsToHurry;
			bHurry = Out > (bHurry ? 0.75f : 0.88f);
		}
	}
	const FRotator Facing(0.f, GetControlRotation().Yaw, 0.f);
	AddMovementInput(Facing.Vector(), Push.Y);
	AddMovementInput(FRotationMatrix(Facing).GetUnitAxis(EAxis::Y), Push.X);
}

void ACatCharacter::HandleLook(const FInputActionValue& Value)
{
	Look(Value.Get<FVector2D>() * MouseTurnSpeed * ULimanSettings::Get().GetMouseSensitivity());
}

void ACatCharacter::HandleLookStick(const FInputActionValue& Value)
{
	Look(Value.Get<FVector2D>() * StickTurnSpeed * GetWorld()->GetDeltaSeconds());
}

void ACatCharacter::Look(const FVector2D& Turn)
{
	AddControllerYawInput(Turn.X);
	AddControllerPitchInput(ULimanSettings::Get().IsLookInverted() ? -Turn.Y : Turn.Y);
}
