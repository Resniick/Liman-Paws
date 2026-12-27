#include "Animals/WildAnimal.h"

#include "Cat/CatCharacter.h"
#include "Cat/CatMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "World/WaterReturnVolume.h"

namespace LimanWild
{
	constexpr float Creeping = 0.4f;     // of how shy it is, for a cat that creeps
	constexpr float Running = 1.5f;      // for one that runs
	constexpr float Alert = 1.7f;        // of how shy it is: from there it looks up
	constexpr float Safe = 2.4f;         // and there it calms down
	constexpr float FleesTo = 1700.f;    // cm
	constexpr float HomeAgain = 1800.f;  // cm between the cat and its home, before it goes back there
	constexpr float Steepest = 0.72f;    // the ground's normal, upwards
	constexpr float TreeHigh = 520.f;    // cm it climbs
	constexpr float TreeNear = 2500.f;   // cm
	constexpr float Turns = 260.f;       // degrees/s
}

AWildAnimal::AWildAnimal()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto Part = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Made = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Made->SetupAttachment(RootComponent);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCullDistance(9000.f);
		return Made;
	};
	Body = Part(TEXT("Body"));
	Head = Part(TEXT("Head"));
	Tail = Part(TEXT("Tail"));
	Curled = Part(TEXT("Curled"));
	for (const TCHAR* Name : { TEXT("FrontLeft"), TEXT("FrontRight"), TEXT("HindLeft"), TEXT("HindRight") })
	{
		Legs.Add(Part(Name));
	}
}

void AWildAnimal::Dress()
{
	Body->SetStaticMesh(BodyMesh);
	Head->SetStaticMesh(HeadMesh);
	Tail->SetStaticMesh(TailMesh);
	Curled->SetStaticMesh(CurledMesh);
	Curled->SetVisibility(false);
	for (int32 Leg = 0; Leg < Legs.Num(); ++Leg)
	{
		Legs[Leg]->SetStaticMesh(Leg < 2 ? FrontLegMesh : HindLegMesh);
	}
	Move(0.f);
}

void AWildAnimal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Dress();
}

void AWildAnimal::BeginPlay()
{
	Super::BeginPlay();
	Home = Goal = GetActorLocation();
	Time = FMath::FRandRange(0.f, 20.f);
	Wait = FMath::FRandRange(2.f, 8.f);
	FVector At;
	if (FindGround(Home, At, Ground))
	{
		SetActorLocation(At);
		Home = Goal = At;
	}
	Dress();
}

float AWildAnimal::GetShyOf(const ACatCharacter& Who) const
{
	const float Fast = Who.GetVelocity().Size2D();
	const float Share = Who.GetCatMovement()->IsStalking() || Fast < 5.f ? LimanWild::Creeping : Fast > 260.f ? LimanWild::Running : 1.f;
	return Shy * Share;
}

bool AWildAnimal::FindGround(const FVector& Place, FVector& OutAt, FVector& OutUp) const
{
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(WildAnimal), false, this);
	const float Reach = FMath::Max(HeadAt.Z, 60.f);
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, Place + FVector(0.f, 0.f, Reach), Place - FVector(0.f, 0.f, 250.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		|| Hit.bStartPenetrating || Hit.ImpactNormal.Z < LimanWild::Steepest || AWaterReturnVolume::Covers(*GetWorld(), Hit.ImpactPoint))
	{
		return false;
	}
	OutAt = Hit.ImpactPoint;
	OutUp = Hit.ImpactNormal;
	return true;
}

bool AWildAnimal::IsFree(const FVector& Way, float Far) const
{
	const float Size = FMath::Max(FrontLegAt.Y * 1.6f, 6.f);
	const FVector From = GetActorLocation() + FVector(0.f, 0.f, FMath::Max(FrontLegAt.Z, 25.f) + Size), To = From + Way * Far + FVector(0.f, 0.f, 0.35f * Far);
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(WildAnimalWay), false, this);
	return !GetWorld()->SweepSingleByObjectType(Hit, From, To, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(Size), Query);
}

