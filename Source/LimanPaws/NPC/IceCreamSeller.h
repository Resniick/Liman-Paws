#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "NPC/ConeTease.h"
#include "IceCreamSeller.generated.h"

class ACatCharacter;
class AHumanCharacter;
class UStaticMeshComponent;
struct FLimanGameEvent;

/**
 * The game at the ice cream cart. The seller plays it with his customer all day, and with the cat when it asks: swipe
 * while the cone is held out, and it is the cat's.
 */
UCLASS()
class LIMANPAWS_API AIceCreamSeller : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AIceCreamSeller();

	UPROPERTY(EditInstanceOnly, Category = "Ice cream")
	TObjectPtr<AHumanCharacter> Seller;

	UPROPERTY(EditInstanceOnly, Category = "Ice cream")
	TObjectPtr<AHumanCharacter> Customer;

	UPROPERTY(VisibleAnywhere, Category = "Ice cream")
	TObjectPtr<UStaticMeshComponent> Paddle;

	UPROPERTY(VisibleAnywhere, Category = "Ice cream")
	TObjectPtr<UStaticMeshComponent> Cone;

	const FConeTease& GetTease() const { return Tease; }
	bool IsTeasingCat() const { return Tease.IsPlaying() && PlayingCat.IsValid(); }

	/** Where the cone is when it is held right out. */
	FVector GetOfferPlace() const;

	virtual bool CanInteract(const AActor* By) const override;
	virtual FText GetPrompt() const override;
	virtual void Interact(AActor* By) override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void HandleSwipe(const FLimanGameEvent& Event);
	void MovePaddle();

	FConeTease Tease;
	TWeakObjectPtr<ACatCharacter> PlayingCat; // null while it is the customer's turn
	float Pause = 2.f;                        // seconds until he plays with the customer again
	FDelegateHandle SwipeHandle;
};
