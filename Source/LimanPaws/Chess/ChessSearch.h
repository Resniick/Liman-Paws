#pragma once

// How the opponent judges a position and looks ahead. Plain C++, shared with Tools/chess.

#include "Chess/ChessBoard.h"

#include <atomic>
#include <cstdint>
#include <vector>

namespace LimanChess
{
	/**
	 * A small network: one input for each piece on each square, seen once from each side, and one hidden layer. It learns
	 * what the judge written by hand gets wrong, and is added to it. That way it never has to learn that a queen matters.
	 */
	struct FNet
	{
		static constexpr int Inputs = 768;
		static constexpr int Hidden = 64;

		float InWeights[Inputs][Hidden];
		float InBias[Hidden];
		float OutWeights[2 * Hidden]; // the side to move first
		float OutBias;

		/** Which input a piece is, seen from one side. */
		static int Feature(int Perspective, int Color, int Type, int Square)
		{
			return ((Color != Perspective ? 6 : 0) + Type) * 64 + (Perspective == White ? Square : Square ^ 56);
		}

		/** How good the position is for the side to move, in hundredths of a pawn. */
		int Judge(const FBoard& Board) const;
	};

	/** Material and where pieces like to stand, written by hand. Version 0 of the judge, that the network has to beat. */
	int JudgeByHand(const FBoard& Board);

	struct FSearchLimits
	{
		uint64_t Nodes = 0;          // 0 for no limit
		int Depth = 64;
		double Seconds = 0.;         // 0 for no limit
		const std::atomic<bool>* Stop = nullptr;
	};

	struct FSearchResult
	{
		FMove Best;
		int Score = 0; // for the side to move
		int Depth = 0;
		uint64_t Nodes = 0;
	};

	/** Scores at least this far from 0 are a mate that has been found. */
	constexpr int MateScore = 30000;
	constexpr int MateFound = MateScore - 1000;

	/** Alpha-beta search, deeper and deeper until a limit is reached. One object for each thread. */
	class FSearcher
	{
	public:
		/** Without a network it judges by hand. TableBits sets the size of what it remembers. */
		explicit FSearcher(const FNet* InNet = nullptr, int TableBits = 18);

		/** Earlier are the keys of the positions before this one, so that it sees repetitions coming. */
		FSearchResult Search(const FBoard& Board, const std::vector<uint64_t>& Earlier, const FSearchLimits& Limits);

		/** Forgets everything, for a new game. */
		void Clear();

	private:
		struct FEntry
		{
			uint64_t Key = 0;
			int16_t Score = 0;
			int16_t Move = 0;
			int8_t Depth = -1;
			uint8_t Bound = 0;
		};

		int Negamax(const FBoard& Board, int Depth, int Alpha, int Beta, int Ply, bool bMayPass);
		int Quiesce(const FBoard& Board, int Alpha, int Beta, int Ply);
		int Judge(const FBoard& Board) const;
		void Order(const FBoard& Board, const FMoveList& Moves, int* Scores, FMove First, int Ply) const;
		bool OutOfTime();

		const FNet* Net;
		std::vector<FEntry> Table;
		std::vector<uint64_t> Path; // keys from the start of the game to here
		FMove Killers[128][2];
		int History[2][64][64];
		FSearchLimits Limit;
		double StartedAt = 0.;
		uint64_t Visited = 0;
		FMove RootBest;
		bool bStopped = false;
	};
}
