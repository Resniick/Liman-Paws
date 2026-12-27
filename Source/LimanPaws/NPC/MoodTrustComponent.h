#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "NPC/AffectionRules.h"
#include "MoodTrustComponent.generated.h"

struct FLimanGameEvent;

/** How a person feels about the cat. Listens to what the cat does and sends World.Event.Pet when won over. */
UCLASS(ClassGroup = "People", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UMoodTrustComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMoodTrustComponent();

	static constexpr float FullAffection = 100.f;

	/** Ignores the cat until given a trinket. Remembered in the save. */
	UPROPERTY(EditAnywhere, Category = "People")
	bool bGrumpy = false;

	/** Has something else to do, such as a game of chess or ice cream to sell, and pays the cat no mind. */
	UPROPERTY(EditAnywhere, Category = "People")
	bool bBusy = false;

	/** Name used in the save. Must be different for every grumpy person, and must not change after release. */
	UPROPERTY(EditInstanceOnly, Category = "People")
	FName PersonId;

	/** How far away the cat is noticed, in cm. */
	UPROPERTY(EditAnywhere, Category = "People")
	float NoticeRange = 500.f;

	/** How long a person waits for more after a chirp or a rub, in seconds. */
	UPROPERTY(EditAnywhere, Category = "People")
	float CuriousSeconds = 15.f;

	UPROPERTY(EditAnywhere, Category = "People")
	float AnnoyedSeconds = 10.f;

	/** Time before the same person will pet the cat again. */
	UPROPERTY(EditAnywhere, Category = "People")
	float SecondsBetweenPets = 60.f;

	void HandleCatEvent(const FLimanGameEvent& Event);

	/** Wins a grumpy person over for good. */
	void AcceptTrinket(AActor* From);

	bool WantsTrinket() const { return bGrumpy && !bWonOver; }

	/** Petted the cat a moment ago, and will not again just yet. */
	bool HasJustPetted() const { return UntilNextPet > 0.f; }
	EHumanMood GetMood() const { return Mood; }
	float GetAffection() const { return Affection; }

	/** The cat this person last noticed. Null if it is gone. */
	AActor* GetCat() const { return Cat.Get(); }

	/** The person starts petting the cat. */
	FSimpleMulticastDelegate OnPet;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void SetMood(EHumanMood NewMood, float Seconds);
	void ReturnToRest();
	void GivePet();
	void Announce(const FGameplayTag& What) const;
	void HandleSaveReplaced();
	FName GetSaveName() const;

	EHumanMood Mood = EHumanMood::Neutral;
	float MoodLeft = 0.f;     // seconds; 0 means until something happens
	float UntilNextPet = 0.f; // seconds
	float Affection = 0.f;
	bool bWonOver = false;
	TWeakObjectPtr<AActor> Cat;
	FDelegateHandle CatHandle;
	FDelegateHandle SaveHandle;
};
