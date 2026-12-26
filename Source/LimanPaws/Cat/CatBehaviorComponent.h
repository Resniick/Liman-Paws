#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CatBehaviorComponent.generated.h"

UENUM(BlueprintType)
enum class ECatAction : uint8
{
	None,
	Meow,
	/** Held: purr while rubbing against a person's legs. */
	Purr,
	/** Held: lick a paw. */
	Groom,
	/** Starts by itself after standing still for a while. */
	Loaf,
	Swipe,
	/** Held: back up and fur on end, to stare another cat down. */
	Arch
};

/** What is around the cat when it meows. Distances in cm. */
struct FMeowContext
{
	float NearestRival = TNumericLimits<float>::Max();
	float NearestFood = TNumericLimits<float>::Max();
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCatAction, FGameplayTag, Action, AActor*, Target);

/**
 * What the cat does besides moving. Announces each action on its own delegates, for the cat's own voice and body,
 * and on the game's event bus, for everyone else.
 */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatBehaviorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCatBehaviorComponent();

	/** How close, in cm, a person must be to rub against, and how far they may get before the cat gives up. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	float PurrReach = 120.f;

	UPROPERTY(EditAnywhere, Category = "Cat")
	float PurrGiveUpDistance = 180.f;

	/** Seconds between meows. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	float MeowCooldown = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Cat")
	float SwipeCooldown = 0.5f;

	/** Seconds of standing still before the cat tucks its paws in. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	float LoafAfter = 10.f;

	/** The same in a place that is warm and soft. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	float LoafAfterInComfort = 3.f;

	/** Set by such a place while the cat is there. */
	bool bComfortable = false;

	/** The cat has reached the person it rubs against. Until then nobody feels it. */
	bool bAtTarget = false;

	/** Starts an action. Returns false if the cat can't do it right now. Purr and Groom go on until stopped. */
	bool RequestAction(ECatAction Action);

	/** Ends a held action. Does nothing otherwise. */
	void StopAction();

	ECatAction GetCurrentAction() const { return Current; }

	/** The person being rubbed against, or null. */
	AActor* GetTarget() const { return Target.Get(); }

	/** The person who would be rubbed against if the player pressed the button now, or null. */
	AActor* FindPurrTarget() const;

	bool IsResting() const { return Current == ECatAction::Groom || Current == ECatAction::Loaf; }

	/** Warns rivals first, asks for food second, and otherwise greets. */
	static FGameplayTag ResolveMeow(const FMeowContext& Context);

	UPROPERTY(BlueprintAssignable, Category = "Cat")
	FOnCatAction OnMeow;

	UPROPERTY(BlueprintAssignable, Category = "Cat")
	FOnCatAction OnPurr;

	UPROPERTY(BlueprintAssignable, Category = "Cat")
	FOnCatAction OnHiss;

	UPROPERTY(BlueprintAssignable, Category = "Cat")
	FOnCatAction OnSwipe;

	/** A held action ended, for any reason. */
	UPROPERTY(BlueprintAssignable, Category = "Cat")
	FOnCatAction OnActionStopped;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Meow();
	void Swipe();

	/** Turns the cat to the nearest rival within reach. */
	void FaceRival(float Reach) const;

	void Announce(FGameplayTag Action, AActor* OnActor, float Magnitude) const;
	void HandleWindowActivation(bool bActive);
	bool IsMovingByChoice() const;

	/** With all its paws busy. */
	bool IsClimbing() const;

	ECatAction Current = ECatAction::None;
	TWeakObjectPtr<AActor> Target;
	float MeowWait = 0.f;
	float SwipeWait = 0.f;
	float StillFor = 0.f;
	FDelegateHandle ActivationHandle;
};
