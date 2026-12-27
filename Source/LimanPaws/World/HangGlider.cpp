#include "World/HangGlider.h"

#include "Cat/CatCharacter.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatSwimComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "World/Feather.h"
#include "World/Updraft.h"
#include "World/WaterReturnVolume.h"

#define LOCTEXT_NAMESPACE "Glider"

namespace LimanGlider
{
	constexpr float Cruise = 900.f;      // cm/s
	constexpr float Dive = 1700.f;       // cm/s
	constexpr float Slow = 560.f;        // cm/s, with the nose up
	constexpr float Sink = 130.f;        // cm/s at a cruise
	constexpr float DiveSink = 420.f;    // cm/s
	constexpr float SlowSink = 190.f;    // cm/s
	constexpr float Drag = 0.8f;         // how fast the speed comes to what it is heading for, per second
	constexpr float Gravity = 980.f;     // cm/s2
	constexpr float Trade = 0.55f;       // the share of speed that becomes height, and the other way
	constexpr float Updraft = 420.f;     // cm/s
	constexpr float MostBank = 42.f;     // degrees
	constexpr float BankRate = 2.6f;     // per second
	constexpr float Jump = 430.f;        // cm/s, up, from the jump
	constexpr float JumpTime = 1.5f;     // seconds
	constexpr float NeedsSpeed = 190.f;  // cm/s of running, to take off
	constexpr float FloatDown = 230.f;   // cm/s: how fast a cat that wears it falls at most
	constexpr float FlaresAt = 480.f;    // cm above the ground
	constexpr float LandSpeed = 400.f;   // cm/s, a cat at a run
	constexpr float LandSink = 45.f;     // cm/s
	constexpr float RunsOut = 1.1f;      // seconds
	constexpr float Catch = 170.f;       // cm, to a feather
	constexpr float WornUp = 34.f;       // cm it is carried higher than it hangs in the air, so that its bar clears the ground
	constexpr float LeftBehind = 2500.f; // cm
}

AHangGlider::AHangGlider()
{
	Prompt = LOCTEXT("Take", "Put on the hang glider");
	Seat = FVector(-15.f, 0.f, 0.f);
	ViewAway = 260.f;
	ViewUp = 40.f;
	ViewPitch = -16.f;
	Hull->SetBoxExtent(FVector(50.f, 50.f, 28.f));
}

void AHangGlider::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorTransform();
}

FText AHangGlider::GetPrompt() const
{
	return bFlying ? LOCTEXT("LetGo", "Let go") : GetRider() ? LOCTEXT("TakeOff", "Take off the glider") : Prompt;
}

void AHangGlider::Boarded()
{
	Hull->SetCollisionResponseToAllChannels(ECR_Ignore); // The cat goes about inside it.
	InAir = RunOut = Alone = 0.f;
}

void AHangGlider::Left()
{
	bFlying = false;
	Alone = 0.f;
}

void AHangGlider::Interact(AActor* By)
{
	ACatCharacter* Cat = GetRider();
	if (!Cat)
	{
		Super::Interact(By);
		return;
	}
	if (bFlying)
	{
		LetGo(*Cat);
		return;
	}
	Release();
	Hull->SetCollisionResponseToAllChannels(ECR_Block);
	Hull->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Hull->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); // The cat stands in the middle of it.
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	Body->SetRelativeRotation(FRotator(-8.f, 0.f, 0.f));
}

void AHangGlider::LetGo(ACatCharacter& Cat)
{
	const FVector At = GetSeatPlace(), Way = GetActorForwardVector() * Speed + FVector(0.f, 0.f, Climb);
	Release();
	Cat.Unsettle(At);
	Cat.GetCatMovement()->Velocity = Way * 0.5f;
	PutBack();
}

void AHangGlider::PutBack()
{
	Speed = Climb = Bank = Nose = 0.f;
	SetActorTransform(Home);
	Body->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	Hull->SetCollisionResponseToAllChannels(ECR_Block);
	Hull->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	for (TActorIterator<AFeather> It(GetWorld()); It; ++It)
	{
		It->Return();
	}
}

void AHangGlider::Drive(float DeltaSeconds, const FVector2D& Push)
{
	if (ACatCharacter* Cat = GetRider())
	{
		bFlying ? Fly(DeltaSeconds, *Cat, Push) : Wear(DeltaSeconds, *Cat, Push);
		return;
	}
	if (FVector::DistSquared(GetActorLocation(), Home.GetLocation()) < 100.f)
	{
		return;
	}
	bool bNear = false;
	for (TActorIterator<ACatCharacter> It(GetWorld()); It; ++It)
	{
		bNear |= FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < LimanGlider::LeftBehind;
	}
	Alone = bNear ? 0.f : Alone + DeltaSeconds;
	if (Alone > Waits)
	{
		PutBack();
	}
}

