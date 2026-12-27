#pragma once

#include "Chess/ChessSearch.h"

namespace LimanChess
{
	/** The network the old man plays with, or null before there is one. Its numbers are in ChessWeights.inl. */
	const FNet* GetTrainedNet();

	/** Which version that is. Each one beat the one before it; 0 is the judge written by hand. */
	int GetTrainedVersion();
}
