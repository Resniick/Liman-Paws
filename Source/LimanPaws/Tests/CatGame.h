#pragma once

#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatCharacter.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatMovementComponent.h"

/** A game with a floor and a cat standing on it. */
struct FCatGame : FTestGame
{
	FCatGame()
		: FTestGame(TEXT("Cat"))
	{
		SpawnBox(FVector(0.f, 0.f, -50.f), FVector(6000.f, 6000.f, 100.f));
		Cat = Spawn<ACatCharacter>(FVector(0.f, 0.f, 20.f));
		Cat->GetCatMovement()->bRunPhysicsWithNoController = true;
		BeginPlay();
		Run(0.5f);
	}

	/** Runs forward and returns the speed reached. */
	float SpeedAfterRunning(float Seconds)
	{
		Run(Seconds, [this] { Cat->AddMovementInput(FVector::ForwardVector); });
		return Cat->GetVelocity().Size2D();
	}

	AActor* AddNoticeable(ECatInterest Kind, const FVector& Location) const
	{
		AActor* Actor = SpawnBox(Location, FVector(10.f));
		UCatInterestComponent* Interest = NewObject<UCatInterestComponent>(Actor);
		Interest->Kind = Kind;
		Interest->RegisterComponent();
		return Actor;
	}

	ACatCharacter* Cat = nullptr;
};

#endif