void AHangGlider::Wear(float DeltaSeconds, ACatCharacter& Cat, const FVector2D& Push)
{
	UCatMovementComponent* Movement = Cat.GetCatMovement();
	if (Cat.GetSwim()->IsSwimming() || Cat.IsSettled())
	{
		Release(); // Not into the water with it, nor into a car.
		PutBack();
		return;
	}
	const float Pace = Movement->Velocity.Size2D();
	InAir = Movement->IsFalling() && !Cat.GetClimb()->IsClimbing() ? InAir + DeltaSeconds : 0.f;
	if (RunOut > 0.f)
	{
		RunOut -= DeltaSeconds;
		if (Push.Size() < 0.3 && RunOut > 0.f && !InAir)
		{
			Cat.AddMovementInput(Cat.GetActorForwardVector(), FMath::Clamp(RunOut / LimanGlider::RunsOut * 1.3f, 0.25f, 1.f)); // Its legs catch up with it.
		}
		else
		{
			Movement->bWantsToSprint &= bHeldSprint;
			RunOut = 0.f;
		}
	}
	else if ((InAir > 0.1f && Movement->Velocity.Z > 100.f) || InAir > 0.25f)
	{
		if (Pace > LimanGlider::NeedsSpeed)
		{
			TakeOff(Cat);
			return;
		}
		Movement->Velocity.Z = FMath::Max(Movement->Velocity.Z, -LimanGlider::FloatDown); // Under a wing one does not fall, one floats.
	}
	Speed = Pace;
	Climb = Movement->Velocity.Z;

	const FRotator Facing(0.f, Cat.GetActorRotation().Yaw, 0.f);
	SetActorLocationAndRotation(Cat.GetActorLocation() - Facing.RotateVector(Seat), Facing);
	const float Bob = FMath::Clamp(Pace / 420.f, 0.f, 1.f);
	const float Time = GetWorld()->GetTimeSeconds();
	Nose = FMath::FInterpTo(Nose, 5.f + 9.f * Bob, DeltaSeconds, 6.f);
	Bank = FMath::FInterpTo(Bank, 0.f, DeltaSeconds, 6.f);
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, LimanGlider::WornUp + 1.6f * Bob * FMath::Sin(Time * 14.f)), FRotator(Nose + 1.2f * Bob * FMath::Sin(Time * 7.f), 0.f, Bank + 2.f * Bob * FMath::Sin(Time * 7.f)));
}

void AHangGlider::TakeOff(ACatCharacter& Cat)
{
	const FVector Way = Cat.GetVelocity();
	bFlying = true;
	Speed = Way.Size2D();
	Climb = FMath::Max(Way.Z, 0.f);
	Lift = LimanGlider::JumpTime;
	Hull->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	SetActorLocationAndRotation(Cat.GetActorLocation() - FRotator(0.f, Way.Rotation().Yaw, 0.f).RotateVector(Seat), FRotator(0.f, Way.Rotation().Yaw, 0.f));
	Cat.Settle(GetSeatPlace(), GetActorRotation());
	Cat.StandBack(ViewAway, ViewUp, 8.f);
}

