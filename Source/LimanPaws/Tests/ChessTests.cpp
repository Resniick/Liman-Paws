#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Chess/ChessNet.h"
#include "Camera/CameraComponent.h"
#include "Chess/ChessTable.h"
#include "Core/LimanSaveGame.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "NPC/HumanCharacter.h"
#include "UI/HudView.h"
#include "Interaction/InteractionComponent.h"

using namespace LimanChess;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChessRulesTest, "LimanPaws.Chess.Rules.CountsEveryMoveRight", LimanTestFlags)

bool FChessRulesTest::RunTest(const FString&)
{
	// Known counts of positions, which cover castling, taking in passing, promotion and checks.
	struct FCase { const char* Fen; int Depth; uint64 Count; };
	for (const FCase& Case : {
		FCase{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 4, 197281 },
		FCase{ "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862 },
		FCase{ "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 4, 43238 },
		FCase{ "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 3, 9467 } })
	{
		FBoard Board;
		TestTrue(TEXT("The position is read"), Board.SetFen(Case.Fen));
		TestEqual(FString(Case.Fen), static_cast<int64>(Board.Perft(Case.Depth)), static_cast<int64>(Case.Count));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChessEndTest, "LimanPaws.Chess.Rules.KnowsWhenItIsOver", LimanTestFlags)

bool FChessEndTest::RunTest(const FString&)
{
	FGame Game;
	for (const char* Move : { "f2f3", "e7e5", "g2g4", "d8h4" })
	{
		TestTrue(TEXT("A legal move"), Game.Play(Game.GetBoard().Parse(Move)));
	}
	TestTrue(TEXT("Black has mated"), Game.GetResult() == EResult::BlackWins);
	TestFalse(TEXT("No move after that"), Game.Play(FMove(8, 16)));

	Game.Reset();
	for (int32 Round = 0; Round < 2; ++Round)
	{
		for (const char* Move : { "g1f3", "g8f6", "f3g1", "f6g8" })
		{
			Game.Play(Game.GetBoard().Parse(Move));
		}
	}
	TestTrue(TEXT("The same position three times is a draw"), Game.GetResult() == EResult::Repetition);

	FBoard Stuck;
	Stuck.SetFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
	Game.Reset(Stuck);
	TestTrue(TEXT("Nowhere to go and not in check"), Game.GetResult() == EResult::Stalemate);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChessThinkTest, "LimanPaws.Chess.Opponent.SeesAMateAndTakesWhatIsFree", LimanTestFlags)

bool FChessThinkTest::RunTest(const FString&)
{
	const TUniquePtr<FSearcher> Mind = MakeUnique<FSearcher>(GetTrainedNet(), 16);
	FSearchLimits Limits;
	Limits.Nodes = 60000;
	FBoard Board;

	Board.SetFen("6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1");
	TestEqual(TEXT("Mate on the back rank"), FString(UTF8_TO_TCHAR(FBoard::ToText(Mind->Search(Board, {}, Limits).Best).c_str())), FString(TEXT("d1d8")));

	Mind->Clear();
	Board.SetFen("rnb1kbnr/pppp1ppp/8/4p3/4P2q/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 1");
	TestEqual(TEXT("A queen for the taking"), FString(UTF8_TO_TCHAR(FBoard::ToText(Mind->Search(Board, {}, Limits).Best).c_str())), FString(TEXT("f3h4")));

	Mind->Clear();
	Board.SetStart();
	TestTrue(TEXT("Some move from the start"), Board.LegalMoves().Contains(Mind->Search(Board, {}, Limits).Best));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChessTableTest, "LimanPaws.Chess.Table.TheCatPlaysAndGetsAnAnswer", LimanTestFlags)

bool FChessTableTest::RunTest(const FString&)
{
	FCatGame Game;
	AChessTable* Table = Game.Spawn<AChessTable>(FVector(200.f, 0.f, 0.f));
	Table->ShortestThought = 0.f;
	Table->ThinkNodes = 3000;
	Table->Sit(*Game.Cat);
	TestTrue(TEXT("The cat is on its chair"), Table->IsPlaying() && Game.Cat->IsSettled());
	TestTrue(TEXT("facing the board"), Game.Cat->GetActorLocation().X < Table->GetActorLocation().X);

	Table->Point(12); // e2
	Table->Choose();
	TestEqual(TEXT("A pawn picked up"), Table->GetChosen(), 12);
	Table->Point(28); // e4
	Table->Choose();
	TestEqual(TEXT("and put down"), static_cast<int32>(Table->GetGame().GetBoard().ColorAt(28)), static_cast<int32>(White));
	TestEqual(TEXT("It is remembered"), Game.Get<ULimanSaveSubsystem>().Get().ChessMoves.Num(), 1);

	// Thinking goes on beside the game, so this waits for it in real time.
	for (int32 Frame = 0; Frame < 600 && Table->GetGame().GetPlies() < 2; ++Frame)
	{
		Game.Run(1.f / 60.f);
		FPlatformProcess::Sleep(0.005f);
	}
	TestEqual(TEXT("The old man has answered"), Table->GetGame().GetPlies(), 2);

	Table->Leave();
	TestFalse(TEXT("The cat is up again"), Game.Cat->IsSettled());
	TestEqual(TEXT("and the game is still there"), Table->GetGame().GetPlies(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChessButtonTest, "LimanPaws.Chess.Table.TheButtonSeatsTheCat", LimanTestFlags)

bool FChessButtonTest::RunTest(const FString&)
{
	FCatGame Game;
	AChessTable* Table = Game.Spawn<AChessTable>(FVector(60.f, 0.f, 0.f));
	Game.Run(0.3f);
	TestTrue(TEXT("The button is there"), Game.Cat->GetInteraction()->Interact());
	TestTrue(TEXT("and seats the cat"), Table->IsPlaying());
	return true;
}

/** The editor forgives a material that is not marked for copies. The game draws its own dull gray one instead. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChessPaintTest, "LimanPaws.Chess.Table.TheGameCanPaintTheMen", LimanTestFlags)

bool FChessPaintTest::RunTest(const FString&)
{
	for (const TCHAR* Name : { TEXT("ChessPawn"), TEXT("ChessKnight"), TEXT("ChessBishop"), TEXT("ChessRook"), TEXT("ChessQueen"), TEXT("ChessKing"), TEXT("BoardMark") })
	{
		const UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Town/SM_%s.SM_%s"), Name, Name));
		UTEST_NOT_NULL(Name, Mesh);
		for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
		{
			const UMaterial* Base = Slot.MaterialInterface->GetMaterial();
			TestTrue(FString::Printf(TEXT("%s: %s may be drawn in copies"), Name, *Base->GetName()), Base->bUsedWithInstancedStaticMeshes != 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChessQuietTest, "LimanPaws.Chess.Table.NothingElseIsOfferedWhilePlaying", LimanTestFlags)

bool FChessQuietTest::RunTest(const FString&)
{
	FCatGame Game;
	AChessTable* Table = Game.Spawn<AChessTable>(FVector(200.f, 0.f, 0.f));
	Table->Sit(*Game.Cat);
	Game.Spawn<AHumanCharacter>(Game.Cat->GetActorLocation() + FVector(150.f, 0.f, 40.f));
	Game.Run(0.5f);
	const FHudView View = ReadHud(*Game.Cat);
	TestTrue(FString::Printf(TEXT("No hint over the board (%s)"), *View.Hint.ToString()), View.Hint.IsEmpty() && !View.Person.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChessViewTest, "LimanPaws.Chess.Table.TheWholeBoardIsInView", LimanTestFlags)

bool FChessViewTest::RunTest(const FString&)
{
	FCatGame Game;
	const AChessTable* Table = Game.Spawn<AChessTable>(FVector(200.f, 0.f, 0.f));
	const UCameraComponent* View = Table->FindComponentByClass<UCameraComponent>();
	const float Half = FMath::Tan(FMath::DegreesToRadians(View->FieldOfView / 2.f));
	const FTransform Camera = View->GetComponentTransform();
	for (const float X : { -24.f, 24.f })
	{
		for (const float Y : { -24.f, 24.f })
		{
			for (const float Up : { 0.f, 12.f }) // the squares, and the heads of what stands on them
			{
				const FVector Point = Table->GetActorTransform().TransformPosition(FVector(X, Y, AChessTable::BoardTop + Up));
				const FVector Seen = Camera.InverseTransformPositionNoScale(Point);
				const double Right = Seen.Y / Seen.X / Half, High = Seen.Z / Seen.X / (Half * 9.0 / 16.0);
				// The top of the screen is taken by what says whose turn it is.
				TestTrue(FString::Printf(TEXT("On a wide screen, %.0f %.0f %.0f is at %.2f across, %.2f up"), X, Y, Up, Right, High), FMath::Abs(Right) < 0.92 && High > -0.92 && High < 0.76);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChessDragTest, "LimanPaws.Chess.Table.PiecesCanBeDragged", LimanTestFlags)

bool FChessDragTest::RunTest(const FString&)
{
	FCatGame Game;
	AChessTable* Table = Game.Spawn<AChessTable>(FVector(200.f, 0.f, 0.f));
	Table->Sit(*Game.Cat);
	const auto Over = [Table](int32 Square) { Table->Drag(Table->GetSquarePlace(Square)); Table->Point(Square); };

	Table->Point(12);
	Table->Press();
	Over(36); // e5 is too far
	TestTrue(TEXT("The pawn is in the air"), Table->IsCarrying());
	Table->Release();
	TestEqual(TEXT("Let go where it cannot go, it goes back"), Table->GetGame().GetPlies(), 0);
	TestEqual(TEXT("and nothing stays chosen"), Table->GetChosen(), static_cast<int32>(INDEX_NONE));

	Table->Point(12);
	Table->Press();
	Table->Release();
	TestEqual(TEXT("A click picks a piece up"), Table->GetChosen(), 12);
	Table->Press();
	Table->Release();
	TestEqual(TEXT("and another puts it down again"), Table->GetChosen(), static_cast<int32>(INDEX_NONE));

	Table->Point(48); // his pawn
	Table->Press();
	TestFalse(TEXT("His pieces stay where they are"), Table->IsCarrying());
	Table->Release();

	Table->Point(12);
	Table->Press();
	Over(28);
	Table->Release();
	TestEqual(TEXT("Dragged to e4, it is a move"), Table->GetGame().GetPlies(), 1);
	TestFalse(TEXT("and the hand is empty"), Table->IsCarrying());
	return true;
}

#endif