bool AWildAnimal::Go(float Wanted, float DeltaSeconds)
{
	const FVector Here = GetActorLocation(), Rest = (Goal - Here) * FVector(1.f, 1.f, 0.f);
	if (Rest.Size() < FMath::Max(HeadAt.X, 15.f) || Stuck > 0.8f)
	{
		Stuck = 0.f;
		return true;
	}
	// Straight there, or as little to the side as it takes.
	const float Ahead = FMath::Max(HeadAt.X * 2.5f, Wanted * 0.35f);
	FVector Way = Rest.GetSafeNormal(), At, Up;
	bool bFound = false;
	const float Yaw = float(Way.Rotation().Yaw), Side = FMath::FindDeltaAngleDegrees(Yaw, float(GetActorRotation().Yaw)) >= 0.f ? 1.f : -1.f;
	for (const float Off : { 0.f, 30.f, -30.f, 60.f, -60.f, 95.f, -95.f })
	{
		Way = FRotator(0.f, Yaw + Off * Side, 0.f).Vector();
		if (IsFree(Way, Ahead) && FindGround(Here + Way * Ahead, At, Up))
		{
			bFound = true;
			break;
		}
	}
	Stuck = bFound ? 0.f : Stuck + DeltaSeconds;
	const float Now = GetActorRotation().Yaw, Off = FMath::FindDeltaAngleDegrees(Now, float(Way.Rotation().Yaw));
	const float Turned = Now + FMath::Clamp(Off, -LimanWild::Turns * DeltaSeconds, LimanWild::Turns * DeltaSeconds);
	Speed = FMath::FInterpTo(Speed, bFound ? Wanted * FMath::GetMappedRangeValueClamped(FVector2f(30.f, 120.f), FVector2f(1.f, 0.35f), FMath::Abs(Off)) : 0.f, DeltaSeconds, 5.f);
	if (FindGround(Here + FRotator(0.f, Turned, 0.f).Vector() * Speed * DeltaSeconds, At, Up))
	{
		Ground = FMath::VInterpTo(Ground, Up, DeltaSeconds, 8.f);
		SetActorLocation(At);
	}
	SetActorRotation(FRotator(0.f, Turned, 0.f));
	return false;
}

void AWildAnimal::BeAfraid(const ACatCharacter& Who)
{
	Stuck = 0.f;
	if (Fear == EWildFear::RollsUp)
	{
		State = EState::RolledUp;
		return;
	}
	State = EState::Fleeing;
	Wait = 7.f;
	const FVector Here = GetActorLocation(), Off = ((Here - Who.GetActorLocation()) * FVector(1.f, 1.f, 0.f)).GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());
	Goal = Here + FRotator(0.f, FMath::FRandRange(-40.f, 40.f), 0.f).RotateVector(Off) * LimanWild::FleesTo;
	if (Fear != EWildFear::Climbs)
	{
		return;
	}
	// The nearest trunk that is not behind the cat.
	double Best = LimanWild::TreeNear;
	for (int32 Look = 0; Look < 24; ++Look)
	{
		const FVector Way = FRotator(0.f, Look * 15.f, 0.f).Vector(), From = Here + FVector(0.f, 0.f, 60.f);
		FHitResult Hit;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(WildAnimalTree), false, this);
		if (FVector::DotProduct(Way, Off) > -0.3 && GetWorld()->LineTraceSingleByObjectType(Hit, From, From + Way * LimanWild::TreeNear, FCollisionObjectQueryParams(ECC_WorldStatic), Query)
			&& FMath::Abs(Hit.ImpactNormal.Z) < 0.3f && Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("Trees")) && Hit.Distance < Best)
		{
			Best = Hit.Distance;
			Goal = Hit.ImpactPoint;
		}
	}
}

