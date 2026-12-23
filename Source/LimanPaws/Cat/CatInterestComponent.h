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

	/** The nearest actor of a kind within reach, or null. Distance is measured along the ground. */
	static AActor* FindNearest(const UWorld* World, ECatInterest Kind, const FVector& From, float Radius);

	/** Along the ground, in cm. Very large if one is far above the other. */
	static float GroundDistance(const FVector& A, const FVector& B);

	virtual void OnRegister() override;
	virtual void OnUnregister() override;
};
