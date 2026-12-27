#include "Core/LimanPlayerController.h"

#include "Audio/MusicDirectorSubsystem.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatControls.h"
#include "Cat/CatFightComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Chess/ChessTable.h"
#include "Components/InputComponent.h"
#include "Core/LimanGameMode.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Mission/MissionSubsystem.h"
#include "InputKeyEventArgs.h"
#include "NPC/MissionGiver.h"
#include "UI/LimanHud.h"
#include "Update/UpdateSubsystem.h"
#include "Update/Updater.h"

namespace LimanTalkCamera
{
	constexpr float Distance = 135.f; // cm from the middle between the two
	constexpr float Height = 26.f;    // cm above their middles
	constexpr float FieldOfView = 44.f;

	/** A free place to see both from, best over the cat's shoulder. */
	static FTransform Find(const AActor& Cat, const AActor& Other, float Away = Distance, TConstArrayView<float> Angles = {})
	{
		static const float Talking[] = { 122.f, -122.f, 95.f, -95.f, 60.f, -60.f, 150.f, -150.f };
		const FVector Middle = (Cat.GetActorLocation() + Other.GetActorLocation()) / 2.f;
		const FVector Across = (Other.GetActorLocation() - Cat.GetActorLocation()).GetSafeNormal2D();
		FCollisionQueryParams Ignore;
		Ignore.AddIgnoredActor(&Cat);
		Ignore.AddIgnoredActor(&Other);
		FVector Best = Middle + FVector(0.f, 0.f, Away);
		for (const float Angle : Angles.IsEmpty() ? MakeArrayView(Talking) : Angles)
		{
			const FVector From = Middle + Across.RotateAngleAxis(Angle, FVector::UpVector) * Away + FVector(0.f, 0.f, Height);
			FHitResult Hit;
			if (!Cat.GetWorld()->SweepSingleByChannel(Hit, Middle + FVector(0.f, 0.f, 12.f), From, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(9.f), Ignore))
			{
				Best = From;
				break;
			}
		}
		return FTransform((Middle - FVector(0.f, 0.f, 6.f) - Best).Rotation(), Best); // A little low, as the words cover the bottom of the screen.
	}
}

void ALimanPlayerController::BeginPlay()
{
	Super::BeginPlay();
	Controls = UCatControls::Create(this);

	FMenuHost Host;
	Host.HasSave = [this] { return GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->HasSaveFile(); };
	Host.Continue = [this] { Continue(); };
	Host.NewGame = [this] { StartNewGame(); };
	Host.QuitToTitle = [this] { Reopen(TEXT("")); };
	Host.QuitToDesktop = [this]
	{
#if WITH_EDITOR
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); // Only stops playing.
#else
		UUpdateSubsystem::LeaveNow();
#endif
	};
	Host.SettingsChanged = [this] { GetGameInstance()->GetSubsystem<UMusicDirectorSubsystem>()->UpdateVolume(); };
	Host.GetUpdater = [this] { return GetGameInstance()->GetSubsystem<UUpdateSubsystem>()->GetUpdater(); };
	Host.OpenDownloads = [] { UUpdateSubsystem::OpenDownloads(); };
	Menu.Setup(MoveTemp(Host), Controls);
	if (const TSharedPtr<FUpdater> Updater = GetGameInstance()->GetSubsystem<UUpdateSubsystem>()->GetUpdater())
	{
		Updater->OnChanged.AddWeakLambda(this, [this] { Menu.HandleUpdate(); });
	}
	Menu.OnChanged.AddUObject(this, &ALimanPlayerController::UpdateFocus);
	Conversation.OnChanged.AddUObject(this, &ALimanPlayerController::UpdateFocus);
	Book.Setup({
		[this]
		{
			const ACatCharacter* Cat = Cast<ACatCharacter>(GetPawn());
			const ALimanGameMode* Mode = GetWorld()->GetAuthGameMode<ALimanGameMode>();
			return Cat && Mode ? ReadBook(*Cat, Mode->GetMapArea()) : FBookView();
		},
		[this](FGameplayTag Mission) { return GetGameInstance()->GetSubsystem<UMissionSubsystem>()->Follow(Mission); } });
	Book.OnChanged.AddUObject(this, &ALimanPlayerController::HandleBookChanged);
	UpdateFocus();
}

void ALimanPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	// The updater lives longer than a level.
	const UUpdateSubsystem* Updates = GetGameInstance() ? GetGameInstance()->GetSubsystem<UUpdateSubsystem>() : nullptr;
	if (const TSharedPtr<FUpdater> Updater = Updates ? Updates->GetUpdater() : nullptr)
	{
		Updater->OnChanged.RemoveAll(this);
	}
	Super::EndPlay(Reason);
}

void ALimanPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	WatchFight();
	const AActor* With = TalkingWith.Get();
	ACatCharacter* Cat = Cast<ACatCharacter>(GetPawn());
	if (With && Cat)
	{
		constexpr float TurnSpeed = 240.f; // degrees/s
		const FRotator Towards(0.f, (With->GetActorLocation() - Cat->GetActorLocation()).Rotation().Yaw, 0.f);
		Cat->SetActorRotation(FMath::RInterpConstantTo(Cat->GetActorRotation(), Towards, DeltaTime, TurnSpeed));
	}
}

bool ALimanPlayerController::IsFighting() const
{
	const ACatCharacter* Cat = Cast<ACatCharacter>(GetPawn());
	return Cat && Cat->GetFight()->IsFighting();
}

void ALimanPlayerController::WatchFight()
{
	if (IsFighting() == bWatchingFight)
	{
		return;
	}
	bWatchingFight = !bWatchingFight;
	SetIgnoreMoveInput(bWatchingFight);
	SetIgnoreLookInput(bWatchingFight);
	if (!bWatchingFight)
	{
		ShowCat(0.8f);
		return;
	}
	const ACatCharacter* Cat = CastChecked<ACatCharacter>(GetPawn());
	if (!TalkCamera)
	{
		TalkCamera = GetWorld()->SpawnActor<ACameraActor>();
		TalkCamera->GetCameraComponent()->SetFieldOfView(LimanTalkCamera::FieldOfView);
		TalkCamera->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	constexpr float FromTheSide = 240.f; // cm, close enough to see paws land, far enough for a hop back
	static const float Sideways[] = { 90.f, -90.f, 70.f, -70.f, 110.f, -110.f };
	TalkCamera->SetActorTransform(LimanTalkCamera::Find(*Cat, *Cat->GetFight()->GetOpponent(), FromTheSide, Sideways));
	SetViewTargetWithBlend(TalkCamera, 0.6f, VTBlend_EaseInOut, 2.f);
}

void ALimanPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ALimanPlayerController::OpenPauseMenu);
	InputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &ALimanPlayerController::OpenPauseMenu);
	InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ALimanPlayerController::OpenMissions);
	InputComponent->BindKey(EKeys::Gamepad_Special_Left, IE_Pressed, this, &ALimanPlayerController::OpenMissions);
	InputComponent->BindKey(EKeys::M, IE_Pressed, this, &ALimanPlayerController::OpenMap);
	InputComponent->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &ALimanPlayerController::OpenMap);
}

bool ALimanPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	// Closing something with a key that stays down must not count as pressing it again, here in the game.
	const bool bStillHeld = Params.Event == IE_Repeat && !IsInputKeyDown(Params.Key);
	return bStillHeld && Controls && !Controls->IsForGoing(Params.Key) ? true : Super::InputKey(Params);
}

void ALimanPlayerController::ShowTitle()
{
	LookFromTitleView();
	Menu.Open(EMenuPage::Title);
	GetGameInstance()->GetSubsystem<UUpdateSubsystem>()->Begin();
}

void ALimanPlayerController::LookFromTitleView()
{
	TArray<AActor*> Views;
	UGameplayStatics::GetAllActorsWithTag(this, TEXT("TitleView"), Views);
	if (!Views.IsEmpty())
	{
		SetViewTarget(Views[0]);
	}
}

void ALimanPlayerController::ShowCat(float BlendSeconds)
{
	if (GetPawn() && GetViewTarget() != GetPawn())
	{
		SetViewTargetWithBlend(GetPawn(), BlendSeconds, VTBlend_EaseInOut, 2.f);
	}
}

void ALimanPlayerController::TellIntro()
{
	const ALimanGameMode* Mode = GetWorld()->GetAuthGameMode<ALimanGameMode>();
	FTalk Story;
	Story.Lines = Mode ? Mode->Intro : TArray<FText>();
	Story.OnEnd = [this](bool)
	{
		ULimanSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>();
		Saves->Get().bHeardIntro = true;
		Saves->Write();
		// The first look past the cat falls on whoever the story spoke of.
		if (const AActor* Giver = GetPawn() ? FindGiver() : nullptr)
		{
			SetControlRotation(FRotator(-8.f, (Giver->GetActorLocation() - GetPawn()->GetActorLocation()).Rotation().Yaw, 0.f));
		}
		ShowCat(1.5f);
	};
	LookFromTitleView();
	Talk(MoveTemp(Story), nullptr);
}