void AWildAnimal::Live(float DeltaSeconds, const ACatCharacter& Who, float Distance)
{
	const float Close = GetShyOf(Who);
	Wait -= DeltaSeconds;
	switch (State)
	{
	case EState::Feeding:
	case EState::Going:
	case EState::Watching:
		if (Distance < Close)
		{
			BeAfraid(Who);
			return;
		}
		if (Distance < Close * LimanWild::Alert)
		{
			State = EState::Watching;
			Wait = 2.f;
		}
		if (State == EState::Going)
		{
			if (Go(WalkSpeed, DeltaSeconds))
			{
				State = EState::Feeding;
				Wait = FMath::FRandRange(4.f, 11.f);
			}
			return;
		}
		Speed = FMath::FInterpTo(Speed, 0.f, DeltaSeconds, 6.f);
		if (Wait <= 0.f)
		{
			// Looks up for a moment, or goes on to the next mouthful.
			if (State == EState::Feeding && FMath::FRand() < 0.35f)
			{
				State = EState::Watching;
				Wait = FMath::FRandRange(1.f, 3.f);
				return;
			}
			State = EState::Going;
			const bool bAway = FVector::Dist2D(GetActorLocation(), Home) > Roam * 1.2f && FVector::Dist2D(Home, Who.GetActorLocation()) < LimanWild::HomeAgain;
			const FVector Middle = bAway ? GetActorLocation() : Home; // Not back yet, if the cat sits there.
			Goal = Middle + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(0.2f, 1.f) * Roam * (bAway ? 0.4f : 1.f);
		}
		return;

	case EState::Fleeing:
		if (Go(RunSpeed, DeltaSeconds))
		{
			if (Fear == EWildFear::Climbs && !IsFree(GetActorForwardVector(), 60.f))
			{
				State = EState::UpATree;
				return;
			}
			Wait = 0.f;
		}
		if (Wait <= 0.f || Distance > Shy * LimanWild::Safe)
		{
			if (Distance < Close)
			{
				BeAfraid(Who);
				return;
			}
			State = EState::Watching;
			Wait = 2.5f;
		}
		return;

	case EState::RolledUp:
		Speed = 0.f;
		if (Distance > Shy * 1.3f)
		{
			State = EState::Watching;
			Wait = 3.f;
		}
		return;

	case EState::UpATree:
	{
		Speed = RunSpeed * 0.5f;
		const bool bDown = Distance > Shy * LimanWild::Safe;
		Climbed = FMath::Clamp(Climbed + (bDown ? -0.4f : 0.7f) * RunSpeed * DeltaSeconds, 0.f, LimanWild::TreeHigh);
		if (Climbed >= LimanWild::TreeHigh)
		{
			Speed = 0.f;
		}
		else if (bDown && Climbed <= 0.f)
		{
			State = EState::Going;
			Goal = Home;
		}
		return;
	}
	}
}

