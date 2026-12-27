#include "Cat/CatCharacter.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cat/CatBalanceComponent.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatControls.h"
#include "Cat/CatEdgeComponent.h"
#include "Cat/CatFightComponent.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatLeapComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "Cat/CatSwimComponent.h"
#include "Cat/CatTracksComponent.h"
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
#include "World/WaterReturnVolume.h"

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

	constexpr float CameraAway = 210.f;    // cm behind the cat
	constexpr float CameraNear = 68.f;     // cm, when it looks up as far as it can
	constexpr float CameraHeight = 35.f;   // cm above the middle of the cat
	constexpr float CameraSize = 8.f;      // cm
	constexpr float CameraWidth = 80.f;    // degrees
	constexpr float HighestLook = 35.f;    // degrees up
	constexpr float LowestLook = -80.f;    // degrees
	constexpr float DryBy = 13.f;         // cm the camera stays above the waves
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
	Fight = CreateDefaultSubobject<UCatFightComponent>(TEXT("Fight"));
	Swim = CreateDefaultSubobject<UCatSwimComponent>(TEXT("Swim"));
	Tracks = CreateDefaultSubobject<UCatTracksComponent>(TEXT("Tracks"));

	Pose = CreateDefaultSubobject<UCatPoseComponent>(TEXT("Pose"));
	Pose->SetupAttachment(GetCapsuleComponent());
	Pose->SetRelativeLocation(FVector(0.f, 0.f, -CapsuleHalfHeight));

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(GetCapsuleComponent());
	CameraArm->TargetArmLength = CameraAway;
	CameraArm->TargetOffset = FVector(0.f, 0.f, CameraHeight);
	CameraArm->ProbeSize = CameraSize;
	CameraArm->bUsePawnControlRotation = true;
	CameraArm->bEnableCameraLag = true;
	CameraArm->CameraLagSpeed = 12.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm);
	Camera->SetFieldOfView(CameraWidth);
}

void ACatCharacter::Jump()
{
	if (bSettled)
	{
		return;
	}
	if (Fight->IsFighting())
	{
		Fight->Dodge();
		return;
	}
	if (Climb->IsClimbing())
	{
		Climb->LetGo();
		return;
	}
	if (Swim->IsSwimming())
	{
		Swim->Jump();
		return;
	}
	Leap->Request(/*bPlain*/ Climb->SeesHold(Leap->GetWay()));
}

void ACatCharacter::Settle(const FVector& At, const FRotator& Facing)
{
	bSettled = true;
	Behavior->StopAction();
	EndClose();
	UCatMovementComponent* Movement = GetCatMovement();
	Movement->bWantsToSprint = false;
	Movement->bWantsToStalk = false;
	Movement->StopMovementImmediately();
	Movement->DisableMovement();
	SetActorEnableCollision(false);
	SetActorLocationAndRotation(At, Facing);
	Pose->bSits = true;
}

