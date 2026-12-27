#include "UI/LimanBook.h"

void FLimanBook::Press(EBookPage Which)
{
	Show(Which == Page ? EBookPage::None : Which);
}

void FLimanBook::Close()
{
	if (IsOpen())
	{
		Show(EBookPage::None);
	}
}

void FLimanBook::Show(EBookPage Which)
{
	if (!IsOpen() && Which != EBookPage::None && Host.Read)
	{
		View = Host.Read(); // The game stands still while the book is open, so once is enough.
		bWholeMap = false;
		Selected = FMath::Max(View.Missions.IndexOfByPredicate([](const FBookMission& Mission) { return Mission.bFollowed; }), 0);
	}
	Page = Which;
	OnChanged.Broadcast();
}

void FLimanBook::Select(int32 Mission)
{
	if (View.Missions.IsValidIndex(Mission) && Mission != Selected)
	{
		Selected = Mission;
		OnChanged.Broadcast();
	}
}

FBox2D FLimanBook::GetMapWindow() const
{
	const FMapPlace* Cat = View.Places.FindByPredicate([](const FMapPlace& Place) { return Place.Kind == FMapPlace::EKind::Cat; });
	if (bWholeMap || !Cat)
	{
		return FBox2D(FVector2D::ZeroVector, FVector2D::UnitVector);
	}
	constexpr double Half = 0.25; // of the picture
	const FVector2D Middle(FMath::Clamp(Cat->At.X, Half, 1. - Half), FMath::Clamp(Cat->At.Y, Half, 1. - Half));
	return FBox2D(Middle - FVector2D(Half), Middle + FVector2D(Half));
}

void FLimanBook::ShowWholeMap(bool bWhole)
{
	if (bWhole != bWholeMap)
	{
		bWholeMap = bWhole;
		OnChanged.Broadcast();
	}
}

void FLimanBook::Handle(EMenuInput Input)
{
	if (!IsOpen())
	{
		return;
	}
	switch (Input)
	{
	case EMenuInput::Back:
		Close();
		break;

	case EMenuInput::Left:
	case EMenuInput::Right:
		Show(Page == EBookPage::Map ? EBookPage::Missions : EBookPage::Map);
		break;

	case EMenuInput::Up:
	case EMenuInput::Down:
		if (Page == EBookPage::Missions)
		{
			Select(Selected + (Input == EMenuInput::Down ? 1 : -1));
		}
		break;

	case EMenuInput::Choose:
		if (Page == EBookPage::Map)
		{
			ShowWholeMap(!bWholeMap);
		}
		else if (View.Missions.IsValidIndex(Selected))
		{
			const FBookMission& Mission = View.Missions[Selected];
			if (Mission.Group == FBookMission::EGroup::Active && !Mission.bFollowed && Host.Follow(Mission.Tag))
			{
				View = Host.Read();
				OnChanged.Broadcast();
			}
		}
		break;

	default:
		break;
	}
}
