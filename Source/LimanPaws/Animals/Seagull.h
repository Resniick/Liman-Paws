#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Seagull.generated.h"

class ACatCharacter;
class UStaticMeshComponent;

/** A gull that walks about, takes off when the cat comes near, circles, and comes down again when it is safe. */
UCLASS()
class LIMANPAWS_API ASeagull : public AActor
{
	GENERATED_BODY()

public:
	static constexpr float Roam = 150.f;     // cm from its place that it walks
	static constexpr float Startle = 280.f;  // cm
	static constexpr float Sneaking = 130.f; // cm, when the cat creeps

	ASeagull();

	UPROPERTY(VisibleAnywhere, Category = "Gull")
	TObjectPtr<UStaticMeshComponent> Body;

	/** The left one and the right one, which is the left one mirrored. */
	UPROPERTY(VisibleAnywhere, Category = "Gull")
	TObjectPtr<UStaticMeshComponent> LeftWing;

	UPROPERTY(VisibleAnywhere, Category = "Gull")
	TObjectPtr<UStaticMeshComponent> RightWing;

	bool IsFlying() const { return State != EState::Walking; }

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	enum class EState : uint8 { Walking, Circling, Landing };

	const ACatCharacter* FindCat() const;
	bool SeesCat() const;
	void Walk(float DeltaSeconds);
	void Fly(float DeltaSeconds);
	void Flap(float Fold, float Beat);

	EState State = EState::Walking;
	FVector Home = FVector::ZeroVector;
	FVector Goal = FVector::ZeroVector;
	float Pause = 0.f;   // seconds of standing still
	float Aloft = 0.f;   // seconds still to circle
	float Time = 0.f;
};
