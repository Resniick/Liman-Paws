#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Tram.generated.h"

class USoundAttenuation;
class USoundBase;
class UStaticMeshComponent;

/**
 * The tram. It runs its line to and fro by itself and waits at each stop. It is a floor to walk on that moves: whoever
 * stands on it goes along, and gets on and off by walking or jumping. It brakes for whoever is on the rails.
 */
UCLASS()
class LIMANPAWS_API ATram : public AActor
{
	GENERATED_BODY()

public:
	static constexpr float Wait = 8.f;           // seconds at a stop
	static constexpr float Acceleration = 150.f; // cm/s2
	static constexpr float Brake = 260.f;        // cm/s2
	static constexpr float Half = 380.f;         // cm from its middle to either end
	static constexpr float Floor = 34.f;         // cm from the ground up to its floor

	ATram();

	/** Where the line goes, on the ground, in the world. */
	UPROPERTY(EditAnywhere, Category = "Tram")
	TArray<FVector> Route; // cm

	/** How fast it may go at each point of the route, in cm/s. Where there is none, as fast as in town. It slows down for bends by itself. */
	UPROPERTY(EditAnywhere, Category = "Tram")
	TArray<float> Limits;

	/** Which points of the route are stops. */
	UPROPERTY(EditAnywhere, Category = "Tram")
	TArray<int32> Stops;

	/** Rung when it sets off, and at whoever is in the way. */
	UPROPERTY(EditAnywhere, Category = "Tram")
	TObjectPtr<USoundBase> Bell;

	UPROPERTY(VisibleAnywhere, Category = "Tram")
	TObjectPtr<UStaticMeshComponent> Body;

	bool IsStopped() const { return Waiting > 0.f; }
	float GetSpeed() const { return Speed; } // cm/s

	/** Which stop it stands at, or -1 on the way. */
	int32 GetStop() const { return IsStopped() ? Target : INDEX_NONE; }

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** A place on the line, so many cm from its beginning. */
	FVector PointAt(float Distance) const;

	/** The fastest it may go here and still slow down in time for what comes. */
	float Allowed() const;

	/** How far ahead of its front someone is on the rails, or a large number. */
	float Clear() const;

	void Place();
	void Ring();

	/** How far the bell carries. */
	UPROPERTY()
	TObjectPtr<USoundAttenuation> Hearing;

	TArray<float> Far;      // cm from the beginning of the line to each point
	TArray<float> Bends;    // cm/s, how fast each point can be passed
	float At = 0.f;         // cm along the line
	float Speed = 0.f;      // cm/s
	float Waiting = Wait;   // seconds left at a stop
	float SinceBell = 100.f;
	int32 Target = 0;       // the stop it is heading for, or stands at
	int32 Way = 1;          // 1 towards the end of the line, -1 back
};
