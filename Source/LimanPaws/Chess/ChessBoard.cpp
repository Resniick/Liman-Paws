#include "Chess/ChessBoard.h"

#include <bit>
#include <cstring>
#include <sstream>

namespace LimanChess
{
	namespace
	{
		constexpr uint64_t Bit(int Square) { return uint64_t(1) << Square; }
		int Lowest(uint64_t Bits) { return std::countr_zero(Bits); }
		int Highest(uint64_t Bits) { return 63 - std::countl_zero(Bits); }

		/** Where pieces reach on an empty board, and the numbers that make up a position's key. Made once. */
		struct FTables
		{
			uint64_t KnightSteps[64] = {};
			uint64_t KingSteps[64] = {};
			uint64_t PawnTakes[2][64] = {};
			uint64_t Rays[8][64] = {}; // N E NE NW go up the numbers, S W SE SW go down
			uint64_t PieceKeys[2][6][64];
			uint64_t CastlingKeys[16];
			uint64_t EnPassantKeys[8];
			uint64_t SideKey;
			int CastlingKept[64];

			FTables()
			{
				const int Directions[8][2] = { {0, 1}, {1, 0}, {1, 1}, {-1, 1}, {0, -1}, {-1, 0}, {1, -1}, {-1, -1} };
				const int Knights[8][2] = { {1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2} };
				for (int Square = 0; Square < 64; ++Square)
				{
					const int File = Square % 8, Rank = Square / 8;
					const auto Add = [File, Rank](uint64_t& To, int X, int Y)
					{
						if (File + X >= 0 && File + X < 8 && Rank + Y >= 0 && Rank + Y < 8)
						{
							To |= Bit((Rank + Y) * 8 + File + X);
						}
					};
					for (int i = 0; i < 8; ++i)
					{
						Add(KnightSteps[Square], Knights[i][0], Knights[i][1]);
						Add(KingSteps[Square], Directions[i][0], Directions[i][1]);
						for (int Far = 1; Far < 8; ++Far)
						{
							Add(Rays[i][Square], Directions[i][0] * Far, Directions[i][1] * Far);
						}
					}
					Add(PawnTakes[White][Square], -1, 1);
					Add(PawnTakes[White][Square], 1, 1);
					Add(PawnTakes[Black][Square], -1, -1);
					Add(PawnTakes[Black][Square], 1, -1);
					CastlingKept[Square] = 15;
				}
				CastlingKept[0] &= ~2;
				CastlingKept[4] &= ~3;
				CastlingKept[7] &= ~1;
				CastlingKept[56] &= ~8;
				CastlingKept[60] &= ~12;
				CastlingKept[63] &= ~4;

				uint64_t State = 0x9E3779B97F4A7C15ull;
				const auto Next = [&State]
				{
					State ^= State >> 12;
					State ^= State << 25;
					State ^= State >> 27;
					return State * 2685821657736338717ull;
				};
				for (auto& Color : PieceKeys) for (auto& Type : Color) for (uint64_t& Each : Type) Each = Next();
				for (uint64_t& Each : CastlingKeys) Each = Next();
				for (uint64_t& Each : EnPassantKeys) Each = Next();
				SideKey = Next();
			}

			uint64_t Slide(int Direction, int Square, uint64_t All) const
			{
				uint64_t Reach = Rays[Direction][Square];
				const uint64_t Blockers = Reach & All;
				if (Blockers)
				{
					Reach ^= Rays[Direction][Direction < 4 ? Lowest(Blockers) : Highest(Blockers)];
				}
				return Reach;
			}
			uint64_t Rook(int Square, uint64_t All) const { return Slide(0, Square, All) | Slide(1, Square, All) | Slide(4, Square, All) | Slide(5, Square, All); }
			uint64_t Bishop(int Square, uint64_t All) const { return Slide(2, Square, All) | Slide(3, Square, All) | Slide(6, Square, All) | Slide(7, Square, All); }
		};

		const FTables& Tables()
		{
			static const FTables Made;
			return Made;
		}

		const char* const Letters = "pnbrqk";
	}

	bool FMoveList::Contains(FMove Move) const
	{
		for (const FMove Each : *this)
		{
			if (Each == Move)
			{
				return true;
			}
		}
		return false;
	}

