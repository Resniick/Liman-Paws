#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CatControls.generated.h"

class UInputAction;
class UInputMappingContext;

/** Every button in the game, for keyboard and mouse and for a gamepad. Built in code so it can be read in one place. */
UCLASS()
class LIMANPAWS_API UCatControls : public UObject
{
	GENERATED_BODY()

public:
	static UCatControls* Create(UObject* Outer);

	/** The button for an action as a short label, such as "T" or "LB". */
	FText GetKeyText(const UInputAction* Action, bool bGamepad) const;

	/** Walks or sprints. Such a key may be held through a menu and work on afterwards. */
	bool IsForGoing(const FKey& Key) const;

	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;

	UPROPERTY() TObjectPtr<UInputAction> Move;
	UPROPERTY() TObjectPtr<UInputAction> Look;
	UPROPERTY() TObjectPtr<UInputAction> LookStick;
	UPROPERTY() TObjectPtr<UInputAction> Jump;
	UPROPERTY() TObjectPtr<UInputAction> Sprint;
	UPROPERTY() TObjectPtr<UInputAction> Stalk;
	UPROPERTY() TObjectPtr<UInputAction> Hurry; // On a gamepad the stick does this, pushed all the way.
	UPROPERTY() TObjectPtr<UInputAction> Meow;
	UPROPERTY() TObjectPtr<UInputAction> Purr;
	UPROPERTY() TObjectPtr<UInputAction> Interact;
	UPROPERTY() TObjectPtr<UInputAction> Groom;
	UPROPERTY() TObjectPtr<UInputAction> Swipe;
	UPROPERTY() TObjectPtr<UInputAction> Arch;
};
