#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "EventSource.generated.h"

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class UEventSource : public UInterface
{
	GENERATED_BODY()
};

/** Something in the world where an event can happen. Lets a mission point at the places it needs without knowing them. */
class LIMANPAWS_API IEventSource
{
	GENERATED_BODY()

public:
	/** What can happen here now, or empty. */
	virtual FGameplayTag GetPossibleEvent() const = 0;

	/** Shown on the map. Empty for small things that only get a mark. */
	virtual FText GetPlaceName() const { return FText::GetEmpty(); }
};
