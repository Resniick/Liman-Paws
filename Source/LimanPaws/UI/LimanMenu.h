#pragma once

#include "CoreMinimal.h"

class UCatControls;
struct FKey;

enum class EMenuPage : uint8
{
	None,
	Title,
	ReplaceSave,
	Paused,
	Settings,
	Controls
};

enum class EMenuInput : uint8
{
	None,
	Up,
	Down,
	Left,
	Right,
	Choose,
	Back
};

struct FMenuLine
{
	FText Label;

	/** Shown on the right, such as "80 %". */
	TFunction<FText()> Value;

	/** What a click or the main button does. Without this and Adjust, a line is only for reading. */
	TFunction<void()> Choose;

	/** What left (-1) and right (+1) do. */
	TFunction<void(int32)> Adjust;

	bool CanSelect() const { return Choose || Adjust; }
};

/** What the menu asks the game to do. */
struct FMenuHost
{
	TFunction<bool()> HasSave;
	TFunction<void()> Continue; // from the title or from a pause
	TFunction<void()> NewGame;
	TFunction<void()> QuitToTitle;
	TFunction<void()> QuitToDesktop;
	TFunction<void()> SettingsChanged;
};

/** The pages of the menu and what each line does. Knows nothing about drawing; SLimanMenu does that. */
class LIMANPAWS_API FLimanMenu
{
public:
	void Setup(FMenuHost InHost, const UCatControls* InControls);

	/** Shows a page, forgetting where the player was before. None closes the menu. */
	void Open(EMenuPage Page);

	bool IsOpen() const { return Page != EMenuPage::None; }
	EMenuPage GetPage() const { return Page; }
	FText GetHeading() const;
	const TArray<FMenuLine>& GetLines() const { return Lines; }
	int32 GetSelected() const { return Selected; }

	void Select(int32 Line);
	void Handle(EMenuInput Input);

	/** Keyboard and gamepad do the same. */
	static EMenuInput FromKey(const FKey& Key);

	/** The page or its lines changed. */
	FSimpleMulticastDelegate OnChanged;

private:
	void Show(EMenuPage NewPage);

	FMenuHost Host;
	TWeakObjectPtr<const UCatControls> Controls;
	EMenuPage Page = EMenuPage::None;
	TArray<TPair<EMenuPage, int32>> Before; // and the line that was selected there
	TArray<FMenuLine> Lines;
	int32 Selected = 0;
};
