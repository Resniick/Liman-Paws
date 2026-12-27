#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WildAnimal.generated.h"

class ACatCharacter;
class UStaticMesh;
class UStaticMeshComponent;

/** How an animal gets along. */
UENUM()
enum class EWildGait : uint8
{
	Walks, // one leg after the other, and leaps when it runs
	Hops
};

/** What an animal does when the cat comes too close. */
UENUM()
enum class EWildFear : uint8
{
	Runs,
	RollsUp,  // into a ball, or into its shell, until the cat has gone
	Climbs    // up the nearest tree
};

/** The parts of an animal and how it lives. What is the same for all of a kind is in its Blueprint. */
UCLASS()
class LIMANPAWS_API AWildAnimal : public AActor
{
	GENERATED_BODY()

public:
	AWildAnimal();

	UPROPERTY(EditAnywhere, Category = "Look") TObjectPtr<UStaticMesh> BodyMesh;
	UPROPERTY(EditAnywhere, Category = "Look") TObjectPtr<UStaticMesh> HeadMesh;
	UPROPERTY(EditAnywhere, Category = "Look") TObjectPtr<UStaticMesh> FrontLegMesh;
	UPROPERTY(EditAnywhere, Category = "Look") TObjectPtr<UStaticMesh> HindLegMesh;
	UPROPERTY(EditAnywhere, Category = "Look") TObjectPtr<UStaticMesh> TailMesh;

	/** What it looks like rolled up. Without one, it draws in its head and legs. */
	UPROPERTY(EditAnywhere, Category = "Look") TObjectPtr<UStaticMesh> CurledMesh;

	/** Where the parts sit on the body, in cm. Those of the legs are for the right side. */
	UPROPERTY(EditAnywhere, Category = "Look") FVector HeadAt = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Look") FVector FrontLegAt = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Look") FVector HindLegAt = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Look") FVector TailAt = FVector::ZeroVector;

	/** How far it lowers its head to feed, in degrees. */
	UPROPERTY(EditAnywhere, Category = "Look") float Grazes = 45.f;

	UPROPERTY(EditAnywhere, Category = "Life") EWildGait Gait = EWildGait::Walks;
	UPROPERTY(EditAnywhere, Category = "Life") EWildFear Fear = EWildFear::Runs;
	UPROPERTY(EditAnywhere, Category = "Life") float WalkSpeed = 40.f;  // cm/s
	UPROPERTY(EditAnywhere, Category = "Life") float RunSpeed = 420.f;  // cm/s
	UPROPERTY(EditAnywhere, Category = "Life") float Stride = 40.f;     // cm in one round of its legs, walking
	UPROPERTY(EditAnywhere, Category = "Life") float Roam = 600.f;      // cm from its place
	UPROPERTY(EditAnywhere, Category = "Life") float Shy = 450.f;       // cm: closer than this, a walking cat scares it. Less for one that creeps, more for one that runs.

	enum class EState : uint8 { Feeding, Going, Watching, Fleeing, RolledUp, UpATree };
	EState GetState() const { return State; }
	FVector GetHome() const { return Home; }

	/** How close this cat may come before the animal is afraid, in cm. */
	float GetShyOf(const ACatCharacter& Cat) const;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	static constexpr float Awake = 7000.f; // cm: further away than this from the cat it stands still

	void Dress();
	void Live(float DeltaSeconds, const ACatCharacter& Who, float Distance);
	void BeAfraid(const ACatCharacter& Who);

	/** Goes towards its goal and round what is in the way. Returns true once there, or if there is no way on. */
	bool Go(float Speed, float DeltaSeconds);

	/** The ground at a place, unless that is too steep or under water. */
	bool FindGround(const FVector& Place, FVector& OutAt, FVector& OutUp) const;
	bool IsFree(const FVector& Way, float Far) const;
	void Move(float DeltaSeconds);

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Tail;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Curled;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Legs; // front left, front right, hind left, hind right

	TWeakObjectPtr<ACatCharacter> Cat;
	EState State = EState::Feeding;
	FVector Home = FVector::ZeroVector;
	FVector Goal = FVector::ZeroVector;
	FVector Ground = FVector::UpVector; // the slope it stands on
	float Wait = 0.f;      // seconds left of what it is doing
	float Time = 0.f;      // seconds
	float Speed = 0.f;     // cm/s
	float Phase = 0.f;     // radians through its steps
	float HeadDown = 0.f;  // degrees
	float HeadTurn = 0.f;  // degrees
	float Drawn = 0.f;     // 0 out, 1 rolled up
	float Climbed = 0.f;   // cm up a tree
	float Stuck = 0.f;     // seconds without a way on
};
