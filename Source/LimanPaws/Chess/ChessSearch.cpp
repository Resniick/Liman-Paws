#include "Chess/ChessSearch.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstring>

namespace LimanChess
{
	namespace
	{
		constexpr int Worth[7] = { 100, 320, 330, 500, 900, 0, 0 };
		enum EBound : uint8_t { AtLeast = 1, AtMost = 2, Exact = 3 };

		double Now()
		{
			return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}
	}

	int FNet::Judge(const FBoard& Board) const
	{
		float Sum[2][Hidden];
		std::memcpy(Sum[0], InBias, sizeof(InBias));
		std::memcpy(Sum[1], InBias, sizeof(InBias));
		for (int Color = 0; Color < 2; ++Color)
		{
			for (int Type = 0; Type < 6; ++Type)
			{
				for (uint64_t Left = Board.GetPieces(Color, Type); Left; Left &= Left - 1)
				{
					const int Square = std::countr_zero(Left);
					for (int Perspective = 0; Perspective < 2; ++Perspective)
					{
						const float* Weights = InWeights[Feature(Perspective, Color, Type, Square)];
						for (int i = 0; i < Hidden; ++i)
						{
							Sum[Perspective][i] += Weights[i];
						}
					}
				}
			}
		}
		float Out = OutBias;
		for (int Half = 0; Half < 2; ++Half)
		{
			const float* Seen = Sum[Board.GetSide() ^ Half];
			for (int i = 0; i < Hidden; ++i)
			{
				Out += std::clamp(Seen[i], 0.f, 1.f) * OutWeights[Half * Hidden + i];
			}
		}
		return std::clamp(JudgeByHand(Board) + int(Out * 400.f), -MateFound + 1, MateFound - 1);
	}

	int JudgeByHand(const FBoard& Board)
	{
		int Score[2] = { 0, 0 };
		const bool bEndgame = !Board.GetPieces(White, Queen) && !Board.GetPieces(Black, Queen);
		for (int Color = 0; Color < 2; ++Color)
		{
			for (int Type = 0; Type < 6; ++Type)
			{
				for (uint64_t Left = Board.GetPieces(Color, Type); Left; Left &= Left - 1)
				{
					const int Square = std::countr_zero(Left);
					const int File = Square % 8, Rank = Color == White ? Square / 8 : 7 - Square / 8;
					const int Middle = std::min(File, 7 - File) + std::min(Rank, 7 - Rank); // 0 in a corner, 6 in the middle
					int Place = 0;
					switch (Type)
					{
					case Pawn: Place = (Rank - 1) * (Rank - 1) * 3 + ((File == 3 || File == 4) && Rank >= 3 ? 14 : 0); break;
					case Knight: Place = Middle * 9 - 27; break;
					case Bishop: Place = Middle * 5 - 15 - (Rank == 0 ? 10 : 0); break;
					case Rook: Place = (Rank == 6 ? 20 : 0) + (File == 3 || File == 4 ? 8 : 0); break;
					case Queen: Place = Middle * 2 - 6; break;
					case King: Place = bEndgame ? Middle * 8 - 24 : (Rank == 0 ? (File <= 2 || File >= 6 ? 30 : 0) : -Rank * 15); break;
					}
					Score[Color] += Worth[Type] + Place;
				}
			}
		}
		const int Side = Board.GetSide();
		return Score[Side] - Score[Side ^ 1];
	}

	FSearcher::FSearcher(const FNet* InNet, int TableBits)
		: Net(InNet)
		, Table(size_t(1) << TableBits)
	{
		Clear();
	}

	void FSearcher::Clear()
	{
		std::fill(Table.begin(), Table.end(), FEntry());
		std::memset(History, 0, sizeof(History));
		for (auto& Pair : Killers)
		{
			Pair[0] = Pair[1] = FMove();
		}
	}

	int FSearcher::Judge(const FBoard& Board) const
	{
		int Score = Net ? Net->Judge(Board) : JudgeByHand(Board);
		// A side that is far ahead has to get on with it, or it shuffles about until the game is a draw.
		if (Board.GetHalfmoves() > 20)
		{
			Score = Score * (140 - Board.GetHalfmoves()) / 120;
		}
		return Score;
	}

	bool FSearcher::OutOfTime()
	{
		if (!bStopped && !RootBest.IsNone())
		{
			bStopped = (Limit.Nodes && Visited >= Limit.Nodes)
				|| ((Visited & 1023) == 0 && ((Limit.Stop && Limit.Stop->load()) || (Limit.Seconds > 0. && Now() - StartedAt >= Limit.Seconds)));
		}
		return bStopped;
	}