float AHangGlider::HeightOver(const FVector& Place) const
{
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(GliderHeight), false, this);
	const ACatCharacter* Cat = GetRider();
	const float Half = Cat ? Cat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 14.f;
	return GetWorld()->LineTraceSingleByObjectType(Hit, Place + FVector(0.f, 0.f, 30.f), Place - FVector(0.f, 0.f, LimanGlider::FlaresAt + 200.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		? Place.Z - Hit.ImpactPoint.Z - Half : UE_BIG_NUMBER;
}

void AHangGlider::Fly(float DeltaSeconds, ACatCharacter& Cat, const FVector2D& Push)
{
	const FVector Here = GetActorLocation();
	float Lean = Push.X, Pitch = Cat.GetCatMovement()->bWantsToStalk ? 1.f : float(Push.Y);
	if (!Airspace.IsInside(FVector2D(Here)))
	{
		const float Off = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, (FVector(Airspace.GetCenter(), Here.Z) - Here).Rotation().Yaw);
		Lean = FMath::Abs(Off) > 20.f ? FMath::Sign(Off) : Lean; // Out here the wind turns it round.
	}

	// Leaning over is what turns it.
	Bank = FMath::FInterpTo(Bank, Lean * LimanGlider::MostBank, DeltaSeconds, LimanGlider::BankRate);
	const float Turned = FMath::RadiansToDegrees(LimanGlider::Gravity * FMath::Tan(FMath::DegreesToRadians(Bank)) / FMath::Max(Speed, 600.f)) * DeltaSeconds;
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw + Turned, 0.f));

	// Close to the ground its nose comes up: it slows down to a run and sinks as if on a cushion.
	const FVector Forward = GetActorForwardVector();
	const float Height = FMath::Min(HeightOver(GetSeatPlace()), HeightOver(GetSeatPlace() + Forward * Speed * 0.3f));
	const float Flare = Lift > 0.f ? 0.f : FMath::Square(FMath::Clamp(1.f - Height / LimanGlider::FlaresAt, 0.f, 1.f));

	const float Before = Speed;
	const float Wanted = FMath::Lerp(Pitch > 0.f ? FMath::Lerp(LimanGlider::Cruise, LimanGlider::Dive, Pitch) : FMath::Lerp(LimanGlider::Cruise, LimanGlider::Slow, -Pitch), LimanGlider::LandSpeed, FMath::Min(Flare * 1.6f, 1.f));
	Speed = FMath::FInterpTo(Speed, Wanted, DeltaSeconds, FMath::Lerp(LimanGlider::Drag, 2.2f, Flare));

	const float Sinks = Pitch > 0.f ? FMath::Lerp(LimanGlider::Sink, LimanGlider::DiveSink, Pitch) : FMath::Lerp(LimanGlider::Sink, LimanGlider::SlowSink, -Pitch);
	float Rises = -Sinks - (1.f - Flare) * LimanGlider::Trade * (Speed - Before) / FMath::Max(DeltaSeconds, 0.001f) * Speed / LimanGlider::Gravity;
	if (Lift > 0.f)
	{
		Lift -= DeltaSeconds;
		Rises = LimanGlider::Jump;
	}
	else if (AUpdraft::IsAt(*GetWorld(), Here) && Pitch < 0.5f)
	{
		Rises = LimanGlider::Updraft;
	}
	else
	{
		Rises = FMath::Max(Rises, -FMath::Lerp(1200.f, LimanGlider::LandSink, FMath::Sqrt(Flare)));
	}
	Climb = FMath::FInterpTo(Climb, Rises, DeltaSeconds, FMath::Lerp(5.5f, 9.f, Flare));

	Nose = FMath::FInterpTo(Nose, FMath::Clamp(Climb / 28.f, -26.f, 14.f) + 16.f * Flare, DeltaSeconds, 3.5f);
	Body->SetRelativeLocationAndRotation(FMath::VInterpTo(Body->GetRelativeLocation(), FVector::ZeroVector, DeltaSeconds, 3.f), FRotator(Nose, 0.f, Bank));
	Cat.StandBack(ViewAway, ViewUp, FMath::GetMappedRangeValueClamped(FVector2f(500.f, 1700.f), FVector2f(4.f, 18.f), Speed));

	for (TActorIterator<AFeather> It(GetWorld()); It; ++It)
	{
		if (!It->IsTaken() && FVector::Dist(It->GetActorLocation(), Here) < LimanGlider::Catch)
		{
			It->Take(&Cat);
		}
	}

	FHitResult Hit;
	AddActorWorldOffset((Forward * Speed + FVector(0.f, 0.f, Climb)) * DeltaSeconds, true, &Hit);
	float Surface = 0.f;
	if (AWaterReturnVolume::SurfaceAt(*GetWorld(), GetActorLocation(), Surface) && GetActorLocation().Z - 25.f < Surface && HeightOver(GetSeatPlace()) > 10.f)
	{
		Cat.GetCatMovement()->bWantsToStalk = false;
		LetGo(Cat);
	}
	else if (Climb <= 0.f && HeightOver(GetSeatPlace()) < 9.f)
	{
		TouchDown(Cat, true);
	}
	else if (Hit.bBlockingHit && Lift < LimanGlider::JumpTime - 0.3f)
	{
		TouchDown(Cat, Hit.ImpactNormal.Z > 0.6f); // Into a wall it stops, and floats down along it.
	}
}

void AHangGlider::TouchDown(ACatCharacter& Cat, bool bRuns)
{
	UCatMovementComponent* Movement = Cat.GetCatMovement();
	const FVector At = GetSeatPlace();
	const float Over = HeightOver(At);
	bFlying = false;
	InAir = 0.f;
	Hull->SetCollisionResponseToAllChannels(ECR_Ignore);
	Cat.StandBack(0.f);
	Cat.Unsettle(bRuns && Over < 60.f ? At + FVector(0.f, 0.f, 2.f - Over) : At);
	Cat.SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	Movement->bWantsToStalk = false;
	if (bRuns)
	{
		bHeldSprint = Movement->bWantsToSprint;
		Movement->bWantsToSprint = true;
		Movement->SetMovementMode(MOVE_Walking);
		Movement->Velocity = GetActorForwardVector() * FMath::Min(Speed, LimanGlider::LandSpeed);
		RunOut = LimanGlider::RunsOut;
	}
	else
	{
		Movement->Velocity = GetActorForwardVector() * -120.f;
	}
}

#undef LOCTEXT_NAMESPACE
