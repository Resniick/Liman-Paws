#include "Cat/CatSwimComponent.h"

#include "Camera/CameraComponent.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "World/WaterReturnVolume.h"

namespace LimanSwim
{
	constexpr float FloatsAt = 10.f;   // cm the middle of the cat lies under the surface
	constexpr float Sinks = 4.f;       // cm under the surface at which it starts to swim
	constexpr float HeadUnder = 22.f;  // cm under the surface from which it holds its breath
	constexpr float DiveDepth = 95.f;  // cm under the surface: how deep the first plunge goes by itself
	constexpr float PlungeSpeed = 170.f; // cm/s down
	constexpr float RiseSpeed = 230.f; // cm/s up, when it comes up for air
	constexpr float Glide = 130.f;     // cm/s2: how soon the water stops it
	constexpr float Stop = 500.f;      // cm/s2, for everything else that floats in the air
	constexpr float LevelLook = -13.f; // degrees: where the camera points when the cat swims straight on
	constexpr float Steady = 7.f;      // degrees off that which mean nothing
	constexpr float Steepest = 72.f;   // degrees up or down
	constexpr float Refill = 2.f;      // seconds for a full breath
	constexpr float Reach = 125.f;     // cm above the surface it can clamber
	constexpr float Gravity = 980.f;   // cm/s2
}

UCatSwimComponent::UCatSwimComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCatSwimComponent::BeginPlay()
{
	Super::BeginPlay();
	Cat = CastChecked<ACatCharacter>(GetOwner());
	Cat->GetCatMovement()->BrakingDecelerationFlying = LimanSwim::Stop;
	Cat->GetCatMovement()->AddTickPrerequisiteComponent(this); // How high it floats is set before it moves.
}

bool UCatSwimComponent::IsDiving() const
{
	return bSwimming && Cat->GetCatMovement()->bWantsToStalk;
}

FVector UCatSwimComponent::WayFrom(const FRotator& View)
{
	const float Off = FRotator::NormalizeAxis(View.Pitch) - LimanSwim::LevelLook;
	const float Pitch = FMath::Sign(Off) * FMath::Max(FMath::Abs(Off) - LimanSwim::Steady, 0.f) * 1.2f;
	return FRotator(FMath::Clamp(Pitch, -LimanSwim::Steepest, LimanSwim::Steepest), View.Yaw, 0.f).Vector();
}

float UCatSwimComponent::GetMaxSpeed() const
{
	const bool bHurries = Cat->GetCatMovement()->bWantsToSprint;
	return IsDiving() ? (bHurries ? DartSpeed : DiveSpeed) : bHurries ? HurriedSpeed : SwimSpeed;
}

TOptional<float> UCatSwimComponent::GroundAt(const FVector& Place, float From, float To) const
{
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(SwimGround), false, Cat);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, FVector(Place.X, Place.Y, From), FVector(Place.X, Place.Y, To), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		&& !Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.6f)
	{
		return float(Hit.ImpactPoint.Z);
	}
	return {};
}

void UCatSwimComponent::Begin(const AWaterReturnVolume& Water)
{
	bSwimming = true;
	Time = 0.f;
	UCatMovementComponent* Movement = Cat->GetCatMovement();
	Movement->SetMovementMode(MOVE_Flying); // Held up by the water rather than the ground.
	Movement->BrakingDecelerationFlying = LimanSwim::Glide;
	Movement->Velocity *= 0.4f;
	Movement->bWantsToStalk = false;
	bWasDiving = false;
	if (Water.PaddleLook)
	{
		Ripples = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Water.PaddleLook, Cat->GetActorLocation());
	}
}

void UCatSwimComponent::End()
{
	bSwimming = false;
	bUnder = false;
	Lean = FVector2D::ZeroVector;
	Bubble();
	Cat->GetCatMovement()->bWantsToStalk = false;
	Cat->GetCatMovement()->BrakingDecelerationFlying = LimanSwim::Stop;
	if (Ripples)
	{
		Ripples->Deactivate(); // What is there already spreads out and fades.
		Ripples = nullptr;
	}
}