	void FBoard::SetStart()
	{
		SetFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
	}

	void FBoard::Put(int Square, int Color, int Type)
	{
		Pieces[Color][Type] |= Bit(Square);
		Occupied[Color] |= Bit(Square);
		Squares[Square] = uint8_t(Color * 8 + Type);
		Key ^= Tables().PieceKeys[Color][Type][Square];
	}

	void FBoard::Remove(int Square)
	{
		const int Color = Squares[Square] / 8, Type = Squares[Square] % 8;
		Pieces[Color][Type] &= ~Bit(Square);
		Occupied[Color] &= ~Bit(Square);
		Squares[Square] = Empty;
		Key ^= Tables().PieceKeys[Color][Type][Square];
	}

	bool FBoard::SetFen(const std::string& Fen)
	{
		std::memset(Pieces, 0, sizeof(Pieces));
		std::memset(Occupied, 0, sizeof(Occupied));
		std::memset(Squares, Empty, sizeof(Squares));
		Key = 0;
		Castling = 0;
		EnPassant = NoSquare;
		Halfmoves = 0;

		std::istringstream In(Fen);
		std::string Placed, ToMove, Rights, Passed;
		In >> Placed >> ToMove >> Rights >> Passed >> Halfmoves;

		int File = 0, Rank = 7;
		bool bGood = true;
		for (const char Letter : Placed)
		{
			if (Letter == '/')
			{
				File = 0;
				--Rank;
			}
			else if (Letter >= '1' && Letter <= '8')
			{
				File += Letter - '0';
			}
			else
			{
				const bool bWhite = Letter >= 'A' && Letter <= 'Z';
				const char* Found = std::strchr(Letters, bWhite ? Letter - 'A' + 'a' : Letter);
				if (!Found || !*Found || File > 7 || Rank < 0)
				{
					bGood = false;
					break;
				}
				Put(Rank * 8 + File++, bWhite ? White : Black, int(Found - Letters));
			}
		}
		bGood = bGood && std::popcount(Pieces[White][King]) == 1 && std::popcount(Pieces[Black][King]) == 1 && (ToMove == "w" || ToMove == "b");
		if (!bGood)
		{
			SetStart();
			return false;
		}
		Side = ToMove == "w" ? White : Black;
		for (const char Letter : Rights)
		{
			Castling |= Letter == 'K' ? 1 : Letter == 'Q' ? 2 : Letter == 'k' ? 4 : Letter == 'q' ? 8 : 0;
		}
		if (Passed.size() == 2 && Passed[0] >= 'a' && Passed[0] <= 'h')
		{
			EnPassant = (Passed[1] - '1') * 8 + Passed[0] - 'a';
			Key ^= Tables().EnPassantKeys[EnPassant % 8];
		}
		Key ^= Tables().CastlingKeys[Castling];
		if (Side == Black)
		{
			Key ^= Tables().SideKey;
		}
		return true;
	}

	std::string FBoard::GetFen() const
	{
		std::string Out;
		for (int Rank = 7; Rank >= 0; --Rank)
		{
			int Gap = 0;
			for (int File = 0; File < 8; ++File)
			{
				const int Square = Rank * 8 + File;
				if (Squares[Square] == Empty)
				{
					++Gap;
					continue;
				}
				if (Gap)
				{
					Out += char('0' + Gap);
					Gap = 0;
				}
				const char Letter = Letters[PieceAt(Square)];
				Out += ColorAt(Square) == White ? char(Letter - 'a' + 'A') : Letter;
			}
			if (Gap)
			{
				Out += char('0' + Gap);
			}
			if (Rank)
			{
				Out += '/';
			}
		}
		Out += Side == White ? " w " : " b ";
		for (int i = 0; i < 4; ++i)
		{
			if (Castling & (1 << i))
			{
				Out += "KQkq"[i];
			}
		}
		if (!Castling)
		{
			Out += '-';
		}
		Out += ' ';
		if (EnPassant == NoSquare)
		{
			Out += '-';
		}
		else
		{
			Out += char('a' + EnPassant % 8);
			Out += char('1' + EnPassant / 8);
		}
		return Out + ' ' + std::to_string(Halfmoves) + " 1";
	}

