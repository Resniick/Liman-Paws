#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "World/Ride.h"
#include "Car.generated.h"

class UAudioComponent;
class USoundBase;

/** A little open car. It drives towards where the cat pushes, backs when pushed from behind, and has a radio. */
UCLASS()
class LIMANPAWS_API ACar : public ARide
{
	GENERATED_BODY()

public:
	ACar();

	UPROPERTY(EditAnywhere, Category = "Car")
	TObjectPtr<USoundBase> Song;

	float GetSpeed() const { return Speed; } // cm/s, negative backing

protected:
	virtual void Drive(float DeltaSeconds, const FVector& Want) override;
	virtual void Boarded() override;
	virtual void Left() override;

private:
	void Tell(const FGameplayTag& Tag);

	UPROPERTY()
	TObjectPtr<UAudioComponent> Radio;

	float Speed = 0.f;
};
