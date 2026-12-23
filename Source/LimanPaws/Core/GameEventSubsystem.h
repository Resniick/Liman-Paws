#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameEventSubsystem.generated.h"

/** Something that happened in the game: what, who did it, to whom, and where. */
USTRUCT(BlueprintType)
struct FLimanGameEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Liman")
	FGameplayTag Tag;

	UPROPERTY(BlueprintReadWrite, Category = "Liman")
	TWeakObjectPtr<AActor> Instigator;

	UPROPERTY(BlueprintReadWrite, Category = "Liman")
	TWeakObjectPtr<AActor> Target;

	UPROPERTY(BlueprintReadWrite, Category = "Liman")
	FVector Location = FVector::ZeroVector;

	/** Meaning depends on the tag. For held actions, the seconds since the last event. */
	UPROPERTY(BlueprintReadWrite, Category = "Liman")
	float Magnitude = 0.f;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnLimanEvent, const FLimanGameEvent&);

/** Carries events between systems that do not know about each other. */
UCLASS()
class LIMANPAWS_API UGameEventSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Tells everyone listening for this tag, any parent of it, or everything. */
	void Broadcast(const FLimanGameEvent& Event);

	/** Listens for a tag and all its children. An empty tag listens for everything. */
	FDelegateHandle Subscribe(FGameplayTag Tag, FOnLimanEvent::FDelegate Delegate);

	void Unsubscribe(FDelegateHandle Handle);

private:
	void Send(FGameplayTag Tag, const FLimanGameEvent& Event);

	/** Shared, so a list stays valid if a listener adds a new tag while it is being told. */
	TMap<FGameplayTag, TSharedRef<FOnLimanEvent>> Listeners;
};
