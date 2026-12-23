#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Interactable.generated.h"

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class UInteractable : public UInterface
{
	GENERATED_BODY()
};

/** Anything the cat can use: people, trinkets, things to knock over, contraptions. */
class LIMANPAWS_API IInteractable
{
	GENERATED_BODY()

public:
	virtual bool CanInteract(const AActor* By) const = 0;

	/** Short text shown beside the button, such as "Give trinket". */
	virtual FText GetPrompt() const = 0;

	virtual void Interact(AActor* By) = 0;
};
