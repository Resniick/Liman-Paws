#include "Animals/Seagull.h"

#include "Cat/CatCharacter.h"
#include "Cat/CatMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"

namespace LimanGull
{
	constexpr float Pace = 25.f;    // cm/s on foot
	constexpr float Speed = 500.f;  // cm/s on the wing
	constexpr float Height = 550.f; // cm above its place
	constexpr float Circle = 700.f; // cm
	constexpr float Aloft = 9.f;    // seconds, at least
}

ASeagull::ASeagull()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto Part = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetupAttachment(RootComponent);
		return Mesh;
	};
	Body = Part(TEXT("Body"));
	LeftWing = Part(TEXT("LeftWing"));
	RightWing = Part(TEXT("RightWing"));
	RightWing->SetRelativeScale3D(FVector(1.f, -1.f, 1.f));
}

void ASeagull::BeginPlay()
{
	Super::BeginPlay();
	Home = Goal = GetActorLocation();
	Time = FMath::Fmod(FMath::Abs(Home.X * 0.013f + Home.Y * 0.029f), 10.f); // No two move as one.
	Flap(1.f, 0.f);
}

const ACatCharacter* ASeagull::FindCat() const
{
	const TActorIterator<ACatCharacter> Cat(GetWorld());
	return Cat ? *Cat : nullptr;
}

bool ASeagull::SeesCat() const
{
	const ACatCharacter* Cat = FindCat();
	if (!Cat)
	{
		return false;
	}
	const float Near = (Cat->GetCatMovement()->bWantsToStalk ? Sneaking : Startle);
	return FVector::Dist(Cat->GetActorLocation(), GetActorLocation()) < Near;
}

void ASeagull::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	if (State == EState::Walking)
	{
		Walk(DeltaSeconds);
	}
	else
	{
		Fly(DeltaSeconds);
	}
}

void ASeagull::Walk(float DeltaSeconds)
{
	if (SeesCat())
	{
		State = EState::Circling;
		Aloft = LimanGull::Aloft;
		return;
	}
	Body->SetRelativeRotation(FRotator(Pause > 0.f && FMath::Sin(Time * 2.3f) > 0.7f ? -25.f : 0.f, 0.f, 0.f)); // A peck now and then.
	if (Pause > 0.f)
	{
		Pause -= DeltaSeconds;
		return;
	}
	const FVector Left = (Goal - GetActorLocation()) * FVector(1.f, 1.f, 0.f);
	if (Left.Size() < 5.f)
	{
		Pause = FMath::FRandRange(1.f, 4.f);
		const float Angle = FMath::FRandRange(0.f, 2.f * UE_PI);
		Goal = Home + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * FMath::FRandRange(0.f, Roam);
		return;
	}
	SetActorRotation(Left.Rotation());
	AddActorWorldOffset(Left.GetSafeNormal() * FMath::Min(LimanGull::Pace * DeltaSeconds, float(Left.Size())));
}

void ASeagull::Fly(float DeltaSeconds)
{
	Aloft -= DeltaSeconds;
	const FVector Here = GetActorLocation();
	FVector To;
	if (State == EState::Circling)
	{
		// Round its place, a little ahead of where it is, so that it keeps going.
		const FVector Out = (Here - Home) * FVector(1.f, 1.f, 0.f);
		const float Angle = FMath::Atan2(Out.Y, Out.X) + 0.7f;
		To = Home + FVector(FMath::Cos(Angle) * LimanGull::Circle, FMath::Sin(Angle) * LimanGull::Circle, LimanGull::Height);
		const ACatCharacter* Cat = FindCat();
		if (Aloft <= 0.f && (!Cat || FVector::Dist(Cat->GetActorLocation(), Home) > Startle * 2.f))
		{
			State = EState::Landing;
		}
	}
	else
	{
		To = Home;
		if (SeesCat())
		{
			State = EState::Circling;
			Aloft = LimanGull::Aloft;
		}
		else if (FVector::Dist(Here, Home) < 8.f)
		{
			State = EState::Walking;
			Goal = Home;
			SetActorLocation(Home);
			SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
			Flap(1.f, 0.f);
			return;
		}
	}
	const FVector Way = To - Here;
	const float Slow = State == EState::Landing ? FMath::Clamp(float(Way.Size()) / 300.f, 0.25f, 1.f) : 1.f;
	const FVector Step = Way.GetSafeNormal() * FMath::Min(LimanGull::Speed * Slow * DeltaSeconds, float(Way.Size()));
	AddActorWorldOffset(Step);
	SetActorRotation(FRotator(0.f, Step.Rotation().Yaw, 0.f));
	Body->SetRelativeRotation(FRotator::ZeroRotator);
	Flap(0.f, FMath::Sin(Time * (State == EState::Landing ? 14.f : 9.f)));
}

void ASeagull::Flap(float Fold, float Beat)
{
	// Folded, the wings lie back along the body. Open, they beat up and down.
	const FRotator Left(0.f, Fold * -82.f, -Beat * 35.f * (1.f - Fold) - Fold * 6.f);
	LeftWing->SetRelativeRotation(Left);
	RightWing->SetRelativeRotation(FRotator(0.f, -Left.Yaw, -Left.Roll));
}
