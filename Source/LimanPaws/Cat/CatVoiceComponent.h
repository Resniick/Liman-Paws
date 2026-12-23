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
	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<USoundBase> Chirp;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<USoundBase> Yowl;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<USoundBase> Hiss;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<USoundBase> Purr;

	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleMeow(FGameplayTag Action, AActor* Target);

	UFUNCTION()
	void HandlePurr(FGameplayTag Action, AActor* Target);

	UFUNCTION()
	void HandleStopped(FGameplayTag Action, AActor* Target);

	void Say(USoundBase* Sound) const;

	UPROPERTY()
	TObjectPtr<UAudioComponent> PurrPlayer;
};
