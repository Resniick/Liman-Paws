#include "Chess/ChessTable.h"

#include "Async/Async.h"
#include "Camera/CameraComponent.h"
#include "Cat/CatCharacter.h"
#include "Chess/ChessNet.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanPlayerController.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Interaction/Touch.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MoodTrustComponent.h"

#define LOCTEXT_NAMESPACE "Chess"

using namespace LimanChess;

namespace LimanChessTable
{
	const FVector CatSeat(-52.f, 0.f, 62.f);  // where the middle of the cat is, on its stool and cushion
	const FVector Aside(-60.f, 75.f, 20.f);   // where it lands when it gets up
	const FVector ViewFrom(-65.f, 0.f, 184.f); // low enough to see the pieces from the side as well as from above
	const FRotator ViewTowards(-58.f, 0.f, 0.f);
	constexpr float Lifted = 4.f;             // cm above the board, a piece in the hand
	constexpr float ReachSeconds = 0.55f;     // his hand, to the piece and then to where it goes

	static const FLinearColor Boxwood(0.5f, 0.36f, 0.18f), Ebony(0.012f, 0.008f, 0.006f);
	static const FLinearColor Pointing(1.f, 0.6f, 0.05f), Held(0.05f, 0.7f, 0.65f), Open(0.2f, 0.9f, 0.25f);

	void Dye(UPrimitiveComponent& What, const FLinearColor& Color)
	{
		What.SetCustomPrimitiveDataVector4(0, FVector4(Color.R, Color.G, Color.B, 1.f));
	}
}

AChessTable::AChessTable()
{
	PrimaryActorTick.bCanEverTick = true;
	Table = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Table"));
	Table->SetMobility(EComponentMobility::Static);
	Table->SetCollisionProfileName(TEXT("BlockAll"));
	RootComponent = Table;
	LimanTouch::Add(*this, Table, 45.f, FVector(-30.f, 0.f, 20.f)); // on the cat's side
	View = CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
	View->SetupAttachment(Table);
	View->SetRelativeLocationAndRotation(LimanChessTable::ViewFrom, LimanChessTable::ViewTowards);
	View->SetFieldOfView(56.f);
	View->bConstrainAspectRatio = false;
	View->SetAspectRatio(16.f / 9.f);
	View->bOverrideAspectRatioAxisConstraint = true;
	View->AspectRatioAxisConstraint = AspectRatio_MaintainYFOV; // a wider screen shows more table, never less board
}

FVector AChessTable::GetSquarePlace(int32 Square) const
{
	const float X = (Square / 8 - 3.5f) * SquareSize, Y = (Square % 8 - 3.5f) * SquareSize;
	return GetActorTransform().TransformPosition(FVector(X, Y, BoardTop));
}

int32 AChessTable::SquareHit(const FVector& From, const FVector& Way) const
{
	const FTransform To = GetActorTransform();
	const FVector Local = To.InverseTransformPosition(From), Towards = To.InverseTransformVector(Way);
	if (Towards.Z >= -UE_KINDA_SMALL_NUMBER)
	{
		return INDEX_NONE;
	}
	const FVector At = Local + Towards * ((BoardTop - Local.Z) / Towards.Z);
	const int32 Rank = FMath::FloorToInt32(At.X / SquareSize + 4.f), File = FMath::FloorToInt32(At.Y / SquareSize + 4.f);
	return Rank >= 0 && Rank < 8 && File >= 0 && File < 8 ? Rank * 8 + File : INDEX_NONE;
}

void AChessTable::BeginPlay()
{
	Super::BeginPlay();
	if (Opponent)
	{
		Opponent->GetMoodTrust()->bBusy = true;
	}
	const auto Add = [this](UStaticMeshComponent* Made, UStaticMesh* Mesh)
	{
		Made->SetStaticMesh(Mesh);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetupAttachment(Table);
		Made->RegisterComponent();
	};
	for (int32 Index = 0; Index < 12; ++Index)
	{
		UInstancedStaticMeshComponent* Made = NewObject<UInstancedStaticMeshComponent>(this);
		Add(Made, PieceMeshes.IsValidIndex(Index % 6) ? PieceMeshes[Index % 6] : nullptr);
		LimanChessTable::Dye(*Made, Index < 6 ? LimanChessTable::Boxwood : LimanChessTable::Ebony);
		Made->SetCastShadow(false); // Long shadows of one side looked like pieces of the other.
		Pieces.Add(Made);
	}
	CursorMark = NewObject<UStaticMeshComponent>(this);
	Add(CursorMark, MarkMesh);
	LimanChessTable::Dye(*CursorMark, LimanChessTable::Pointing);
	ChosenMark = NewObject<UStaticMeshComponent>(this);
	Add(ChosenMark, MarkMesh);
	LimanChessTable::Dye(*ChosenMark, LimanChessTable::Held);
	Targets = NewObject<UInstancedStaticMeshComponent>(this);
	Add(Targets, MarkMesh);
	LimanChessTable::Dye(*Targets, LimanChessTable::Open);

	if (UGameInstance* Instance = GetGameInstance())
	{
		SaveHandle = Instance->GetSubsystem<ULimanSaveSubsystem>()->OnSaveReplaced.AddUObject(this, &AChessTable::Recall);
	}
	Recall();
}

