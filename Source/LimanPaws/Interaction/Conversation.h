#pragma once

#include "CoreMinimal.h"
#include "UI/LimanMenu.h"

/** What someone has to say, one page at a time, and perhaps a question at the end. */
struct FTalk
{
	FText Who; // Empty for a storyteller.
	TArray<FText> Lines;

	/** The answers on the last page. Leave both empty if nothing is asked. */
	FText Yes;
	FText No;

	/** Called once, when it is over. True if the answer was yes. */
	TFunction<void(bool)> OnEnd;
};

/** Goes through what someone says. Knows nothing about drawing; SLimanTalk does that. */
class LIMANPAWS_API FConversation
{
public:
	void Start(FTalk What);

	bool IsOpen() const { return bOpen; }
	const FText& GetWho() const { return Talk.Who; }
	FText GetLine() const;

	/** Empty while there is more to hear, or when nothing is asked. */
	TArray<FText> GetChoices() const;
	int32 GetSelected() const { return Selected; }
	void Select(int32 Choice);

	/** Back skips to the last page, and there it means no. */
	void Handle(EMenuInput Input);

	FSimpleMulticastDelegate OnChanged;

private:
	void End(bool bYes);

	FTalk Talk;
	int32 Page = 0;
	int32 Selected = 0;
	bool bOpen = false;
};