void ACatCharacter::Unsettle(const FVector& DownAt)
{
	if (!bSettled)
	{
		return;
	}
	bSettled = false;
	Pose->bSits = false;
	Pose->LookAt(nullptr);
	SetActorLocation(DownAt);
	SetActorEnableCollision(true);
	GetCatMovement()->SetMovementMode(MOVE_Falling);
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
	SinceLook += DeltaSeconds;
	Away = FMath::FInterpTo(Away, FurtherAway, DeltaSeconds, 2.5f);
	Up = FMath::FInterpTo(Up, FurtherUp, DeltaSeconds, 2.5f);
	Wide = FMath::FInterpTo(Wide, FurtherWide, DeltaSeconds, 2.5f);
	PlaceCamera();
	KeepCameraDry();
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

void ACatCharacter::Push(const FVector2D& Way)
{
	Pushed = FVector2D(FMath::Clamp(Way.X, -1.0, 1.0), FMath::Clamp(Way.Y, -1.0, 1.0));
}

void ACatCharacter::StandBack(float InAway, float InUp, float InWider)
{
	FurtherAway = InAway;
	FurtherUp = InUp;
	FurtherWide = InWider;
}

void ACatCharacter::Carry(const FTransform& Change)
{
	SetActorTransform(GetActorTransform() * Change, false, nullptr, ETeleportType::TeleportPhysics);
	GetCatMovement()->Velocity = Change.TransformVector(GetCatMovement()->Velocity);
	Pose->Carry(Change);
	if (Controller)
	{
		FRotator View = Controller->GetControlRotation();
		View.Yaw += Change.Rotator().Yaw;
		Controller->SetControlRotation(View);
	}
	// The camera trails behind, and has to trail as far behind there.
	CameraArm->PreviousDesiredLoc = Change.TransformPosition(CameraArm->PreviousDesiredLoc);
	CameraArm->PreviousArmOrigin = Change.TransformPosition(CameraArm->PreviousArmOrigin);
	CameraArm->PreviousDesiredRot.Yaw += Change.Rotator().Yaw;
}

void ACatCharacter::PlaceCamera()
{
	const float LooksUp = FMath::Clamp(FRotator::NormalizeAxis(GetControlRotation().Pitch) / HighestLook, 0.f, 1.f);
	CameraArm->TargetArmLength = FMath::Lerp(CameraAway, CameraNear, LooksUp) + Away;
	Camera->SetFieldOfView(CameraWidth + Wide);

	// It turns around a place above the cat, or lower under a bench or a table.
	const FVector Here = GetActorLocation();
	FHitResult Roof;
	const bool bLow = GetWorld()->SweepSingleByChannel(Roof, Here, Here + FVector(0.f, 0.f, CameraHeight), FQuat::Identity, ECC_Camera,
		FCollisionShape::MakeSphere(CameraSize), FCollisionQueryParams(SCENE_QUERY_STAT(CatCamera), false, this));
	CameraArm->TargetOffset.Z = Up + (bLow && !bSettled ? CameraHeight * Roof.Time / 2.f : CameraHeight); // Halfway, or there is no room to look down from.
}

void ACatCharacter::KeepCameraDry()
{
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player || !Player->PlayerCameraManager)
	{
		return;
	}
	const FVector Eye = Camera->GetComponentLocation();
	float Surface = 0.f, Highest = HighestLook;
	if (!Swim->IsUnder() && !Swim->IsDiving() && AWaterReturnVolume::SurfaceAt(*GetWorld(), Eye, Surface))
	{
		const float Over = GetActorLocation().Z + CameraArm->TargetOffset.Z - Surface - AWaterReturnVolume::WaveAt(*GetWorld(), Eye) - DryBy;
		Highest = FMath::Clamp(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Over / CameraArm->TargetArmLength, -1.f, 1.f))), -30.f, HighestLook);
	}
	// It goes there gently when a dive ends with a look at the sky.
	float& Now = Player->PlayerCameraManager->ViewPitchMax;
	Now = Now > Highest ? FMath::Max(FMath::FInterpTo(FMath::Min(Now, FMath::Max(Highest, FRotator::NormalizeAxis(GetControlRotation().Pitch))), Highest, GetWorld()->GetDeltaSeconds(), 6.f), Highest) : Highest;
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
	if (Player && Player->PlayerCameraManager)
	{
		Player->PlayerCameraManager->ViewPitchMax = HighestLook;
		Player->PlayerCameraManager->ViewPitchMin = LowestLook;
	}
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
	Input->BindActionValueLambda(Controls->Move, ETriggerEvent::Completed, [this](const FInputActionValue&) { Push(FVector2D::ZeroVector); });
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
	Input->BindActionValueLambda(Controls->Interact, ETriggerEvent::Started, [this](const FInputActionValue&) { Fight->IsFighting() ? Fight->End() : void(Interaction->Interact()); });

	// Held: asked for every frame, so the cat starts as soon as it can.
	for (const TPair<UInputAction*, ECatAction>& Held : { TPair<UInputAction*, ECatAction>(Controls->Purr, ECatAction::Purr), TPair<UInputAction*, ECatAction>(Controls->Groom, ECatAction::Groom), TPair<UInputAction*, ECatAction>(Controls->Arch, ECatAction::Arch) })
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
	Push(Value.Get<FVector2D>());
	if (Behavior->GetTarget())
	{
		return; // Busy with someone's legs.
	}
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
	AddMovementInput(Swim->IsDiving() ? UCatSwimComponent::WayFrom(GetControlRotation()) : Facing.Vector(), Pushed.Y);
	AddMovementInput(FRotationMatrix(Facing).GetUnitAxis(EAxis::Y), Pushed.X);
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
	SinceLook = Turn.IsNearlyZero(0.02) ? SinceLook : 0.f;
	AddControllerYawInput(Turn.X);
	AddControllerPitchInput(ULimanSettings::Get().IsLookInverted() ? -Turn.Y : Turn.Y);
}