void AChessTable::EndPlay(const EEndPlayReason::Type Reason)
{
	StopThinking();
	if (UGameInstance* Instance = GetGameInstance())
	{
		Instance->GetSubsystem<ULimanSaveSubsystem>()->OnSaveReplaced.Remove(SaveHandle);
	}
	Super::EndPlay(Reason);
}

void AChessTable::Recall()
{
	StopThinking();
	Game.Reset();
	Moves.Reset();
	Chosen = INDEX_NONE;
	bCarrying = false;
	const UGameInstance* Instance = GetGameInstance();
	if (Instance)
	{
		for (const FString& Text : Instance->GetSubsystem<ULimanSaveSubsystem>()->Get().ChessMoves)
		{
			if (!Game.Play(Game.GetBoard().Parse(TCHAR_TO_UTF8(*Text))))
			{
				break; // Not a game by these rules. As far as it goes.
			}
			Moves.Add(Text);
		}
	}
	ShowPieces();
	ShowMarks();
}

void AChessTable::Remember() const
{
	if (const UGameInstance* Instance = GetGameInstance())
	{
		ULimanSaveSubsystem* Saves = Instance->GetSubsystem<ULimanSaveSubsystem>();
		Saves->Get().ChessMoves = Moves;
		Saves->Write();
	}
}

bool AChessTable::IsCatsTurn() const
{
	return Game.GetResult() == EResult::Ongoing && Game.GetBoard().GetSide() == White;
}

FText AChessTable::GetStatus() const
{
	const bool bCheck = Game.GetBoard().InCheck();
	switch (Game.GetResult())
	{
	case EResult::WhiteWins: return LOCTEXT("Won", "Checkmate. You win!");
	case EResult::BlackWins: return LOCTEXT("Lost", "Checkmate. İhsan wins.");
	case EResult::Stalemate: return LOCTEXT("Stalemate", "Stalemate. A draw.");
	case EResult::Repetition: return LOCTEXT("Repetition", "The same position three times. A draw.");
	case EResult::FiftyMoves: return LOCTEXT("Fifty", "Fifty moves and nothing happened. A draw.");
	case EResult::BareKings: return LOCTEXT("Bare", "Not enough left to mate with. A draw.");
	default: break;
	}
	if (Game.GetBoard().GetSide() == Black)
	{
		return bCheck ? LOCTEXT("HisCheck", "Check! İhsan is thinking...") : LOCTEXT("His", "İhsan is thinking...");
	}
	return bCheck ? LOCTEXT("YourCheck", "Check! Your move.") : LOCTEXT("Yours", "Your move.");
}

bool AChessTable::CanInteract(const AActor* By) const
{
	return !IsPlaying() && Cast<ACatCharacter>(By) && FVector::Dist2D(By->GetActorLocation(), GetActorLocation()) < 140.f;
}

FText AChessTable::GetPrompt() const
{
	return LOCTEXT("Play", "Play chess");
}

void AChessTable::Interact(AActor* By)
{
	if (ACatCharacter* Cat = Cast<ACatCharacter>(By))
	{
		Sit(*Cat);
	}
}

void AChessTable::Sit(ACatCharacter& Cat)
{
	Player = &Cat;
	const FVector Seat = GetActorTransform().TransformPosition(LimanChessTable::CatSeat);
	Cat.Settle(Seat, FRotator(0.f, GetActorRotation().Yaw, 0.f));
	if (Game.GetResult() != EResult::Ongoing)
	{
		NewGame();
	}
	ShowMarks();
	if (ALimanPlayerController* Controller = Cat.GetController<ALimanPlayerController>())
	{
		Controller->PlayChess(this);
	}
}

void AChessTable::Leave()
{
	ACatCharacter* Cat = Player.Get();
	Player = nullptr;
	Drop();
	Chosen = INDEX_NONE;
	ShowMarks();
	if (!Cat)
	{
		return;
	}
	Cat->Unsettle(GetActorTransform().TransformPosition(LimanChessTable::Aside));
	if (ALimanPlayerController* Controller = Cat->GetController<ALimanPlayerController>())
	{
		Controller->PlayChess(nullptr);
	}
}