void AWildAnimal::Move(float DeltaSeconds)
{
	const bool bUp = State == EState::UpATree, bRuns = Speed > WalkSpeed * 1.6f;
	const float Length = bRuns ? Stride * 2.4f : Stride;
	Phase = FMath::Fmod(Phase + UE_TWO_PI * Speed * DeltaSeconds / FMath::Max(Length, 1.f), UE_TWO_PI);
	const float Going = FMath::Clamp(Speed / FMath::Max(WalkSpeed, 1.f), 0.f, 1.f), Fast = FMath::GetMappedRangeValueClamped(FVector2f(WalkSpeed * 1.2f, FMath::Max(RunSpeed, WalkSpeed + 1.f) * 0.7f), FVector2f(0.f, 1.f), Speed);
	const float Leg = FMath::Max(HindLegAt.Z, 1.f);
	const float Leaps = Gait == EWildGait::Hops ? Going : Fast;

	// Its body: up and down with every leap, along the slope, or up a trunk.
	const float Bob = Leaps * Leg * (Gait == EWildGait::Hops ? 0.75f : 0.22f) * FMath::Max(FMath::Sin(Phase), 0.f) + (1.f - Leaps) * Leg * 0.025f * FMath::Sin(Phase * 2.f) * Going;
	const float Rock = Leaps * (Gait == EWildGait::Hops ? 14.f : 8.f) * FMath::Cos(Phase);
	const FQuat Slope = bUp ? FRotator(82.f, 0.f, 0.f).Quaternion() : GetActorQuat().Inverse() * FQuat::FindBetweenNormals(FVector::UpVector, Ground) * GetActorQuat();
	const FVector Lift = bUp ? FVector(HeadAt.X * 0.2f, 0.f, Climbed + HindLegAt.Z) : FVector(0.f, 0.f, Bob * (1.f - Drawn) - Drawn * (CurledMesh ? 0.f : Leg * 0.75f));
	const FTransform Whole = FTransform(FRotator(Rock, 0.f, 0.f)) * FTransform(Slope, Lift);
	Body->SetRelativeTransform(Whole);

	const float Breath = 1.5f * FMath::Sin(Time * 1.7f);
	HeadTurn = FMath::Clamp(HeadTurn, -75.f, 75.f);
	const FVector In = FVector(-HeadAt.X * 0.55f, 0.f, 0.f) * Drawn;
	Head->SetRelativeTransform(FTransform(FRotator(-HeadDown + Breath - Rock * 0.6f, HeadTurn, 0.f), HeadAt + In) * Whole);
	Tail->SetRelativeTransform(FTransform(FRotator(Fast * 14.f, 9.f * FMath::Sin(Time * 1.3f), 0.f), TailAt) * Whole);
	for (int32 Index = 0; Index < Legs.Num(); ++Index)
	{
		const bool bFront = Index < 2;
		const float Side = Index % 2 ? 1.f : -1.f;
		const float Walks = 24.f * Going * FMath::Sin(Phase + (Index == 0 || Index == 3 ? 0.f : UE_PI));
		const float Leapt = (bFront ? 38.f : -42.f) * FMath::Sin(Phase + 0.35f * (Index % 2) - (bFront ? 0.4f : 0.f));
		const FVector At = (bFront ? FrontLegAt : HindLegAt) * FVector(1.f, Side, 1.f) * FVector(1.f - 0.35f * Drawn, 1.f - 0.45f * Drawn, 1.f);
		Legs[Index]->SetRelativeTransform(FTransform(FRotator(FMath::Lerp(Walks, Leapt, Leaps), 0.f, 0.f), At) * Whole);
	}
	const bool bBall = CurledMesh && Drawn > 0.5f;
	if (Curled->IsVisible() != bBall)
	{
		Curled->SetVisibility(bBall);
		Body->SetVisibility(!bBall);
		Head->SetVisibility(!bBall);
		Tail->SetVisibility(!bBall);
		for (UStaticMeshComponent* Each : Legs) { Each->SetVisibility(!bBall); }
	}
	Curled->SetRelativeScale3D(FVector(FMath::GetMappedRangeValueClamped(FVector2f(0.5f, 1.f), FVector2f(1.12f, 1.f), Drawn)));
}

void AWildAnimal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Cat.IsValid())
	{
		const TActorIterator<ACatCharacter> It(GetWorld());
		if (!It)
		{
			return;
		}
		Cat = *It;
	}
	const FVector To = Cat->GetActorLocation() - GetActorLocation();
	const float Distance = To.Size();
	SetActorTickInterval(Distance > Awake ? 0.5f : 0.f);
	if (Distance > Awake)
	{
		return;
	}
	Time += DeltaSeconds;
	Live(DeltaSeconds, *Cat, Distance);
	if (State != EState::UpATree)
	{
		Climbed = 0.f;
	}

	const bool bWatches = State == EState::Watching && Distance < Shy * LimanWild::Safe;
	const float Turn = bWatches ? FMath::FindDeltaAngleDegrees(float(GetActorRotation().Yaw), float(To.Rotation().Yaw)) : State == EState::Watching ? 40.f * FMath::Sin(Time * 0.9f) : 0.f;
	HeadTurn = FMath::FInterpTo(HeadTurn, FMath::Clamp(Turn, -75.f, 75.f), DeltaSeconds, 5.f);
	HeadDown = FMath::FInterpTo(HeadDown, State == EState::Feeding ? Grazes + 4.f * FMath::Sin(Time * 5.f) : State == EState::Going ? Grazes * 0.2f : 0.f, DeltaSeconds, 3.f);
	Drawn = FMath::FInterpConstantTo(Drawn, State == EState::RolledUp ? 1.f : 0.f, DeltaSeconds, State == EState::RolledUp ? 5.f : 1.2f);
	Move(DeltaSeconds);
}
