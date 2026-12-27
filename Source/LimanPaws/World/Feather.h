#pragma once

#include "CoreMinimal.h"
#include "Core/EventSource.h"
#include "GameFramework/Actor.h"
#include "Feather.generated.h"

class UStaticMeshComponent;

/** A feather that hangs in the air, to be caught on the wing. It is there again for the next flight. */
UCLASS()
class LIMANPAWS_API AFeather : public AActor, public IEventSource
{
	GENERATED_BODY()

public:
	AFeather();

	/** What catching it is called. Each feather has its own. */
	UPROPERTY(EditAnywhere, Category = "Feather")
	FGameplayTag EventTag;

	UPROPERTY(VisibleAnywhere, Category = "Feather")
	TObjectPtr<UStaticMeshComponent> Body;

	bool IsTaken() const { return bTaken; }
	void Take(AActor* By);
	void Return();

	virtual void Tick(float DeltaSeconds) override;
	virtual FGameplayTag GetPossibleEvent() const override { return bTaken ? FGameplayTag() : EventTag; }

private:
	bool bTaken = false;
};
