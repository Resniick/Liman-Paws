#include "Interaction/Conversation.h"

void FConversation::Start(FTalk What)
{
	Talk = MoveTemp(What);
	Page = Selected = 0;
	bOpen = true;
	if (Talk.Lines.IsEmpty())
	{
		End(false);
		return;
	}
	OnChanged.Broadcast();
}

FText FConversation::GetLine() const
{
	return bOpen ? Talk.Lines[Page] : FText();
}

TArray<FText> FConversation::GetChoices() const
{
	const bool bAsks = bOpen && Page == Talk.Lines.Num() - 1 && !Talk.Yes.IsEmpty();
	return bAsks ? TArray<FText>{ Talk.Yes, Talk.No } : TArray<FText>();
}

void FConversation::Select(int32 Choice)
{
	if (GetChoices().IsValidIndex(Choice))
	{
		Selected = Choice;
	}
}

void FConversation::Handle(EMenuInput Input)
{
	if (!bOpen)
	{
		return;
	}
	const bool bLast = Page == Talk.Lines.Num() - 1;
	switch (Input)
	{
	case EMenuInput::Up:
	case EMenuInput::Left:
		Select(0);
		break;

	case EMenuInput::Down:
	case EMenuInput::Right:
		Select(1);
		break;

	case EMenuInput::Choose:
	case EMenuInput::Back:
		if (bLast)
		{
			End(Input == EMenuInput::Choose && !Talk.Yes.IsEmpty() && Selected == 0);
			break;
		}
		Page = Input == EMenuInput::Back ? Talk.Lines.Num() - 1 : Page + 1;
		OnChanged.Broadcast();
		break;

	default:
		break;
	}
}

void FConversation::End(bool bYes)
{
	// Closed first, as the answer may begin another conversation.
	bOpen = false;
	const TFunction<void(bool)> OnEnd = MoveTemp(Talk.OnEnd);
	OnChanged.Broadcast();
	if (OnEnd)
	{
		OnEnd(bYes);
	}
}