void UCatSwimComponent::Jump()
{
	UCatMovementComponent* Movement = Cat->GetCatMovement();
	if (Movement->bWantsToStalk)
	{
		Movement->bWantsToStalk = false;
		return;
	}
	ClimbOut();
}

bool UCatSwimComponent::ClimbOut()
{
	float Surface = 0.f;
	if (!AWaterReturnVolume::SurfaceAt(*GetWorld(), Cat->GetActorLocation(), Surface))
	{
		return false;
	}
	Surface += AWaterReturnVolume::WaveAt(*GetWorld(), Cat->GetActorLocation());
	if (Cat->GetActorLocation().Z < Surface - 20.f)
	{
		return false;
	}
	const FVector Here = Cat->GetActorLocation(), Ahead = Cat->GetActorForwardVector().GetSafeNormal2D();
	for (float Far = 18.f; Far <= 70.f; Far += 8.f)
	{
		const TOptional<float> Ledge = GroundAt(Here + Ahead * Far, Surface + LimanSwim::Reach, Surface - 20.f);
		if (!Ledge)
		{
			continue;
		}
		const float Feet = Here.Z - Cat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		LedgeHeight = *Ledge;
		const float Rise = FMath::Max(LedgeHeight - Feet, 0.f) + 25.f;
		Out = Ahead;
		ClimbingOut = 1.f;
		End();
		Cat->GetCatMovement()->SetMovementMode(MOVE_Falling);
		Cat->GetCatMovement()->Velocity = FVector(Ahead.X * 90.f, Ahead.Y * 90.f, FMath::Sqrt(2.f * LimanSwim::Gravity * Rise));
		return true;
	}
	return false;
}

void UCatSwimComponent::Tint(float Surface)
{
	UCameraComponent* Camera = Cat->FindComponentByClass<UCameraComponent>();
	if (!Camera)
	{
		return;
	}
	Surface += AWaterReturnVolume::WaveAt(*GetWorld(), Camera->GetComponentLocation());
	const bool bDeep = Camera->GetComponentLocation().Z < Surface;
	if (!Look && UnderWater && bDeep)
	{
		Look = UMaterialInstanceDynamic::Create(UnderWater, this);
	}
	if (Look)
	{
		Look->SetScalarParameterValue(TEXT("Surface"), Surface);
		Camera->AddOrUpdateBlendable(Look, bDeep ? 1.f : 0.f);
	}
}

void UCatSwimComponent::Bubble()
{
	if (!bUnder)
	{
		if (Bubbles)
		{
			Bubbles->Deactivate();
			Bubbles = nullptr;
		}
		return;
	}
	const FVector Nose = Cat->GetActorLocation() + Cat->GetVelocity().GetSafeNormal(1.f, Cat->GetActorForwardVector()) * 24.f;
	const AWaterReturnVolume* Water = Bubbles ? nullptr : AWaterReturnVolume::At(*GetWorld(), Nose);
	if (Water && Water->BubblesLook)
	{
		Bubbles = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Water->BubblesLook, Nose);
	}
	if (Bubbles)
	{
		Bubbles->SetWorldLocation(Nose);
	}
}

void UCatSwimComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UCatMovementComponent* Movement = Cat->GetCatMovement();
	const FVector Here = Cat->GetActorLocation();
	const float Half = Cat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	float Surface = 0.f;
	const bool bWater = AWaterReturnVolume::SurfaceAt(*GetWorld(), Here, Surface);
	Tint(bWater ? Surface : -UE_BIG_NUMBER);

	if (ClimbingOut > 0.f)
	{
		ClimbingOut -= DeltaTime;
		if (Here.Z - Half > LedgeHeight)
		{
			Movement->Velocity.X = Out.X * 130.f; // Over the edge, which stopped it on the way up.
			Movement->Velocity.Y = Out.Y * 130.f;
		}
		if (Movement->IsMovingOnGround() || ClimbingOut <= 0.f)
		{
			ClimbingOut = 0.f;
		}
		return;
	}
	if (!bSwimming)
	{
		Breath = FMath::Min(Breath + DeltaTime / LimanSwim::Refill, 1.f);
		const AWaterReturnVolume* Water = bWater && Here.Z < Surface - LimanSwim::Sinks && !Cat->IsSettled() ? AWaterReturnVolume::At(*GetWorld(), Here) : nullptr;
		// Not where it can stand: there it wades.
		if (Water && !GroundAt(Here, Here.Z, Surface - LimanSwim::HeadUnder))
		{
			Begin(*Water);
		}
		return;
	}

	if (Cat->IsSettled())
	{
		End(); // It sits in a boat.
		return;
	}
	// Shallow enough to stand, or swum out of the water altogether.
	const TOptional<float> Floor = GroundAt(Here + Cat->GetActorForwardVector() * 8.f, Here.Z, Surface - LimanSwim::HeadUnder);
	if (!bWater || (Floor && !Movement->bWantsToStalk))
	{
		End();
		if (Floor)
		{
			Cat->SetActorLocation(FVector(Here.X, Here.Y, *Floor + Half + 1.f) + Cat->GetActorForwardVector() * 8.f, true);
		}
		Movement->SetMovementMode(MOVE_Falling);
		return;
	}

	Time += DeltaTime;
	if (Breath <= 0.f)
	{
		Movement->bWantsToStalk = false;
	}
	// It rides the waves, and leans with them.
	const UWorld& World = *GetWorld();
	const float Wave = AWaterReturnVolume::WaveAt(World, Here), Top = Surface + Wave;
	const FVector Forward = Cat->GetActorForwardVector() * 30.f, Aside = Cat->GetActorRightVector() * 30.f;
	const auto LeanAlong = [&World, &Here](const FVector& Way) { return FMath::RadiansToDegrees(FMath::Atan2(AWaterReturnVolume::WaveAt(World, Here + Way) - AWaterReturnVolume::WaveAt(World, Here - Way), 60.f)); };
	Lean = FVector2D(LeanAlong(Forward), -LeanAlong(Aside));
	bUnder = Here.Z < Top - LimanSwim::HeadUnder;
	const bool bDarts = Movement->bWantsToSprint && Movement->Velocity.SizeSquared() > FMath::Square(DiveSpeed);
	Breath = bUnder ? FMath::Max(Breath - DeltaTime * (bDarts ? 2.f : 1.f) / BreathSeconds, 0.f) : FMath::Min(Breath + DeltaTime / LimanSwim::Refill, 1.f);
	if (Movement->bWantsToStalk && !bWasDiving)
	{
		Sinking = 0.9f;
	}
	bWasDiving = Movement->bWantsToStalk;
	if (Movement->bWantsToStalk)
	{
		Sinking = FMath::Max(Sinking - DeltaTime, 0.f);
		if (Sinking > 0.f && Here.Z > Top - LimanSwim::DiveDepth)
		{
			Movement->Velocity.Z = FMath::FInterpTo(Movement->Velocity.Z, -LimanSwim::PlungeSpeed, DeltaTime, 7.f);
		}
		else if (Here.Z > Top - LimanSwim::HeadUnder - 6.f && Movement->Velocity.Z > -10.f)
		{
			Movement->bWantsToStalk = false; // It has swum up to the surface.
		}
		else if (Movement->GetCurrentAcceleration().IsNearlyZero())
		{
			Movement->Velocity.Z = FMath::FInterpTo(Movement->Velocity.Z, 0.f, DeltaTime, 3.f); // Left alone, it neither sinks nor rises.
		}
	}
	else
	{
		const float Soon = FMath::Max(DeltaTime, 0.001f);
		const float Lifts = (AWaterReturnVolume::WaveAt(World, Here + Movement->Velocity * Soon, Soon) - Wave) / Soon; // cm/s
		const float Wanted = Top - LimanSwim::FloatsAt + 1.2f * FMath::Sin(Time * 2.6f);
		Movement->Velocity.Z = FMath::Clamp((Wanted - Here.Z) * 5.f + Lifts, -LimanSwim::PlungeSpeed, LimanSwim::RiseSpeed);
	}
	if (Ripples)
	{
		Ripples->SetWorldLocation(FVector(Here.X, Here.Y, Surface));
		Ripples->SetVisibility(!bUnder);
	}
	Bubble();
}
