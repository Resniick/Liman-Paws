#include "UI/HudView.h"

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatControls.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Interaction/Interactable.h"
#include "Interaction/InteractionComponent.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionObjective.h"
#include "Mission/MissionSubsystem.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MoodTrustComponent.h"

#define LOCTEXT_NAMESPACE "Hud"

namespace LimanHudView
{
	/** Suggests the next step of charming someone. */
	static void AddHint(FHudView& View, const ACatCharacter& Cat, const AHumanCharacter& Person)
	{
		const UCatControls& Controls = Cat.GetControls();
		const FText& Name = Person.DisplayName;
		switch (Person.GetMoodTrust()->GetMood())
		{
		case EHumanMood::Neutral:
			View.Hint = LOCTEXT("Meow", "Say hello");
			View.HintAction = Controls.Meow;
			break;

		case EHumanMood::Curious:
			if (Cat.GetBehavior()->FindPurrTarget())
			{
				View.Hint = LOCTEXT("Rub", "Hold to rub against their legs");
				View.HintAction = Controls.Purr;
			}
			else
			{
				View.Hint = FText::Format(LOCTEXT("Closer", "Go closer to {0}"), Name);
			}
			break;

		case EHumanMood::Annoyed:
			View.Hint = LOCTEXT("Groom", "Hold to groom until they calm down");
			View.HintAction = Controls.Groom;
			break;

		case EHumanMood::Wary:
			View.Hint = View.Trinkets > 0
				? FText::Format(LOCTEXT("GiveCloser", "Bring the trinket to {0}"), Name)
				: FText::Format(LOCTEXT("Grumpy", "{0} is grumpy. Something shiny might help"), Name);
			break;

		default:
			break; // Charmed: let them be.
		}
	}
}

FHudView ReadHud(const ACatCharacter& Cat)
{
	FHudView View;
	View.Stamina = Cat.GetStamina()->Get() / Cat.GetStamina()->Max;

	const UGameInstance* Game = Cat.GetGameInstance();
	if (!Game)
	{
		return View;
	}
	View.Trinkets = Game->GetSubsystem<ULimanSaveSubsystem>()->Get().TrinketsHeld;

	const UMissionSubsystem* Missions = Game->GetSubsystem<UMissionSubsystem>();
	const FGameplayTag Focused = Missions->GetFocusedMission();
	const UMissionDataAsset* Mission = Missions->GetActiveData(Focused);
	const UMissionObjectiveBase* Step = Missions->GetCurrentObjective(Focused);
	if (Mission && Step)
	{
		View.MissionTitle = Mission->Title;
		View.MissionStep = Step->Description;
		View.MissionProgress = Step->GetProgressText();
	}

	// While rubbing, the meter stays on that person even if someone else walks past.
	const ECatAction Action = Cat.GetBehavior()->GetCurrentAction();
	const AActor* Nearest = Action == ECatAction::Purr ? Cat.GetBehavior()->GetTarget()
		: UCatInterestComponent::FindNearest(Cat.GetWorld(), ECatInterest::Person, Cat.GetActorLocation(), GetDefault<UMoodTrustComponent>()->NoticeRange);
	const AHumanCharacter* Person = Cast<AHumanCharacter>(Nearest);
	View.Person = Person;
	if (Person)
	{
		View.Affection = Person->GetMoodTrust()->GetAffection() / UMoodTrustComponent::FullAffection;
	}

	if (const IInteractable* Usable = Cast<IInteractable>(Cat.GetInteraction()->GetFocused()))
	{
		View.Hint = Usable->GetPrompt();
		View.HintAction = Cat.GetControls().Interact;
	}
	else if (Person && Action != ECatAction::Purr && Action != ECatAction::Groom)
	{
		LimanHudView::AddHint(View, Cat, *Person);
	}
	return View;
}

FVector2D PlaceMeter(const FVector2D& Head, const FVector2D& Screen)
{
	const FVector2D Half(110.f, 90.f); // Half its width, and its height with some air above.
	FVector2D Place(FMath::Clamp(Head.X, Half.X, FMath::Max(Screen.X - Half.X, Half.X)), FMath::Clamp(Head.Y, Half.Y, FMath::Max(Screen.Y - Half.Y, Half.Y)));
	const FVector2D Mission(540.f, 210.f); // The corner taken by the mission, with half a meter beside and a whole one below.
	if (Place.X < Mission.X && Place.Y < Mission.Y)
	{
		Place.Y = Mission.Y;
	}
	return Place;
}

#undef LOCTEXT_NAMESPACE
