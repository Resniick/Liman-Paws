#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Dog.generated.h"

class ACatCharacter;
class UBoxComponent;
class UCatInterestComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
struct FLimanGameEvent;

/**
 * A dog that lies where it is placed. A fast or loud cat gets it up, and it follows the way the cat went for as long as a
 * dog fits there. Out of its reach the cat is safe, and the dog walks home the way it came. Nobody gets hurt.
 */
UCLASS()
class LIMANPAWS_API ADog : public AActor
{
	GENERATED_BODY()

public:
	ADog();

	enum class EState : uint8 { Asleep, Chasing, GoingHome };

	/** The parts it is made of. */
	UPROPERTY(EditAnywhere, Category = "Dog")
	TObjectPtr<UStaticMesh> BodyMesh;

	UPROPERTY(EditAnywhere, Category = "Dog")
	TObjectPtr<UStaticMesh> HeadMesh;

	UPROPERTY(EditAnywhere, Category = "Dog")
	TObjectPtr<UStaticMesh> FrontLegMesh;

	UPROPERTY(EditAnywhere, Category = "Dog")
	TObjectPtr<UStaticMesh> HindLegMesh;

	UPROPERTY(EditAnywhere, Category = "Dog")
	TObjectPtr<USoundBase> Bark;

	/** In cm/s. Slower than a sprint and faster than a trot: a rested cat gets away, a tired one does not. */
	UPROPERTY(EditAnywhere, Category = "Dog")
	float ChaseSpeed = 320.f;

	UPROPERTY(EditAnywhere, Category = "Dog")
	float HomeSpeed = 110.f;

	/** How far from its place it cares to go, in cm. */
	UPROPERTY(EditAnywhere, Category = "Dog")
	float Leash = 1200.f;

	/** Seconds of not getting at the cat before it gives up, and of barking in its face before it has had its say. */
	UPROPERTY(EditAnywhere, Category = "Dog")
	float GivesUpAfter = 3.f;

	UPROPERTY(EditAnywhere, Category = "Dog")
	float BarksAtMost = 5.f;

	EState GetState() const { return State; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void HandleCat(const FLimanGameEvent& Event);
	void Wake();
	void GiveUp();
	void Chase(float DeltaSeconds);
	void GoHome(float DeltaSeconds);
	void Woof();

	/** Whether the dog can get from one place on the ground to another in a straight line, a short one. */
	bool Fits(const FVector& From, const FVector& To, FVector& OutGround) const;

	/** One step towards a place. False if something is in the way. */
	bool Step(const FVector& To, float Speed, float DeltaSeconds);

	void Pose(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Dog")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Dog")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere, Category = "Dog")
	TObjectPtr<UStaticMeshComponent> Legs[4]; // front left, front right, hind left, hind right

	/** In the way while it lies. */
	UPROPERTY(VisibleAnywhere, Category = "Dog")
	TObjectPtr<UBoxComponent> Bulk;

	/** There while it is up, so that the cat hisses at it instead of greeting. */
	UPROPERTY()
	TObjectPtr<UCatInterestComponent> Interest;

	TWeakObjectPtr<ACatCharacter> Cat;
	FDelegateHandle CatHandle;
	EState State = EState::Asleep;
	TArray<FVector> Trail; // where the cat has been, to follow
	TArray<FVector> Way;   // where the dog has been, to go home by
	FVector CatWas = FVector::ZeroVector;
	float Alarm = 0.f;     // gets up at 1
	float Sated = 0.f;     // seconds during which it cannot be bothered again
	float Lost = 0.f;      // seconds of not getting at the cat
	float Barking = 0.f;   // seconds of standing in front of it
	float NextBark = 0.f;  // seconds
	float Flinch = 0.f;    // seconds of thinking twice after a hiss
	float Up = 0.f;        // 0 lying, 1 standing
	float Stride = 0.f;    // cm walked, for the legs
	bool bMoved = false;
};
