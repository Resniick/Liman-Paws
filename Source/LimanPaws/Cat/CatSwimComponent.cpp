#include "Cat/CatSwimComponent.h"

#include "Camera/CameraComponent.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "World/WaterReturnVolume.h"

namespace LimanSwim
{
	constexpr float FloatsAt = 6.f;    // cm the middle of the cat lies under the surface
	constexpr float Sinks = 4.f;       // cm under the surface at which it starts to swim
	constexpr float HeadUnder = 22.f;  // cm under the surface from which it holds its breath
	constexpr float DiveDepth = 80.f;  // cm under the surface
	constexpr float DiveSpeed = 140.f; // cm/s up and down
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
	Cat->GetCatMovement()->BrakingDecelerationFlying = 500.f;
	Cat->GetCatMovement()->AddTickPrerequisiteComponent(this); // How high it floats is set before it moves.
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
	Movement->Velocity *= 0.4f;
	Movement->bWantsToStalk = false;
	if (Water.PaddleLook)
	{
		Ripples = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Water.PaddleLook, Cat->GetActorLocation());
	}
}

void UCatSwimComponent::End()
{
	bSwimming = false;
	bUnder = false;
	Cat->GetCatMovement()->bWantsToStalk = false;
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
	if (!AWaterReturnVolume::SurfaceAt(*GetWorld(), Cat->GetActorLocation(), Surface) || Cat->GetActorLocation().Z < Surface - 20.f)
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

void UCatSwimComponent::Tint(float Surface) const
{
	UCameraComponent* Camera = Cat->FindComponentByClass<UCameraComponent>();
	if (!Camera)
	{
		return;
	}
	const bool bDeep = Camera->GetComponentLocation().Z < Surface;
	Camera->PostProcessSettings.bOverride_SceneColorTint = bDeep;
	Camera->PostProcessSettings.SceneColorTint = FLinearColor(0.3f, 0.75f, 0.85f);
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
	bUnder = Here.Z < Surface - LimanSwim::HeadUnder;
	Breath = bUnder ? FMath::Max(Breath - DeltaTime / BreathSeconds, 0.f) : FMath::Min(Breath + DeltaTime / LimanSwim::Refill, 1.f);
	const float Wanted = Movement->bWantsToStalk ? Surface - LimanSwim::DiveDepth : Surface - LimanSwim::FloatsAt + 1.5f * FMath::Sin(Time * 5.f);
	Movement->Velocity.Z = FMath::Clamp((Wanted - Here.Z) * 6.f, -LimanSwim::DiveSpeed, LimanSwim::DiveSpeed);
	if (Ripples)
	{
		Ripples->SetWorldLocation(FVector(Here.X, Here.Y, Surface));
	}
}
