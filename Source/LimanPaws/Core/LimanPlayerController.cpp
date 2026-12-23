#include "Core/LimanPlayerController.h"

#include "Audio/MusicDirectorSubsystem.h"
#include "Camera/CameraTypes.h"
#include "Cat/CatControls.h"
#include "Components/InputComponent.h"
#include "Core/LimanGameMode.h"
#include "Core/LimanSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/LimanHud.h"

void ALimanPlayerController::BeginPlay()
{
	Super::BeginPlay();
	Controls = UCatControls::Create(this);

	FMenuHost Host;
	Host.HasSave = [this] { return GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->HasSaveFile(); };
	Host.Continue = [this] { Continue(); };
	Host.NewGame = [this] { StartNewGame(); };
	Host.QuitToTitle = [this] { Reopen(TEXT("")); };
	Host.QuitToDesktop = [this] { UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); };
	Host.SettingsChanged = [this] { GetGameInstance()->GetSubsystem<UMusicDirectorSubsystem>()->UpdateVolume(); };
	Menu.Setup(MoveTemp(Host), Controls);
	Menu.OnChanged.AddUObject(this, &ALimanPlayerController::HandleMenuChanged);
	HandleMenuChanged();
}

void ALimanPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ALimanPlayerController::OpenPauseMenu);
	InputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &ALimanPlayerController::OpenPauseMenu);
}

void ALimanPlayerController::ShowTitle()
{
	TArray<AActor*> Views;
	UGameplayStatics::GetAllActorsWithTag(this, TEXT("TitleView"), Views);
	if (!Views.IsEmpty())
	{
		SetViewTarget(Views[0]);
	}
	Menu.Open(EMenuPage::Title);
}

void ALimanPlayerController::OpenPauseMenu()
{
	if (!Menu.IsOpen())
	{
		SetPause(true);
		Menu.Open(EMenuPage::Paused);
	}
}

void ALimanPlayerController::Continue()
{
	SetPause(false);
	Menu.Open(EMenuPage::None);
	if (GetViewTarget() != GetPawn())
	{
		constexpr float BlendSeconds = 1.5f;
		SetViewTargetWithBlend(GetPawn(), BlendSeconds, VTBlend_EaseInOut, 2.f);
	}
	if (ALimanGameMode* Mode = GetWorld()->GetAuthGameMode<ALimanGameMode>())
	{
		Mode->StartMissions();
	}
}

void ALimanPlayerController::StartNewGame()
{
	ULimanSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>();
	if (!Saves->HasSaveFile())
	{
		Continue(); // The town is still untouched.
		return;
	}
	Saves->StartNewGame();
	Reopen(TEXT("Play"));
}

void ALimanPlayerController::Reopen(const TCHAR* Options)
{
	const FString Level = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	UGameplayStatics::OpenLevel(this, FName(*Level), true, Options);
}

void ALimanPlayerController::HandleMenuChanged()
{
	bShowMouseCursor = Menu.IsOpen();
	if (Menu.IsOpen())
	{
		FlushPressedKeys(); // A key that is let go in the menu would otherwise stay pressed in the game.
		FInputModeUIOnly Mode;
		const ALimanHud* Hud = GetHUD<ALimanHud>();
		Mode.SetWidgetToFocus(Hud ? Hud->GetMenuWidget() : nullptr);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}
