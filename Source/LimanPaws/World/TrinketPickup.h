#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "TrinketPickup.generated.h"

class USphereComponent;
class UStaticMeshComponent;

/** Something shiny the cat can carry off and give to a grumpy person. */
UCLASS()
class LIMANPAWS_API ATrinketPickup : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ATrinketPickup();

	/** Name used in the save. Must be different for every trinket, and must not change after release. */
	UPROPERTY(EditInstanceOnly, Category = "Trinket")
	FName TrinketId;

	bool IsTaken() const { return IsHidden(); }

	virtual bool CanInteract(const AActor* By) const override;
	virtual FText GetPrompt() const override;
	virtual void Interact(AActor* By) override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	FName GetSaveName() const;

	/** Shows the trinket only if the save says it has not been taken. */
	void Refresh();

	UPROPERTY(VisibleAnywhere, Category = "Trinket")
	TObjectPtr<USphereComponent> Reach;

	UPROPERTY(VisibleAnywhere, Category = "Trinket")
	TObjectPtr<UStaticMeshComponent> Mesh;

	FDelegateHandle SaveHandle;
};
