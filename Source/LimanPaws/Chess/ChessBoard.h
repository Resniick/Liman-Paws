#pragma once

// The rules of chess. Plain C++ without Unreal, so that Tools/chess can train the opponent with the same code.

#include <cstdint>
#include <string>
#include <vector>

namespace LimanChess
{
	enum EColor : int { White = 0, Black = 1 };
	enum EPieceType : int { Pawn = 0, Knight = 1, Bishop = 2, Rook = 3, Queen = 4, King = 5, NoPiece = 6 };

	/** A square is 0 to 63: a1, b1, ... h8. */
	constexpr int NoSquare = -1;

	struct FMove
	{
		uint16_t Bits = 0; // from 6, to 6, promotion 3

		FMove() = default;
		FMove(int From, int To, int Promotion = 0) : Bits(uint16_t(From | (To << 6) | (Promotion << 12))) {}

		int From() const { return Bits & 63; }
		int To() const { return (Bits >> 6) & 63; }
		/** Knight to Queen, or 0. */
		int Promotion() const { return Bits >> 12; }
		bool IsNone() const { return Bits == 0; }
		bool operator==(const FMove& Other) const { return Bits == Other.Bits; }
		bool operator!=(const FMove& Other) const { return Bits != Other.Bits; }
	};

	struct FMoveList
	{
		FMove Moves[256];
		int Count = 0;

		void Add(FMove Move) { Moves[Count++] = Move; }
		const FMove* begin() const { return Moves; }
		const FMove* end() const { return Moves + Count; }
		bool Contains(FMove Move) const;
	};

	/** Where every piece stands, and what else the rules remember. Copied to take a move back. */
	class FBoard
	{
	public:
		FBoard() { SetStart(); }

		void SetStart();
		/** Returns false, and leaves the board at the start, if the text is not a position. */
		bool SetFen(const std::string& Fen);
		std::string GetFen() const;

		int GetSide() const { return Side; }
		/** The piece on a square, or NoPiece; and whose it is. */
		int PieceAt(int Square) const { return Squares[Square] == Empty ? int(NoPiece) : Squares[Square] % 8; }
		int ColorAt(int Square) const { return Squares[Square] == Empty ? -1 : Squares[Square] / 8; }
		uint64_t GetPieces(int Color, int Type) const { return Pieces[Color][Type]; }
		uint64_t GetAll() const { return Occupied[0] | Occupied[1]; }
		int GetHalfmoves() const { return Halfmoves; }
		/** The same for positions that the rules call the same. */
		uint64_t GetKey() const { return Key; }

		bool IsCapture(FMove Move) const { return Squares[Move.To()] != Empty || (Move.To() == EnPassant && PieceAt(Move.From()) == Pawn); }
		bool InCheck() const { return IsAttacked(KingSquare(Side), Side ^ 1); }
		bool IsAttacked(int Square, int By) const;
		/** Whether neither side has enough left to mate with. */
		bool IsBareDraw() const;

		/** Moves that may still leave the own king in check. CapturesOnly also gives promotions. */
		void AddMoves(FMoveList& Out, bool CapturesOnly = false) const;
		/** Every move allowed by the rules. */
		FMoveList LegalMoves() const;

		/** Makes a move from AddMoves. Returns false if it leaves the own king in check; the board is then spoiled. */
		bool Make(FMove Move);
		/** Passes, for the search. Not when in check. */
		void MakeNull();

		/** "e2e4", "e7e8q". */
		static std::string ToText(FMove Move);
		/** The legal move written like that, or none. */
		FMove Parse(const std::string& Text) const;

		/** How many positions can be reached in so many moves. For testing the rules. */
		uint64_t Perft(int Depth) const;

	private:
		static constexpr int Empty = 15;

		int KingSquare(int Color) const;
		void Put(int Square, int Color, int Type);
		void Remove(int Square);

		uint64_t Pieces[2][6];
		uint64_t Occupied[2];
		uint8_t Squares[64];
		int Side = White;
		int Castling = 0; // 1 white short, 2 white long, 4 black short, 8 black long
		int EnPassant = NoSquare;
		int Halfmoves = 0;
		uint64_t Key = 0;
	};

	enum class EResult : uint8_t { Ongoing, WhiteWins, BlackWins, Stalemate, Repetition, FiftyMoves, BareKings };

	/** A game from the start: the board, and what has to be remembered to know when it is over. */
	class FGame
	{
	public:
		const FBoard& GetBoard() const { return Board; }
		const std::vector<uint64_t>& GetEarlier() const { return Earlier; }
		void Reset(const FBoard& From = FBoard());
		/** Returns false if the rules do not allow it. */
		bool Play(FMove Move);
		EResult GetResult() const;
		int GetPlies() const { return int(Earlier.size()); }

	private:
		FBoard Board;
		std::vector<uint64_t> Earlier; // keys of the positions before this one
	};
}
