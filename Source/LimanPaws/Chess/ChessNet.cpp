#include "Chess/ChessNet.h"

#include <algorithm>
#include <memory>

namespace LimanChess
{
	namespace
	{
#include "Chess/ChessWeights.inl"
	}

	int GetTrainedVersion()
	{
		return TrainedVersion;
	}

	const FNet* GetTrainedNet()
	{
		if (!TrainedVersion)
		{
			return nullptr;
		}
		static const std::unique_ptr<const FNet> Net = []
		{
			auto Made = std::make_unique<FNet>();
			static_assert(sizeof(FNet) % sizeof(float) == 0);
			std::copy_n(TrainedNumbers, std::min(sizeof(TrainedNumbers), sizeof(FNet)) / sizeof(float), &Made->InWeights[0][0]);
			return Made;
		}();
		return Net.get();
	}
}