	int FBoard::KingSquare(int Color) const
	{
		return Lowest(Pieces[Color][King]);
	}

	bool FBoard::IsAttacked(int Square, int By) const
	{
		const FTables& T = Tables();
		const uint64_t All = GetAll();
		return (T.PawnTakes[By ^ 1][Square] & Pieces[By][Pawn]) || (T.KnightSteps[Square] & Pieces[By][Knight])
			|| (T.KingSteps[Square] & Pieces[By][King]) || (T.Bishop(Square, All) & (Pieces[By][Bishop] | Pieces[By][Queen]))
			|| (T.Rook(Square, All) & (Pieces[By][Rook] | Pieces[By][Queen]));
	}

	bool FBoard::IsBareDraw() const
	{
		for (int Color = 0; Color < 2; ++Color)
		{
			if (Pieces[Color][Pawn] || Pieces[Color][Rook] || Pieces[Color][Queen])
			{
				return false;
			}
		}
		return std::popcount(GetAll()) <= 3; // Two kings, and at most one knight or bishop.
	}

	void FBoard::AddMoves(FMoveList& Out, bool CapturesOnly) const
	{
		const FTables& T = Tables();
		const uint64_t All = GetAll(), Theirs = Occupied[Side ^ 1];
		const uint64_t Wanted = CapturesOnly ? Theirs : ~Occupied[Side];

		const int Up = Side == White ? 8 : -8;
		const int StartRank = Side == White ? 1 : 6, LastRank = Side == White ? 7 : 0;
		const auto AddPawn = [&Out, LastRank](int From, int To)
		{
			if (To / 8 == LastRank)
			{
				for (int Promotion = Queen; Promotion >= Knight; --Promotion)
				{
					Out.Add(FMove(From, To, Promotion));
				}
			}
			else
			{
				Out.Add(FMove(From, To));
			}
		};
		for (uint64_t Left = Pieces[Side][Pawn]; Left; Left &= Left - 1)
		{
			const int From = Lowest(Left);
			const uint64_t Takes = T.PawnTakes[Side][From] & (Theirs | (EnPassant != NoSquare ? Bit(EnPassant) : 0));
			for (uint64_t To = Takes; To; To &= To - 1)
			{
				AddPawn(From, Lowest(To));
			}
			const int Ahead = From + Up;
			if (!(All & Bit(Ahead)) && (!CapturesOnly || Ahead / 8 == LastRank))
			{
				AddPawn(From, Ahead);
				if (From / 8 == StartRank && !(All & Bit(Ahead + Up)))
				{
					Out.Add(FMove(From, Ahead + Up));
				}
			}
		}

		for (int Type = Knight; Type <= King; ++Type)
		{
			for (uint64_t Left = Pieces[Side][Type]; Left; Left &= Left - 1)
			{
				const int From = Lowest(Left);
				const uint64_t Reach = Type == Knight ? T.KnightSteps[From] : Type == King ? T.KingSteps[From]
					: Type == Bishop ? T.Bishop(From, All) : Type == Rook ? T.Rook(From, All) : T.Bishop(From, All) | T.Rook(From, All);
				for (uint64_t To = Reach & Wanted; To; To &= To - 1)
				{
					Out.Add(FMove(From, Lowest(To)));
				}
			}
		}

		if (CapturesOnly)
		{
			return;
		}
		const int Home = Side == White ? 0 : 56, Them = Side ^ 1;
		const int Rights = Castling >> (Side * 2);
		if ((Rights & 1) && !(All & (Bit(Home + 5) | Bit(Home + 6))) && (Pieces[Side][Rook] & Bit(Home + 7))
			&& !IsAttacked(Home + 4, Them) && !IsAttacked(Home + 5, Them))
		{
			Out.Add(FMove(Home + 4, Home + 6));
		}
		if ((Rights & 2) && !(All & (Bit(Home + 1) | Bit(Home + 2) | Bit(Home + 3))) && (Pieces[Side][Rook] & Bit(Home))
			&& !IsAttacked(Home + 4, Them) && !IsAttacked(Home + 3, Them))
		{
			Out.Add(FMove(Home + 4, Home + 2));
		}
	}

