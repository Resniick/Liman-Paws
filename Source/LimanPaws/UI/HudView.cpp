#include "UI/HudView.h"

#include "Animals/RivalCat.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatControls.h"
#include "Cat/CatFightComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "Cat/CatSwimComponent.h"
#include "Chess/ChessTable.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Interaction/Interactable.h"
#include "Interaction/InteractionComponent.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionObjective.h"
#include "Mission/MissionSubsystem.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MissionGiver.h"
#include "NPC/MoodTrustComponent.h"
#include "World/ClimbArea.h"
#include "World/SunnySpot.h"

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
	View.Breath = Cat.GetSwim()->GetBreath();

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

	constexpr float NewsRange = 2500.f; // cm
	const auto Lead = [&View, &Cat](const AActor& Who, const FText& Name, const FText& Prompt, const FText& Where)
	{
		if (View.MissionTitle.IsEmpty())
		{
			View.MissionTitle = Prompt;
			View.MissionStep = Where;
		}
		else if (FVector::Dist2D(Who.GetActorLocation(), Cat.GetActorLocation()) >= NewsRange)
		{
			return;
		}
		View.Giver = &Who;
		View.GiverName = Name;
	};
	for (TActorIterator<AMissionGiver> It(Cat.GetWorld()); It; ++It)
	{
		if (It->HasNews())
		{
			Lead(**It, It->DisplayName, It->GetPrompt(), It->Whereabouts);
		}
	}
	const ARivalCat* Fought = Cast<ARivalCat>(Cat.GetFight()->GetOpponent());
	for (TActorIterator<ARivalCat> It(Cat.GetWorld()); It; ++It)
	{
		if (It->HasNews())
		{
			Lead(**It, It->DisplayName, It->GetPrompt(), It->PlaceName);
		}
	}

	// While rubbing, the meter stays on that person even if someone else walks past.
	const ECatAction Action = Cat.GetBehavior()->GetCurrentAction();
	const AActor* Nearest = Action == ECatAction::Purr ? Cat.GetBehavior()->GetTarget()
		: UCatInterestComponent::FindNearest(Cat.GetWorld(), ECatInterest::Person, Cat.GetActorLocation(), GetDefault<UMoodTrustComponent>()->NoticeRange);
	for (TActorIterator<AChessTable> It(Cat.GetWorld()); It; ++It)
	{
		if (It->IsPlaying())
		{
			return View; // The board says what there is to do, and nothing may cover it.
		}
	}

	const AHumanCharacter* Person = Cast<AHumanCharacter>(Nearest);
	View.Person = Person;
	if (Person)
	{
		View.Affection = Person->GetMoodTrust()->GetAffection() / UMoodTrustComponent::FullAffection;
	}

	// A fight takes over the screen.
	if (Fought)
	{
		const FStandoff& Standoff = Fought->GetStandoff();
		View.MissionTitle = FText::GetEmpty();
		View.Giver = nullptr;
		View.Person = nullptr;
		View.Rival = Fought->DisplayName;
		View.MyNerve = Standoff.Mine;
		View.HisNerve = Standoff.His;
		switch (Standoff.Beat)
		{
		case FStandoff::EBeat::Lifting:
			View.Hint = Standoff.bLesson ? LOCTEXT("LearnBlock", "His paw is up. Hold to block, or jump back")
				: LOCTEXT("Block", "Block!");
			View.HintAction = Cat.GetControls().Arch;
			break;
		case FStandoff::EBeat::Open:
			View.Hint = Standoff.bLesson ? LOCTEXT("LearnSwipe", "He is off balance. Now swipe!") : LOCTEXT("Swipe", "Swipe!");
			View.HintAction = Cat.GetControls().Swipe;
			break;
		default:
			View.Hint = Standoff.bLesson ? LOCTEXT("LearnWait", "Wait for him to lift a paw") : LOCTEXT("Wait", "Wait...");
			break;
		}
	}
	else if (const IInteractable* Usable = Cast<IInteractable>(Cat.GetInteraction()->GetFocused()))
	{
		View.Hint = Usable->GetPrompt();
		View.HintAction = Cat.GetControls().Interact;
	}
	else if (ASunnySpot::FindAt(Cat.GetWorld(), Cat.GetActorLocation()) && Action == ECatAction::None)
	{
		View.Hint = LOCTEXT("Sun", "Sit still and enjoy the sun");
	}
	else if (const AClimbArea* Ahead = Cat.GetClimb()->FindAhead(Cat.GetActorForwardVector()); Ahead && Ahead->bLeadsUp && Cat.GetCatMovement()->IsMovingOnGround())
	{
		View.Hint = LOCTEXT("Climb", "Jump up and climb");
		View.HintAction = Cat.GetControls().Jump;
	}
	else if (Person && Action != ECatAction::Purr && Action != ECatAction::Groom)
	{
		LimanHudView::AddHint(View, Cat, *Person);
	}
	return View;
}

FText DescribeMood(EHumanMood Mood)
{
	switch (Mood)
	{
	case EHumanMood::Curious: return LOCTEXT("Curious", "curious");
	case EHumanMood::Charmed: return LOCTEXT("Charmed", "charmed");
	case EHumanMood::Annoyed: return LOCTEXT("Annoyed", "annoyed");
	case EHumanMood::Wary: return LOCTEXT("Wary", "grumpy");
	default: return LOCTEXT("Neutral", "has not noticed you");
	}
}

static FVector2D KeepOffMission(const FVector2D& Place)
{
	const FVector2D Mission(540.f, 240.f); // The corner taken by the mission, with half a meter beside and a whole one below.
	return Place.X < Mission.X && Place.Y < Mission.Y ? FVector2D(Place.X, Mission.Y) : Place;
}

FVector2D PlaceMeter(const FVector2D& Head, const FVector2D& Screen)
{
	const FVector2D Half(110.f, 90.f); // Half its width, and its height with some air above.
	FVector2D Place(FMath::Clamp(Head.X, Half.X, FMath::Max(Screen.X - Half.X, Half.X)), FMath::Clamp(Head.Y, Half.Y, FMath::Max(Screen.Y - Half.Y, Half.Y)));
	return KeepOffMission(Place);
}

FVector2D PlaceMark(const FVector2D& Where, bool bInFront, bool bToTheRight, const FVector2D& Screen)
{
	const FVector2D Edge(110.f, 90.f);
	constexpr float Bottom = 160.f; // Where the hint is.
	if (!bInFront)
	{
		return FVector2D(bToTheRight ? Screen.X - Edge.X : Edge.X, Screen.Y * 0.45f);
	}
	FVector2D Place(FMath::Clamp(Where.X, Edge.X, FMath::Max(Screen.X - Edge.X, Edge.X)), FMath::Clamp(Where.Y, Edge.Y, FMath::Max(Screen.Y - Bottom, Edge.Y)));
	return KeepOffMission(Place);
}

#undef LOCTEXT_NAMESPACE