	void FSearcher::Order(const FBoard& Board, const FMoveList& Moves, int* Scores, FMove First, int Ply) const
	{
		for (int i = 0; i < Moves.Count; ++i)
		{
			const FMove Move = Moves.Moves[i];
			if (Move == First)
			{
				Scores[i] = 1 << 30;
			}
			else if (Board.IsCapture(Move) || Move.Promotion())
			{
				// The most valuable victim with the least valuable attacker first.
				const int Victim = Board.PieceAt(Move.To()) == NoPiece ? int(Pawn) : Board.PieceAt(Move.To());
				Scores[i] = (1 << 28) + Worth[Victim] * 16 + Worth[Move.Promotion()] - Board.PieceAt(Move.From());
			}
			else if (Move == Killers[Ply][0] || Move == Killers[Ply][1])
			{
				Scores[i] = 1 << 27;
			}
			else
			{
				Scores[i] = History[Board.GetSide()][Move.From()][Move.To()];
			}
		}
	}

	namespace
	{
		/** Takes the best of what is left, so that sorting stops as soon as a move is good enough. */
		FMove Pick(FMoveList& Moves, int* Scores, int From)
		{
			int Best = From;
			for (int i = From + 1; i < Moves.Count; ++i)
			{
				if (Scores[i] > Scores[Best])
				{
					Best = i;
				}
			}
			std::swap(Moves.Moves[From], Moves.Moves[Best]);
			std::swap(Scores[From], Scores[Best]);
			return Moves.Moves[From];
		}
	}

	int FSearcher::Quiesce(const FBoard& Board, int Alpha, int Beta, int Ply)
	{
		++Visited;
		if (OutOfTime())
		{
			return 0;
		}
		// Nobody has to take anything, so standing still is the least one can expect.
		const int Stand = Judge(Board);
		if (Stand >= Beta || Ply >= 120)
		{
			return Stand;
		}
		Alpha = std::max(Alpha, Stand);
		int Best = Stand;
		FMoveList Moves;
		Board.AddMoves(Moves, true);
		int Scores[256];
		Order(Board, Moves, Scores, FMove(), Ply);
		for (int i = 0; i < Moves.Count; ++i)
		{
			const FMove Move = Pick(Moves, Scores, i);
			const int Victim = Board.PieceAt(Move.To()) == NoPiece ? int(Pawn) : Board.PieceAt(Move.To());
			if (!Move.Promotion() && Stand + Worth[Victim] + 200 < Alpha)
			{
				continue; // Even for nothing it would not be enough.
			}
			FBoard Next = Board;
			if (!Next.Make(Move))
			{
				continue;
			}
			const int Score = -Quiesce(Next, -Beta, -Alpha, Ply + 1);
			Best = std::max(Best, Score);
			Alpha = std::max(Alpha, Score);
			if (Alpha >= Beta)
			{
				break;
			}
		}
		return Best;
	}

