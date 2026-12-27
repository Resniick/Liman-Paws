#pragma once

#include "Async/Future.h"
#include "Chess/ChessBoard.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "UI/LimanMenu.h"
#include <atomic>
#include <memory>
#include "ChessTable.generated.h"

class ACatCharacter;
class AHumanCharacter;
class UCameraComponent;
class UInstancedStaticMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * A chess table with an old man at it. The cat takes the other chair and plays white. The board on the table is the board
 * one plays on: marks on its squares show where the cat is pointing and where a piece may go.
 */
UCLASS()
class LIMANPAWS_API AChessTable : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AChessTable();

	/** Pawn, knight, bishop, rook, queen, king. */
	UPROPERTY(EditAnywhere, Category = "Chess")
	TArray<TObjectPtr<UStaticMesh>> PieceMeshes;

	/** A ring that fits a square. */
	UPROPERTY(EditAnywhere, Category = "Chess")
	TObjectPtr<UStaticMesh> MarkMesh;

	/** Who sits on the other side. May be nobody. */
	UPROPERTY(EditInstanceOnly, Category = "Chess")
	TObjectPtr<AHumanCharacter> Opponent;

	/** How far the opponent looks ahead: positions per move, and at most so many seconds. */
	UPROPERTY(EditAnywhere, Category = "Chess")
	int32 ThinkNodes = 60000;

	UPROPERTY(EditAnywhere, Category = "Chess")
	float ThinkSeconds = 3.f;

	/** How long he waits before moving at least, so that he is seen to think. */
	UPROPERTY(EditAnywhere, Category = "Chess")
	float ShortestThought = 1.2f;

	/** Squares are 0 (a1) to 63 (h8). These are the board as laid in Tools/blender/town_more.py. */
	static constexpr float SquareSize = 6.f;  // cm
	static constexpr float BoardTop = 73.2f;  // cm above the foot of the table

	FVector GetSquarePlace(int32 Square) const; // in the world, on top of the board

	bool IsPlaying() const { return Player.IsValid(); }
	bool IsThinking() const { return Pending.IsValid(); }
	const LimanChess::FGame& GetGame() const { return Game; }
	int32 GetCursor() const { return Cursor; }
	int32 GetChosen() const { return Chosen; }

	/** What the screen says. */
	FText GetStatus() const;

	/** The cat sits down, or gets up again. The board stays as it is. */
	void Sit(ACatCharacter& Cat);
	void Leave();

	/** Moving about the board, choosing, and leaving. */
	void Handle(EMenuInput Input);

	/** Points at a square, and with Choose picks up or puts down. */
	void Point(int32 Square);
	void Choose();

	/** The mouse button goes down and comes up on the square pointed at. A piece can be clicked, or held and dragged. */
	void Press();
	void Release();

	/** Where the mouse is over the board, in the world: a held piece goes there. */
	void Drag(const FVector& Place);

	bool IsCarrying() const { return bCarrying; }

	/** Sets the pieces up again. */
	void NewGame();

	/** The square a ray hits, or -1. */
	int32 SquareHit(const FVector& From, const FVector& Way) const;

	virtual bool CanInteract(const AActor* By) const override;
	virtual FText GetPrompt() const override;
	virtual void Interact(AActor* By) override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	bool IsCatsTurn() const;
	bool TryMove(int32 To); // the chosen piece, if it may
	void Drop();            // whatever is held goes back down
	void PlayMove(LimanChess::FMove Move);
	void StartThinking();
	void StopThinking();
	void ShowPieces();
	void ShowMarks();
	void Remember() const;
	void Recall();

	UPROPERTY(VisibleAnywhere, Category = "Chess")
	TObjectPtr<UStaticMeshComponent> Table;

	UPROPERTY(VisibleAnywhere, Category = "Chess")
	TObjectPtr<UCameraComponent> View;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Pieces; // white pawn to king, then black

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CursorMark;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ChosenMark;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Targets;

	LimanChess::FGame Game;
	TArray<FString> Moves; // since the start, as written in the save
	int32 Cursor = 12;     // e2
	int32 Chosen = INDEX_NONE;
	bool bCarrying = false;
	bool bWasChosen = false; // already, when the button went down
	FVector CarriedAt = FVector::ZeroVector;

	TWeakObjectPtr<ACatCharacter> Player;

	TFuture<uint16> Pending; // the move being thought about
	std::shared_ptr<std::atomic<bool>> Stop;
	float Waited = 0.f;  // seconds
	float Reaching = 0.f; // seconds into the move of his hand, or 0
	uint16 Found = 0;
	FDelegateHandle SaveHandle;
};