const AActor* ALimanPlayerController::FindGiver() const
{
	const TActorIterator<AMissionGiver> It(GetWorld());
	return It ? *It : nullptr;
}

void ALimanPlayerController::Talk(FTalk What, AActor* With)
{
	if (Conversation.IsOpen())
	{
		return;
	}
	ACatCharacter* Cat = Cast<ACatCharacter>(GetPawn());
	TalkingWith = With;
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	if (Cat && With)
	{
		Cat->GetBehavior()->StopAction();
		Cat->GetCatMovement()->bWantsToSprint = false;
		Cat->GetPose()->LookAt(With);
		Cat->GetPose()->bSits = true;
		if (!TalkCamera)
		{
			TalkCamera = GetWorld()->SpawnActor<ACameraActor>();
			TalkCamera->GetCameraComponent()->SetFieldOfView(LimanTalkCamera::FieldOfView);
			TalkCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		TalkCamera->SetActorTransform(LimanTalkCamera::Find(*Cat, *With));
		SetViewTargetWithBlend(TalkCamera, 0.7f, VTBlend_EaseInOut, 2.f);
	}
	What.OnEnd = [this, OnEnd = MoveTemp(What.OnEnd)](bool bYes)
	{
		EndTalk();
		if (OnEnd)
		{
			OnEnd(bYes);
		}
	};
	Conversation.Start(MoveTemp(What));
}

void ALimanPlayerController::EndTalk()
{
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	if (const ACatCharacter* Cat = Cast<ACatCharacter>(GetPawn()))
	{
		Cat->GetPose()->LookAt(nullptr);
		Cat->GetPose()->bSits = false;
	}
	if (TalkingWith.IsValid())
	{
		ShowCat(0.7f);
	}
	TalkingWith = nullptr;
}

void ALimanPlayerController::PlayChess(AChessTable* Table)
{
	if (Chess.Get() == Table)
	{
		return;
	}
	Chess = Table;
	SetIgnoreMoveInput(Table != nullptr);
	SetIgnoreLookInput(Table != nullptr);
	if (Table)
	{
		SetViewTargetWithBlend(Table, 0.9f, VTBlend_EaseInOut, 2.f);
	}
	else
	{
		ShowCat(0.7f);
	}
	UpdateFocus();
}

void ALimanPlayerController::OpenPauseMenu()
{
	if (!Menu.IsOpen() && !Conversation.IsOpen() && !Book.IsOpen())
	{
		SetPause(true);
		Menu.Open(EMenuPage::Paused);
	}
}

void ALimanPlayerController::Continue()
{
	const bool bFromTitle = Menu.GetPage() == EMenuPage::Title;
	SetPause(false);
	Menu.Open(EMenuPage::None);
	const ULimanSaveGame& Save = GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Get();
	if (bFromTitle && !Save.bHeardIntro && Save.Missions.IsEmpty())
	{
		TellIntro();
	}
	else
	{
		ShowCat(1.5f);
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
	Reopen(TEXT("Intro"));
}

void ALimanPlayerController::Reopen(const TCHAR* Options)
{
	const FString Level = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	UGameplayStatics::OpenLevel(this, FName(*Level), true, Options);
}

void ALimanPlayerController::OpenMissions()
{
	if (!Menu.IsOpen() && !Conversation.IsOpen() && !Book.IsOpen() && !IsFighting() && !Chess.IsValid())
	{
		Book.Press(EBookPage::Missions);
	}
}

void ALimanPlayerController::OpenMap()
{
	if (!Menu.IsOpen() && !Conversation.IsOpen() && !Book.IsOpen() && !IsFighting() && !Chess.IsValid())
	{
		Book.Press(EBookPage::Map);
	}
}

void ALimanPlayerController::HandleBookChanged()
{
	SetPause(Book.IsOpen());
	UpdateFocus();
}

void ALimanPlayerController::UpdateFocus()
{
	bShowMouseCursor = Menu.IsOpen() || Conversation.IsOpen() || Book.IsOpen() || Chess.IsValid();
	if (bShowMouseCursor)
	{
		FlushPressedKeys(); // A key that is let go in the menu would otherwise stay pressed in the game.
		FInputModeUIOnly Mode;
		const ALimanHud* Hud = GetHUD<ALimanHud>();
		Mode.SetWidgetToFocus(!Hud ? nullptr : Menu.IsOpen() ? Hud->GetMenuWidget() : Book.IsOpen() ? Hud->GetBookWidget()
			: Conversation.IsOpen() ? Hud->GetTalkWidget() : Hud->GetChessWidget());
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}
