#include "Cat/CatVoiceComponent.h"

#include "Cat/CatBehaviorComponent.h"
#include "Components/AudioComponent.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"

void UCatVoiceComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UCatBehaviorComponent* Behavior = GetOwner()->FindComponentByClass<UCatBehaviorComponent>())
	{
		Behavior->OnMeow.AddDynamic(this, &UCatVoiceComponent::HandleMeow);
		Behavior->OnHiss.AddDynamic(this, &UCatVoiceComponent::HandleMeow);
		Behavior->OnPurr.AddDynamic(this, &UCatVoiceComponent::HandlePurr);
		Behavior->OnActionStopped.AddDynamic(this, &UCatVoiceComponent::HandleStopped);
	}
}

void UCatVoiceComponent::HandleMeow(FGameplayTag Action, AActor* Target)
{
	if (Action == LimanTags::Cat_Action_Meow_Hiss)
	{
		Say(Hiss);
	}
	else
	{
		SayOneOf(Action == LimanTags::Cat_Action_Meow_Yowl ? Yowls : Meows);
	}
}

int32 UCatVoiceComponent::PickOther(int32 Count, int32 Last)
{
	if (Count < 2 || Last < 0 || Last >= Count)
	{
		return FMath::RandHelper(Count);
	}
	return (Last + 1 + FMath::RandHelper(Count - 1)) % Count;
}

void UCatVoiceComponent::SayOneOf(TConstArrayView<TObjectPtr<USoundBase>> Sounds)
{
	if (!Sounds.IsEmpty())
	{
		LastSaid = PickOther(Sounds.Num(), LastSaid);
		Say(Sounds[LastSaid]);
	}
}

void UCatVoiceComponent::HandlePurr(FGameplayTag Action, AActor* Target)
{
	if (!PurrPlayer && Purr)
	{
		PurrPlayer = UGameplayStatics::CreateSound2D(this, Purr, 1.f, 1.f, 0.f, nullptr, false, /*bAutoDestroy*/ false);
	}
	// Announced every frame while purring, so only start it once.
	if (PurrPlayer && (!PurrPlayer->IsPlaying() || PurrPlayer->GetPlayState() == EAudioComponentPlayState::FadingOut))
	{
		PurrPlayer->SetVolumeMultiplier(ULimanSettings::Get().GetEffectsGain());
		PurrPlayer->FadeIn(0.3f);
	}
}

void UCatVoiceComponent::HandleStopped(FGameplayTag Action, AActor* Target)
{
	if (PurrPlayer && Action == LimanTags::Cat_Action_Purr)
	{
		PurrPlayer->FadeOut(0.5f, 0.f);
	}
}

void UCatVoiceComponent::Say(USoundBase* Sound) const
{
	if (Sound)
	{
		// No two meows are quite the same.
		UGameplayStatics::PlaySound2D(this, Sound, ULimanSettings::Get().GetEffectsGain(), FMath::FRandRange(0.94f, 1.08f));
	}
}
