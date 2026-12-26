#include "Cat/CatFightComponent.h"

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatPoseComponent.h"

namespace LimanFight
{
	constexpr float Hop = 45.f;      // cm back
	constexpr float Away = 0.12f;    // seconds to get there
	constexpr float Stays = 0.45f;   // seconds until it comes back
	constexpr float Returned = 0.6f; // seconds the whole hop takes
}

UCatFightComponent::UCatFightComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCatFightComponent::Begin(AActor& Other)
{
	ACatCharacter* Cat = CastChecked<ACatCharacter>(GetOwner());
	Cat->GetBehavior()->StopAction();
	Cat->GetCatMovement()->StopMovementImmediately();
	Cat->GetCatMovement()->bWantsToSprint = false;
	Cat->GetCatMovement()->bWantsToStalk = false;

	const FVector Here = Cat->GetActorLocation(), There = Other.GetActorLocation();
	FVector Back = (Here - There).GetSafeNormal2D();
	if (Back.IsNearlyZero())
	{
		Back = -Other.GetActorForwardVector();
	}
	Home = FVector(There.X + Back.X * Gap, There.Y + Back.Y * Gap, Here.Z);
	Cat->SetActorLocationAndRotation(Home, FRotator(0.f, (-Back).Rotation().Yaw, 0.f));
	Cat->GetPose()->LookAt(&Other);
	Opponent = &Other;
	Dodged = -1.f;
}

void UCatFightComponent::End()
{
	if (!IsFighting())
	{
		return;
	}
	ACatCharacter* Cat = CastChecked<ACatCharacter>(GetOwner());
	Cat->SetActorLocation(Home, true);
	Cat->GetBehavior()->StopAction();
	Cat->GetPose()->LookAt(nullptr);
	Opponent = nullptr;
	Dodged = -1.f;
}

void UCatFightComponent::Dodge()
{
	if (IsFighting() && !IsDodging())
	{
		Dodged = 0.f;
	}
}

void UCatFightComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!IsFighting() || !IsDodging())
	{
		return;
	}
	using namespace LimanFight;
	Dodged += DeltaTime;
	const float Out = Dodged < Away ? Dodged / Away : Dodged < Stays ? 1.f : FMath::Max((Returned - Dodged) / (Returned - Stays), 0.f);
	const FVector Back = (Home - Opponent->GetActorLocation()).GetSafeNormal2D();
	GetOwner()->SetActorLocation(Home + Back * Hop * Out, true); // Not through a wall.
	if (Dodged >= Returned)
	{
		Dodged = -1.f;
	}
}
