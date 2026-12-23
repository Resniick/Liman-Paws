#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CatInterestComponent.generated.h"

UENUM()
enum class ECatInterest : uint8
{
	Person,
	Food,
	Rival
};

/** Put on anything a cat would notice. Lets the cat react to things without knowing what they are. */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatInterestComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Cat")
	ECatInterest Kind = ECatInterest::Person;

	/** What a cat can rub against: the middle of each leg where it is right now, in the world. Whoever has legs keeps this up to date. */
	TArray<FVector, TInlineAllocator<4>> Legs;
	float LegRadius = 5.2f; // cm

	/**
	 * How far something at a place is from someone's legs, in cm, and which way is out from them. Follows a loop around
	 * all of the legs. Works for anything a cat can rub against, also without legs.
	 */
	static float GapToLegs(const AActor& Who, const FVector& From, FVector& Out);

	/** The nearest actor of a kind within reach, or null. Distance is measured along the ground. */
	static AActor* FindNearest(const UWorld* World, ECatInterest Kind, const FVector& From, float Radius);

	/** Along the ground, in cm. Very large if one is far above the other. */
	static float GroundDistance(const FVector& A, const FVector& B);

	virtual void OnRegister() override;
	virtual void OnUnregister() override;
};
