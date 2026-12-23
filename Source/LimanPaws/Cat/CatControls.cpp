#include "Cat/CatControls.h"

#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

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
	Controls->Meow = Button(TEXT("Meow"), EKeys::E, EKeys::Gamepad_FaceButton_Left);
	Controls->Purr = Button(TEXT("Purr"), EKeys::F, EKeys::Gamepad_FaceButton_Top);
	Controls->Interact = Button(TEXT("Interact"), EKeys::Q, EKeys::Gamepad_LeftShoulder);
	Controls->Groom = Button(TEXT("Groom"), EKeys::R, EKeys::Gamepad_DPad_Down);
	Controls->Swipe = Button(TEXT("Swipe"), EKeys::LeftMouseButton, EKeys::Gamepad_RightShoulder);
	return Controls;
}
