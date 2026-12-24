#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CatVoiceComponent.generated.h"

class UAudioComponent;
class USoundBase;

/** Gives the cat its voice by listening to its behavior. */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatVoiceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Friendly ones. One of them is picked each time. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	TArray<TObjectPtr<USoundBase>> Meows;

	/** Demanding ones. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	TArray<TObjectPtr<USoundBase>> Yowls;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<USoundBase> Hiss;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<USoundBase> Purr;

	/** Any number below Count, but not the last one again if there is a choice. */
	static int32 PickOther(int32 Count, int32 Last);

	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleMeow(FGameplayTag Action, AActor* Target);

	UFUNCTION()
	void HandlePurr(FGameplayTag Action, AActor* Target);

	UFUNCTION()
	void HandleStopped(FGameplayTag Action, AActor* Target);

	void Say(USoundBase* Sound) const;
	void SayOneOf(TConstArrayView<TObjectPtr<USoundBase>> Sounds);

	int32 LastSaid = INDEX_NONE;

	UPROPERTY()
	TObjectPtr<UAudioComponent> PurrPlayer;
};
