#include "NPC/HumanCharacter.h"

#include "Core/LimanTags.h"
#include "Cat/CatInterestComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NPC/HumanPoseComponent.h"
#include "NPC/MoodTrustComponent.h"

#define LOCTEXT_NAMESPACE "People"

namespace LimanPeople
{
	constexpr float Radius = 30.f;     // cm
	constexpr float HalfHeight = 90.f; // cm
	constexpr float TurnSpeed = 220.f; // degrees/s

	constexpr float AtTheLegs = 75.f;  // cm
	constexpr float Arrived = 20.f;    // cm from a point
	constexpr float GiveUpAfter = 1.5f; // seconds without getting closer
}

AHumanCharacter::AHumanCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(LimanPeople::Radius, LimanPeople::HalfHeight);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); // The camera should not jump when someone walks by.
	bUseControllerRotationYaw = false;
	AutoPossessAI = EAutoPossessAI::Disabled;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, LimanPeople::TurnSpeed, 0.f);
	Movement->MaxAcceleration = 400.f;

	MoodTrust = CreateDefaultSubobject<UMoodTrustComponent>(TEXT("MoodTrust"));
	CreateDefaultSubobject<UCatInterestComponent>(TEXT("Interest"))->Kind = ECatInterest::Person;
	Pose = CreateDefaultSubobject<UHumanPoseComponent>(TEXT("Pose"));
	Pose->SetupAttachment(GetCapsuleComponent());
	Pose->SetRelativeLocation(FVector(0.f, 0.f, -LimanPeople::HalfHeight));
}

FGameplayTag AHumanCharacter::GetPossibleEvent() const
{
	return MoodTrust->bBusy || MoodTrust->WantsTrinket() || MoodTrust->HasJustPetted() ? FGameplayTag() : LimanTags::World_Event_Pet.GetTag();
}

void AHumanCharacter::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	if (bSits)
	{
		GetCharacterMovement()->DisableMovement(); // The chair holds them.
	}
	GetCharacterMovement()->MaxWalkSpeed = StrollSpeed;
	MoodTrust->OnPet.AddWeakLambda(this, [this] { PetLeft = PetSeconds; });
}

void AHumanCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const EHumanMood Mood = MoodTrust->GetMood();
	PetLeft = Mood == EHumanMood::Annoyed ? 0.f : FMath::Max(PetLeft - DeltaSeconds, 0.f);

	if (bSits || MoodTrust->bBusy)
	{
		return;
	}

	// Turns to a cat that comes near, but stands still once it is at the legs. Eyes and hands follow it from there.
	const AActor* Cat = MoodTrust->GetCat();
	const bool bAtTheLegs = Cat && FVector::Dist2D(Cat->GetActorLocation(), GetActorLocation()) < LimanPeople::AtTheLegs;
	if (IsPetting() || Mood == EHumanMood::Curious || ((Mood == EHumanMood::Charmed || Mood == EHumanMood::Neutral) && bAtTheLegs))
	{
		if (Cat && !IsPetting() && !bAtTheLegs)
		{
			const FRotator ToCat(0.f, (Cat->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.f);
			SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), ToCat, DeltaSeconds, LimanPeople::TurnSpeed));
		}
		return;
	}
	Stroll(DeltaSeconds);
}

void AHumanCharacter::Stroll(float DeltaSeconds)
{
	if (StrollPoints.IsEmpty())
	{
		return;
	}
	if (PauseLeft > 0.f)
	{
		PauseLeft -= DeltaSeconds;
		return;
	}

	const FVector To = Home + StrollPoints[NextPoint % StrollPoints.Num()] - GetActorLocation();
	const float Distance = To.Size2D();
	if (Distance < LimanPeople::Arrived)
	{
		GoToNextPoint(PauseSeconds);
		return;
	}
	if (Distance < Closest - 5.f)
	{
		Closest = Distance;
		StuckFor = 0.f;
	}
	else if ((StuckFor += DeltaSeconds) > LimanPeople::GiveUpAfter)
	{
		GoToNextPoint(0.f); // Something is in the way. Perhaps a cat.
		return;
	}
	AddMovementInput(To.GetSafeNormal2D());
}

void AHumanCharacter::GoToNextPoint(float Pause)
{
	NextPoint = (NextPoint + 1) % StrollPoints.Num();
	PauseLeft = Pause;
	Closest = TNumericLimits<float>::Max();
	StuckFor = 0.f;
}

bool AHumanCharacter::CanInteract(const AActor* By) const
{
	const UGameInstance* Game = GetWorld()->GetGameInstance();
	return MoodTrust->WantsTrinket() && Game && Game->GetSubsystem<ULimanSaveSubsystem>()->Get().TrinketsHeld > 0;
}

FText AHumanCharacter::GetPrompt() const
{
	return LOCTEXT("GiveTrinket", "Give trinket");
}

void AHumanCharacter::Interact(AActor* By)
{
	MoodTrust->AcceptTrinket(By);
}

#undef LOCTEXT_NAMESPACE