	FMoveList FBoard::LegalMoves() const
	{
		FMoveList All, Legal;
		AddMoves(All);
		for (const FMove Move : All)
		{
			FBoard Next = *this;
			if (Next.Make(Move))
			{
				Legal.Add(Move);
			}
		}
		return Legal;
	}

	bool FBoard::Make(FMove Move)
	{
		const FTables& T = Tables();
		const int From = Move.From(), To = Move.To(), Type = PieceAt(From), Color = Side;
		const bool bTakes = Squares[To] != Empty;
		const int Passing = EnPassant;

		if (EnPassant != NoSquare)
		{
			Key ^= T.EnPassantKeys[EnPassant % 8];
			EnPassant = NoSquare;
		}
		Halfmoves = (Type == Pawn || bTakes) ? 0 : Halfmoves + 1;
		if (bTakes)
		{
			Remove(To);
		}
		Remove(From);
		Put(To, Color, Move.Promotion() ? Move.Promotion() : Type);

		if (Type == Pawn)
		{
			if (To == Passing)
			{
				Remove(To + (Color == White ? -8 : 8));
			}
			else if (To - From == 16 || From - To == 16)
			{
				// Only remembered when it can be taken that way, or the same position would look different.
				const int Behind = (From + To) / 2;
				if (T.PawnTakes[Color][Behind] & Pieces[Color ^ 1][Pawn])
				{
					EnPassant = Behind;
					Key ^= T.EnPassantKeys[Behind % 8];
				}
			}
		}
		else if (Type == King && (To - From == 2 || From - To == 2))
		{
			const int RookFrom = To > From ? From + 3 : From - 4;
			Remove(RookFrom);
			Put((From + To) / 2, Color, Rook);
		}

		Key ^= T.CastlingKeys[Castling];
		Castling &= T.CastlingKept[From] & T.CastlingKept[To];
		Key ^= T.CastlingKeys[Castling] ^ T.SideKey;
		Side ^= 1;
		return !IsAttacked(KingSquare(Color), Side);
	}

	void FBoard::MakeNull()
	{
		if (EnPassant != NoSquare)
		{
			Key ^= Tables().EnPassantKeys[EnPassant % 8];
			EnPassant = NoSquare;
		}
		Key ^= Tables().SideKey;
		Side ^= 1;
		Halfmoves = 0; // Nothing before this counts as a repetition.
	}

	std::string FBoard::ToText(FMove Move)
	{
		std::string Out;
		for (const int Square : { Move.From(), Move.To() })
		{
			Out += char('a' + Square % 8);
			Out += char('1' + Square / 8);
		}
		if (Move.Promotion())
		{
			Out += Letters[Move.Promotion()];
		}
		return Out;
	}

	FMove FBoard::Parse(const std::string& Text) const
	{
		for (const FMove Move : LegalMoves())
		{
			if (ToText(Move) == Text)
			{
				return Move;
			}
		}
		return FMove();
	}

	uint64_t FBoard::Perft(int Depth) const
	{
		if (Depth == 0)
		{
			return 1;
		}
		FMoveList List;
		AddMoves(List);
		uint64_t Sum = 0;
		for (const FMove Move : List)
		{
			FBoard Next = *this;
			if (Next.Make(Move))
			{
				Sum += Next.Perft(Depth - 1);
			}
		}
		return Sum;
	}

	void FGame::Reset(const FBoard& From)
	{
		Board = From;
		Earlier.clear();
	}

	bool FGame::Play(FMove Move)
	{
		if (!Board.LegalMoves().Contains(Move))
		{
			return false;
		}
		Earlier.push_back(Board.GetKey());
		Board.Make(Move);
		return true;
	}

	EResult FGame::GetResult() const
	{
		if (Board.LegalMoves().Count == 0)
		{
			return !Board.InCheck() ? EResult::Stalemate : Board.GetSide() == White ? EResult::BlackWins : EResult::WhiteWins;
		}
		if (Board.GetHalfmoves() >= 100)
		{
			return EResult::FiftyMoves;
		}
		if (Board.IsBareDraw())
		{
			return EResult::BareKings;
		}
		int Times = 1;
		for (const uint64_t Before : Earlier)
		{
			Times += Before == Board.GetKey();
		}
		return Times >= 3 ? EResult::Repetition : EResult::Ongoing;
	}
}
