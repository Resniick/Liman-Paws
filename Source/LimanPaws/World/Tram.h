#pragma once

#include "CoreMinimal.h"
#include "World/Ride.h"
#include "Tram.generated.h"

/** The little tram. It runs its line to and fro by itself and waits at each stop, where the cat can get on and off. */
UCLASS()
class LIMANPAWS_API ATram : public ARide
{
	GENERATED_BODY()

public:
	static constexpr float Wait = 7.f;           // seconds at a stop
	static constexpr float TopSpeed = 450.f;     // cm/s
	static constexpr float Acceleration = 150.f; // cm/s2

	ATram();

	/** Where the line goes, in the world, at the height of the middle of the tram. */
	UPROPERTY(EditAnywhere, Category = "Tram")
	TArray<FVector> Route; // cm

	/** Which points of the route are stops. The two ends must be among them. */
	UPROPERTY(EditAnywhere, Category = "Tram")
	TArray<int32> Stops;

	bool IsStopped() const { return Waiting > 0.f; }

	virtual bool CanInteract(const AActor* By) const override;

protected:
	virtual void Drive(float DeltaSeconds, const FVector& Want) override;

private:
	float DistanceToStop() const;

	int32 Next = 1;           // the point it is heading for
	int32 Way = 1;            // 1 towards the end of the route, -1 back
	float Speed = 0.f;        // cm/s
	float Waiting = Wait;     // seconds left at a stop
};
