#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CatFightComponent.generated.h"

/**
 * The cat squaring up to someone. While it lasts it stays face to face with them and has three moves: swipe, block and
 * jump back. It knows nothing of who wins: whoever it fights decides that, and ends it.
 */
UCLASS()
class LIMANPAWS_API UCatFightComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCatFightComponent();

	/** How far apart the two stand, in cm. */
	static constexpr float Gap = 60.f;

	/** Steps up to the other and faces them. */
	void Begin(AActor& Other);

	/** Over, won, lost or walked away from. */
	void End();

	/** A quick hop out of reach and back. */
	void Dodge();

	bool IsFighting() const { return Opponent.IsValid(); }
	bool IsDodging() const { return Dodged >= 0.f; }
	AActor* GetOpponent() const { return Opponent.Get(); }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	TWeakObjectPtr<AActor> Opponent;
	FVector Home = FVector::ZeroVector; // where it stands to fight
	float Dodged = -1.f;                // seconds into a hop, or less than 0
};
