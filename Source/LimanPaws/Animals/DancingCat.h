#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DancingCat.generated.h"

class UCatPoseComponent;

/** What a dancing cat does at one moment. */
struct FCatDance
{
	float Height = 0.f; // cm off the floor
	float Paw = 0.f;    // 0 to 1, the right paw raised
	float Rear = 0.f;   // 0 to 1, the front off the floor
	float Turn = 0.f;   // degrees from the way it faces
};

/** A cat on the dance floor, or behind the decks. */
UCLASS()
class LIMANPAWS_API ADancingCat : public AActor
{
	GENERATED_BODY()

public:
	ADancingCat();

	UPROPERTY(VisibleAnywhere, Category = "Dance")
	TObjectPtr<UCatPoseComponent> Pose;

	/** Which of the moves are its own, so that not all do the same. */
	UPROPERTY(EditAnywhere, Category = "Dance")
	int32 Style = 0;

	/** Sits and works the decks, and does not hop about. */
	UPROPERTY(EditAnywhere, Category = "Dance")
	bool bDisc = false;

	static FCatDance Move(float Beat, int32 Style);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	float Yaw = 0.f;
};