void AChessTable::Handle(EMenuInput Input)
{
	// As seen from the cat's chair: up is towards him, right is towards the h file.
	const int32 File = Cursor % 8, Rank = Cursor / 8;
	switch (Input)
	{
	case EMenuInput::Up: Point(FMath::Min(Rank + 1, 7) * 8 + File); break;
	case EMenuInput::Down: Point(FMath::Max(Rank - 1, 0) * 8 + File); break;
	case EMenuInput::Left: Point(Rank * 8 + FMath::Max(File - 1, 0)); break;
	case EMenuInput::Right: Point(Rank * 8 + FMath::Min(File + 1, 7)); break;
	case EMenuInput::Choose: Choose(); break;
	case EMenuInput::Back:
		if (Chosen != INDEX_NONE)
		{
			Drop();
			Chosen = INDEX_NONE;
			ShowMarks();
		}
		else
		{
			Leave();
		}
		break;
	default: break;
	}
}

void AChessTable::Point(int32 Square)
{
	if (Square >= 0 && Square < 64 && Square != Cursor)
	{
		Cursor = Square;
		ShowMarks();
	}
}

void AChessTable::Choose()
{
	if (Game.GetResult() != EResult::Ongoing)
	{
		NewGame();
		return;
	}
	if (!IsCatsTurn())
	{
		return;
	}
	if (TryMove(Cursor))
	{
		return;
	}
	Chosen = Game.GetBoard().ColorAt(Cursor) == White && Chosen != Cursor ? Cursor : INDEX_NONE;
	ShowMarks();
}

bool AChessTable::TryMove(int32 To)
{
	if (Chosen == INDEX_NONE)
	{
		return false;
	}
	for (const FMove Move : Game.GetBoard().LegalMoves())
	{
		// A pawn that gets to the end becomes a queen.
		if (Move.From() == Chosen && Move.To() == To && (!Move.Promotion() || Move.Promotion() == Queen))
		{
			Chosen = INDEX_NONE;
			bCarrying = false;
			PlayMove(Move);
			return true;
		}
	}
	return false;
}

void AChessTable::Press()
{
	if (Game.GetResult() != EResult::Ongoing)
	{
		NewGame();
		return;
	}
	if (!IsCatsTurn() || TryMove(Cursor))
	{
		return;
	}
	if (Game.GetBoard().ColorAt(Cursor) != White)
	{
		Chosen = INDEX_NONE;
		ShowMarks();
		return;
	}
	bWasChosen = Chosen == Cursor;
	Chosen = Cursor;
	bCarrying = true;
	CarriedAt = GetSquarePlace(Cursor);
	ShowPieces();
	ShowMarks();
}

void AChessTable::Drag(const FVector& Place)
{
	if (bCarrying)
	{
		CarriedAt = Place;
		ShowPieces();
	}
}

void AChessTable::Release()
{
	if (!bCarrying)
	{
		return;
	}
	const bool bAway = Cursor != Chosen;
	if (bAway && TryMove(Cursor))
	{
		return;
	}
	if (bAway || bWasChosen)
	{
		Chosen = INDEX_NONE;
	}
	Drop();
	ShowMarks();
}

void AChessTable::Drop()
{
	if (bCarrying)
	{
		bCarrying = false;
		ShowPieces();
	}
}

void AChessTable::NewGame()
{
	StopThinking();
	Game.Reset();
	Moves.Reset();
	Chosen = INDEX_NONE;
	bCarrying = false;
	Remember();
	ShowPieces();
	ShowMarks();
}

void AChessTable::PlayMove(FMove Move)
{
	const bool bCats = Game.GetBoard().GetSide() == White;
	if (!Game.Play(Move))
	{
		return;
	}
	Moves.Add(UTF8_TO_TCHAR(FBoard::ToText(Move).c_str()));
	Remember();
	ShowPieces();
	ShowMarks();
	if (bCats && Game.GetResult() == EResult::WhiteWins)
	{
		if (UGameInstance* Instance = GetGameInstance())
		{
			FLimanGameEvent Event;
			Event.Tag = LimanTags::World_Event_Chess_Won;
			Event.Instigator = Player.Get();
			Event.Target = this;
			Event.Location = GetActorLocation();
			Event.Magnitude = 1.f;
			Instance->GetSubsystem<UGameEventSubsystem>()->Broadcast(Event);
		}
	}
}