	int FSearcher::Negamax(const FBoard& Board, int Depth, int Alpha, int Beta, int Ply, bool bMayPass)
	{
		if (Ply > 0)
		{
			if (Board.GetHalfmoves() >= 100 || Board.IsBareDraw())
			{
				return 0;
			}
			const int Back = std::min<int>(Board.GetHalfmoves(), int(Path.size()));
			for (int i = 2; i <= Back; i += 2)
			{
				if (Path[Path.size() - i] == Board.GetKey())
				{
					return 0; // Seen before: the other side can insist on it.
				}
			}
		}
		const bool bInCheck = Board.InCheck();
		if (bInCheck && Ply < 60)
		{
			++Depth;
		}
		if (Depth <= 0 || Ply >= 120)
		{
			return Quiesce(Board, Alpha, Beta, Ply);
		}
		++Visited;
		if (OutOfTime())
		{
			return 0;
		}

		FEntry& Entry = Table[Board.GetKey() & (Table.size() - 1)];
		FMove First;
		if (Entry.Key == Board.GetKey())
		{
			First.Bits = uint16_t(Entry.Move);
			if (Ply > 0 && Entry.Depth >= Depth)
			{
				int Score = Entry.Score;
				Score -= Score > MateFound ? Ply : Score < -MateFound ? -Ply : 0;
				if (Entry.Bound == Exact || (Entry.Bound == AtLeast && Score >= Beta) || (Entry.Bound == AtMost && Score <= Alpha))
				{
					return Score;
				}
			}
		}

		const bool bNarrow = Beta - Alpha == 1;
		if (!bInCheck && bNarrow && bMayPass && Depth >= 3 && Beta < MateFound)
		{
			// If passing is still good enough, moving will be too. Not with only pawns, where having to move can hurt.
			const int Side = Board.GetSide();
			if ((Board.GetPieces(Side, Knight) | Board.GetPieces(Side, Bishop) | Board.GetPieces(Side, Rook) | Board.GetPieces(Side, Queen)) && Judge(Board) >= Beta)
			{
				FBoard Next = Board;
				Next.MakeNull();
				Path.push_back(Board.GetKey());
				const int Score = -Negamax(Next, Depth - 3 - Depth / 6, -Beta, -Beta + 1, Ply + 1, false);
				Path.pop_back();
				if (Score >= Beta && !bStopped)
				{
					return Beta;
				}
			}
		}

		FMoveList Moves;
		Board.AddMoves(Moves);
		int Scores[256];
		Order(Board, Moves, Scores, First, Ply);

		int Best = -MateScore, Played = 0;
		const int Was = Alpha;
		FMove BestMove;
		for (int i = 0; i < Moves.Count; ++i)
		{
			const FMove Move = Pick(Moves, Scores, i);
			const bool bQuiet = !Board.IsCapture(Move) && !Move.Promotion();
			FBoard Next = Board;
			if (!Next.Make(Move))
			{
				continue;
			}
			++Played;
			Path.push_back(Board.GetKey());
			int Score;
			if (Played == 1)
			{
				Score = -Negamax(Next, Depth - 1, -Beta, -Alpha, Ply + 1, true);
			}
			else
			{
				// Late, quiet moves are first looked at less deeply, and only to see whether they are better.
				const int Less = (Depth >= 3 && Played > 3 && bQuiet && !bInCheck && !Next.InCheck()) ? 1 + (Played > 10) + (Depth > 7) : 0;
				Score = -Negamax(Next, Depth - 1 - Less, -Alpha - 1, -Alpha, Ply + 1, true);
				if (Score > Alpha && Less)
				{
					Score = -Negamax(Next, Depth - 1, -Alpha - 1, -Alpha, Ply + 1, true);
				}
				if (Score > Alpha && Score < Beta)
				{
					Score = -Negamax(Next, Depth - 1, -Beta, -Alpha, Ply + 1, true);
				}
			}
			Path.pop_back();
			if (bStopped)
			{
				return 0;
			}
			if (Score > Best)
			{
				Best = Score;
				BestMove = Move;
				if (Ply == 0)
				{
					RootBest = Move;
				}
			}
			Alpha = std::max(Alpha, Score);
			if (Alpha >= Beta)
			{
				if (bQuiet)
				{
					if (Killers[Ply][0] != Move)
					{
						Killers[Ply][1] = Killers[Ply][0];
						Killers[Ply][0] = Move;
					}
					int& Liked = History[Board.GetSide()][Move.From()][Move.To()];
					Liked = std::min(Liked + Depth * Depth, 1 << 26);
				}
				break;
			}
		}
		if (!Played)
		{
			return bInCheck ? -MateScore + Ply : 0;
		}

		int Stored = Best;
		Stored += Stored > MateFound ? Ply : Stored < -MateFound ? -Ply : 0;
		Entry.Key = Board.GetKey();
		Entry.Score = int16_t(Stored);
		Entry.Move = int16_t(BestMove.Bits);
		Entry.Depth = int8_t(std::min(Depth, 127));
		Entry.Bound = Best >= Beta ? AtLeast : Best > Was ? Exact : AtMost;
		return Best;
	}

	FSearchResult FSearcher::Search(const FBoard& Board, const std::vector<uint64_t>& Earlier, const FSearchLimits& Limits)
	{
		Limit = Limits;
		StartedAt = Now();
		Visited = 0;
		bStopped = false;
		Path = Earlier;
		RootBest = FMove();

		FSearchResult Result;
		const FMoveList Legal = Board.LegalMoves();
		if (!Legal.Count)
		{
			return Result;
		}
		for (int Depth = 1; Depth <= std::max(1, Limits.Depth); ++Depth)
		{
			const int Score = Negamax(Board, Depth, -MateScore, MateScore, 0, false);
			// A search that was cut short has still looked at the best move of the last one first.
			Result.Best = RootBest;
			if (bStopped)
			{
				break;
			}
			Result.Score = Score;
			Result.Depth = Depth;
			if (Score > MateFound || Score < -MateFound)
			{
				break;
			}
		}
		Result.Nodes = Visited;
		if (Result.Best.IsNone())
		{
			Result.Best = Legal.Moves[0];
		}
		return Result;
	}
}
