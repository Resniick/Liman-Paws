#include "Cat/CatControls.h"

#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

#define LOCTEXT_NAMESPACE "CatControls"

UCatControls* UCatControls::Create(UObject* Outer)
{
	UCatControls* Controls = NewObject<UCatControls>(Outer);
	Controls->Mapping = NewObject<UInputMappingContext>(Controls, TEXT("CatMapping"));
	UInputMappingContext* Mapping = Controls->Mapping;

	const auto Action = [Controls](const TCHAR* Name, EInputActionValueType Type = EInputActionValueType::Boolean)
	{
		UInputAction* Made = NewObject<UInputAction>(Controls, Name);
		Made->ValueType = Type;
		return Made;
	};
	const auto Button = [Mapping, &Action](const TCHAR* Name, FKey Keyboard, FKey Gamepad)
	{
		UInputAction* Made = Action(Name);
		Mapping->MapKey(Made, Keyboard);
		Mapping->MapKey(Made, Gamepad);
		return Made;
	};
	// A key that pushes a direction. Keys push right by default; swizzle turns that into forward.
	const auto Direction = [Mapping](const UInputAction* Made, FKey Key, bool bForward, bool bNegative)
	{
		FEnhancedActionKeyMapping& Entry = Mapping->MapKey(Made, Key);
		if (bForward)
		{
			Entry.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Mapping));
		}
		if (bNegative)
		{
			Entry.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
		}
	};
	const auto Stick = [Mapping](const UInputAction* Made, FKey Key)
	{
		Mapping->MapKey(Made, Key).Modifiers.Add(NewObject<UInputModifierDeadZone>(Mapping));
	};

	Controls->Move = Action(TEXT("Move"), EInputActionValueType::Axis2D);
	Direction(Controls->Move, EKeys::W, true, false);
	Direction(Controls->Move, EKeys::S, true, true);
	Direction(Controls->Move, EKeys::D, false, false);
	Direction(Controls->Move, EKeys::A, false, true);
	Stick(Controls->Move, EKeys::Gamepad_Left2D);

	Controls->Look = Action(TEXT("Look"), EInputActionValueType::Axis2D);
	Mapping->MapKey(Controls->Look, EKeys::Mouse2D);
	Controls->LookStick = Action(TEXT("LookStick"), EInputActionValueType::Axis2D);
	Stick(Controls->LookStick, EKeys::Gamepad_Right2D);

	Controls->Jump = Button(TEXT("Jump"), EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom);
	Controls->Sprint = Button(TEXT("Sprint"), EKeys::LeftShift, EKeys::Gamepad_RightTrigger);
	Controls->Stalk = Button(TEXT("Stalk"), EKeys::LeftControl, EKeys::Gamepad_FaceButton_Right);
	Controls->Hurry = Action(TEXT("Hurry"));
	Mapping->MapKey(Controls->Hurry, EKeys::C);
	Controls->Meow = Button(TEXT("Meow"), EKeys::E, EKeys::Gamepad_FaceButton_Left);
	Controls->Purr = Button(TEXT("Purr"), EKeys::F, EKeys::Gamepad_FaceButton_Top);
	Controls->Interact = Button(TEXT("Interact"), EKeys::T, EKeys::Gamepad_LeftShoulder);
	Controls->Groom = Button(TEXT("Groom"), EKeys::R, EKeys::Gamepad_DPad_Down);
	Controls->Swipe = Button(TEXT("Swipe"), EKeys::LeftMouseButton, EKeys::Gamepad_RightShoulder);
	Controls->Arch = Button(TEXT("Arch"), EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger);
	return Controls;
}

bool UCatControls::IsForGoing(const FKey& Key) const
{
	return Mapping->GetMappings().ContainsByPredicate([&](const FEnhancedActionKeyMapping& Entry) { return Entry.Key == Key && (Entry.Action == Move || Entry.Action == Sprint); });
}

FText UCatControls::GetKeyText(const UInputAction* Action, bool bGamepad) const
{
	// Unreal's own names are long ("Gamepad Face Button Bottom"). Players know these.
	static const TMap<FKey, FText> Short = {
		{ EKeys::SpaceBar, LOCTEXT("Space", "Space") },
		{ EKeys::LeftShift, LOCTEXT("Shift", "Shift") },
		{ EKeys::LeftControl, LOCTEXT("Ctrl", "Ctrl") },
		{ EKeys::LeftMouseButton, LOCTEXT("LeftClick", "Left click") },
		{ EKeys::RightMouseButton, LOCTEXT("RightClick", "Right click") },
		{ EKeys::Gamepad_LeftTrigger, INVTEXT("LT") },
		{ EKeys::Gamepad_FaceButton_Bottom, INVTEXT("A") },
		{ EKeys::Gamepad_FaceButton_Right, INVTEXT("B") },
		{ EKeys::Gamepad_FaceButton_Left, INVTEXT("X") },
		{ EKeys::Gamepad_FaceButton_Top, INVTEXT("Y") },
		{ EKeys::Gamepad_LeftShoulder, INVTEXT("LB") },
		{ EKeys::Gamepad_RightShoulder, INVTEXT("RB") },
		{ EKeys::Gamepad_RightTrigger, INVTEXT("RT") },
		{ EKeys::Gamepad_DPad_Down, LOCTEXT("DPadDown", "D-pad down") }
	};
	for (const FEnhancedActionKeyMapping& Entry : Mapping->GetMappings())
	{
		if (Entry.Action == Action && Entry.Key.IsGamepadKey() == bGamepad)
		{
			const FText* Known = Short.Find(Entry.Key);
			return Known ? *Known : Entry.Key.GetDisplayName(false);
		}
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