void AChessTable::StartThinking()
{
	Stop = std::make_shared<std::atomic<bool>>(false);
	Waited = 0.f;
	Found = 0;
	Pending = Async(EAsyncExecution::Thread, [Board = Game.GetBoard(), Earlier = Game.GetEarlier(), Flag = Stop, Nodes = ThinkNodes, Seconds = ThinkSeconds]
	{
		const TUniquePtr<FSearcher> Mind = MakeUnique<FSearcher>(GetTrainedNet(), 17);
		FSearchLimits Limits;
		Limits.Nodes = Nodes;
		Limits.Seconds = Seconds;
		Limits.Stop = Flag.get();
		return Mind->Search(Board, Earlier, Limits).Best.Bits;
	});
}

void AChessTable::StopThinking()
{
	if (Pending.IsValid())
	{
		Stop->store(true);
		Pending.Wait();
		Pending = TFuture<uint16>();
	}
	Found = 0;
	Reaching = 0.f;
	if (Opponent)
	{
		Opponent->HoldOut = 0.f;
	}
}

void AChessTable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Opponent)
	{
		// He watches the board while there is a game, and the cat's pointing while it is its turn.
		Opponent->Watching = IsPlaying() ? TOptional<FVector>(GetSquarePlace(Cursor)) : TOptional<FVector>();
	}
	// He only thinks while there is someone to play with.
	if (!IsPlaying() || Game.GetResult() != EResult::Ongoing || Game.GetBoard().GetSide() != Black)
	{
		return;
	}
	if (!Pending.IsValid() && !Found)
	{
		StartThinking();
	}
	Waited += DeltaSeconds;
	if (Pending.IsValid() && Pending.IsReady() && Waited >= ShortestThought)
	{
		Found = Pending.Get();
		Pending = TFuture<uint16>();
		Reaching = 0.f;
	}
	if (!Found)
	{
		return;
	}
	FMove Move;
	Move.Bits = Found;
	Reaching += DeltaSeconds;
	if (Opponent)
	{
		Opponent->HoldOut = 1.f;
		Opponent->HeldAt = GetSquarePlace(Reaching < LimanChessTable::ReachSeconds ? Move.From() : Move.To()) + FVector(0.f, 0.f, 9.f);
		Opponent->Watching = Opponent->HeldAt;
	}
	if (Reaching >= 2.f * LimanChessTable::ReachSeconds || !Opponent)
	{
		Found = 0;
		if (Opponent)
		{
			Opponent->HoldOut = 0.f;
		}
		PlayMove(Move);
	}
}

void AChessTable::ShowPieces()
{
	for (UInstancedStaticMeshComponent* Kind : Pieces)
	{
		Kind->ClearInstances();
	}
	if (Pieces.Num() != 12)
	{
		return;
	}
	for (int32 Square = 0; Square < 64; ++Square)
	{
		const int Type = Game.GetBoard().PieceAt(Square);
		if (Type == NoPiece)
		{
			continue;
		}
		const int Color = Game.GetBoard().ColorAt(Square);
		const bool bHeld = bCarrying && Square == Chosen;
		const FVector At = GetActorTransform().InverseTransformPosition(bHeld ? CarriedAt + FVector(0.f, 0.f, LimanChessTable::Lifted) : GetSquarePlace(Square));
		// Knights and bishops stand sideways: that is how the cat sees a horse's head and the slash in a hat.
		const float Turn = Type == Knight || Type == Bishop ? 90.f : 0.f;
		Pieces[Color * 6 + Type]->AddInstance(FTransform(FRotator(0.f, (Color == White ? 1.f : -1.f) * Turn + (Color == White || Turn ? 0.f : 180.f), 0.f), At));
	}
}

void AChessTable::ShowMarks()
{
	if (!Targets)
	{
		return;
	}
	const auto Place = [this](UStaticMeshComponent& Mark, int32 Square, float Lift)
	{
		Mark.SetVisibility(IsPlaying() && Square != INDEX_NONE);
		if (Square != INDEX_NONE)
		{
			Mark.SetWorldLocationAndRotation(GetSquarePlace(Square) + FVector(0.f, 0.f, Lift), GetActorRotation());
		}
	};
	Place(*CursorMark, Cursor, 0.2f);
	Place(*ChosenMark, Chosen, 0.1f);
	Targets->ClearInstances();
	if (IsPlaying() && Chosen != INDEX_NONE)
	{
		for (const FMove Move : Game.GetBoard().LegalMoves())
		{
			if (Move.From() == Chosen)
			{
				const FVector At = GetActorTransform().InverseTransformPosition(GetSquarePlace(Move.To()));
				Targets->AddInstance(FTransform(FRotator::ZeroRotator, At, FVector(0.6f, 0.6f, 1.f)));
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
