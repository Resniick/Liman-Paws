// Trains the network the old man judges chess positions with, on games the engine plays against itself.
// Every new version has to beat the one before it over many games, or it is thrown away.
//
// Run with: Tools/train-chess.ps1            (several generations, about a quarter of an hour each)
//           Tools/train-chess.ps1 -Check     (only checks the rules)

#include "Chess/ChessSearch.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace LimanChess;

namespace
{
	constexpr int Numbers = int(sizeof(FNet) / sizeof(float));
	constexpr float ResultShare = 0.1f;  // of the target; the rest is what the search thought
	constexpr float Decay = 1.f;
	float* Raw(FNet& Net) { return &Net.InWeights[0][0]; }

	/** One position from a game, as the network's inputs see it. */
	struct FSample
	{
		uint16_t Seen[2][32]; // inputs that are on, for the side to move and for the other
		uint8_t Count = 0;
		float Target = 0.f;   // between 0 and 1, for the side to move
		float Base = 0.f;     // what the judge by hand says, which the network adds to
		float Searched = 0.f; // what the search thought of it
		float Result = 0.f;   // how the game ended for the side to move
	};

	FSample Describe(const FBoard& Board)
	{
		FSample Sample;
		Sample.Base = JudgeByHand(Board) / 400.f;
		for (int Color = 0; Color < 2; ++Color)
		{
			for (int Type = 0; Type < 6; ++Type)
			{
				for (uint64_t Left = Board.GetPieces(Color, Type); Left; Left &= Left - 1)
				{
					int Square = 0;
					while (!(Left & (uint64_t(1) << Square))) ++Square;
					for (int Half = 0; Half < 2; ++Half)
					{
						Sample.Seen[Half][Sample.Count] = uint16_t(FNet::Feature(Board.GetSide() ^ Half, Color, Type, Square));
					}
					++Sample.Count;
				}
			}
		}
		return Sample;
	}

	float Chance(float Logit) { return 1.f / (1.f + std::exp(-Logit)); }

	/** A few moves at random from the start, so that no two games are the same. */
	FGame Opening(std::mt19937& Dice, int Plies)
	{
		for (;;)
		{
			FGame Game;
			for (int i = 0; i < Plies; ++i)
			{
				const FMoveList Moves = Game.GetBoard().LegalMoves();
				if (!Moves.Count) break;
				Game.Play(Moves.Moves[Dice() % Moves.Count]);
			}
			FSearcher Look(nullptr, 12);
			FSearchLimits Limits;
			Limits.Depth = 4;
			if (Game.GetResult() == EResult::Ongoing && std::abs(Look.Search(Game.GetBoard(), Game.GetEarlier(), Limits).Score) < 250)
			{
				return Game;
			}
		}
	}

	/** Plays a game to its end. Returns 1 if white won, 0 if black did, else 0.5. */
	float Play(FGame Game, FSearcher& WhiteMind, FSearcher& BlackMind, uint64_t Nodes, std::vector<std::pair<FSample, float>>* Kept, std::vector<int>* Sides)
	{
		int Decided = 0;
		FSearchLimits Limits;
		Limits.Nodes = Nodes;
		while (Game.GetPlies() < 320)
		{
			const EResult Result = Game.GetResult();
			if (Result != EResult::Ongoing)
			{
				return Result == EResult::WhiteWins ? 1.f : Result == EResult::BlackWins ? 0.f : 0.5f;
			}
			const FBoard& Board = Game.GetBoard();
			FSearcher& Mind = Board.GetSide() == White ? WhiteMind : BlackMind;
			const FSearchResult Found = Mind.Search(Board, Game.GetEarlier(), Limits);
			const int ForWhite = Board.GetSide() == White ? Found.Score : -Found.Score;
			// Only quiet positions teach the judge anything: in the others the search does the judging.
			if (Kept && !Board.InCheck() && !Board.IsCapture(Found.Best) && !Found.Best.Promotion() && std::abs(Found.Score) < 3000)
			{
				Kept->push_back({ Describe(Board), Chance(Found.Score / 400.f) });
				Sides->push_back(Board.GetSide());
			}
			// Do not play out what is decided.
			Decided = ForWhite > 1200 ? std::max(Decided, 0) + 1 : ForWhite < -1200 ? std::min(Decided, 0) - 1 : 0;
			if (std::abs(Decided) >= 6)
			{
				return Decided > 0 ? 1.f : 0.f;
			}
			Game.Play(Found.Best);
		}
		return 0.5f;
	}

	template <typename F>
	void OnThreads(int Count, F Work)
	{
		std::vector<std::thread> Threads;
		for (int i = 0; i < Count; ++i) Threads.emplace_back(Work, i);
		for (std::thread& Thread : Threads) Thread.join();
	}

	std::vector<FSample> PlayItself(const FNet* Net, int Games, int Threads, uint32_t Seed)
	{
		std::vector<FSample> All;
		std::mutex Lock;
		std::atomic<int> Next{ 0 };
		OnThreads(Threads, [&](int Thread)
		{
			std::mt19937 Dice(Seed + Thread);
			auto Mind = std::make_unique<FSearcher>(Net, 16);
			for (int Game; (Game = Next++) < Games;)
			{
				std::vector<std::pair<FSample, float>> Kept;
				std::vector<int> Sides;
				Mind->Clear();
				const float Result = Play(Opening(Dice, 6 + int(Dice() % 5)), *Mind, *Mind, 5000, &Kept, &Sides);
				std::lock_guard<std::mutex> Held(Lock);
				for (size_t i = 0; i < Kept.size(); ++i)
				{
					Kept[i].first.Searched = Kept[i].second;
					Kept[i].first.Result = Sides[i] == White ? Result : 1.f - Result;
					All.push_back(Kept[i].first);
				}
				if ((Game + 1) % 2000 == 0) { std::printf("  %d games, %zu positions\n", Game + 1, All.size()); std::fflush(stdout); }
			}
		});
		return All;
	}

	void Aim(std::vector<FSample>& Data, float ResultShare)
	{
		for (FSample& Each : Data) Each.Target = (1.f - ResultShare) * Each.Searched + ResultShare * Each.Result;
	}

	/** Weights shrink by Decay at every step, which keeps the network from learning games by heart. */
	void Train(FNet& Net, std::vector<FSample>& Data, int Epochs, int Threads, float Decay)
	{
		constexpr int Batch = 4096;
		constexpr int H = FNet::Hidden;
		std::vector<std::vector<float>> Gradients(Threads, std::vector<float>(Numbers));
		std::vector<float> Mean(Numbers), Spread(Numbers);
		std::vector<double> Losses(Threads);
		std::mt19937 Dice(7);
		float Rate = 0.003f;
		int Step = 0;
		for (int Epoch = 0; Epoch < Epochs; ++Epoch)
		{
			std::shuffle(Data.begin(), Data.end(), Dice);
			std::fill(Losses.begin(), Losses.end(), 0.);
			for (size_t Start = 0; Start + Batch <= Data.size(); Start += Batch)
			{
				OnThreads(Threads, [&](int Thread)
				{
					FNet& G = *reinterpret_cast<FNet*>(Gradients[Thread].data());
					std::fill(Gradients[Thread].begin(), Gradients[Thread].end(), 0.f);
					for (int Index = Thread; Index < Batch; Index += Threads)
					{
						const FSample& Sample = Data[Start + Index];
						float Sum[2][H];
						float Out = Net.OutBias + Sample.Base;
						for (int Half = 0; Half < 2; ++Half)
						{
							std::memcpy(Sum[Half], Net.InBias, sizeof(Net.InBias));
							for (int k = 0; k < Sample.Count; ++k)
							{
								const float* Weights = Net.InWeights[Sample.Seen[Half][k]];
								for (int i = 0; i < H; ++i) Sum[Half][i] += Weights[i];
							}
							for (int i = 0; i < H; ++i) Out += std::clamp(Sum[Half][i], 0.f, 1.f) * Net.OutWeights[Half * H + i];
						}
						const float P = Chance(Out), Off = P - Sample.Target;
						Losses[Thread] += Off * Off;
						const float D = 2.f * Off * P * (1.f - P);
						G.OutBias += D;
						for (int Half = 0; Half < 2; ++Half)
						{
							float Back[H];
							for (int i = 0; i < H; ++i)
							{
								G.OutWeights[Half * H + i] += D * std::clamp(Sum[Half][i], 0.f, 1.f);
								Back[i] = (Sum[Half][i] > 0.f && Sum[Half][i] < 1.f) ? D * Net.OutWeights[Half * H + i] : 0.f;
								G.InBias[i] += Back[i];
							}
							for (int k = 0; k < Sample.Count; ++k)
							{
								float* Weights = G.InWeights[Sample.Seen[Half][k]];
								for (int i = 0; i < H; ++i) Weights[i] += Back[i];
							}
						}
					}
				});
				++Step;
				const float Kept1 = 1.f - std::pow(0.9f, float(Step)), Kept2 = 1.f - std::pow(0.999f, float(Step));
				float* Weights = Raw(Net);
				for (int i = 0; i < Numbers; ++i)
				{
					float Slope = 0.f;
					for (int t = 0; t < Threads; ++t) Slope += Gradients[t][i];
					Slope /= Batch;
					Mean[i] = 0.9f * Mean[i] + 0.1f * Slope;
					Spread[i] = 0.999f * Spread[i] + 0.001f * Slope * Slope;
					Weights[i] -= Rate * ((Mean[i] / Kept1) / (std::sqrt(Spread[i] / Kept2) + 1e-8f) + Decay * Weights[i]);
				}
			}
			double Loss = 0.;
			for (const double Each : Losses) Loss += Each;
			std::printf("  epoch %d: loss %.5f\n", Epoch + 1, Loss / double(Data.size() / Batch * Batch));
			std::fflush(stdout);
			Rate *= 0.85f;
		}
	}

	void Scatter(FNet& Net)
	{
		std::mt19937 Dice(1);
		std::uniform_real_distribution<float> In(-0.08f, 0.08f), Out(-0.15f, 0.15f);
		for (auto& Row : Net.InWeights) for (float& Each : Row) Each = In(Dice);
		for (float& Each : Net.InBias) Each = 0.3f;
		for (float& Each : Net.OutWeights) Each = 0.1f * Out(Dice); // so that it starts as the judge by hand
		Net.OutBias = 0.f;
	}

	/** The share of points New takes from Old, each opening played once with each color. */
	double Match(const FNet* New, const FNet* Old, int Openings, int Threads)
	{
		std::atomic<int> Next{ 0 }, HalfPoints{ 0 };
		OnThreads(Threads, [&](int)
		{
			auto A = std::make_unique<FSearcher>(New, 16);
			auto B = std::make_unique<FSearcher>(Old, 16);
			for (int Index; (Index = Next++) < Openings;)
			{
				std::mt19937 Dice(100000 + Index);
				const FGame Start = Opening(Dice, 8);
				A->Clear();
				B->Clear();
				HalfPoints += int(2.f * Play(Start, *A, *B, 8000, nullptr, nullptr));
				A->Clear();
				B->Clear();
				HalfPoints += int(2.f * (1.f - Play(Start, *B, *A, 8000, nullptr, nullptr)));
			}
		});
		return HalfPoints / double(Openings * 4);
	}

	int ReadVersion(const std::string& Path, FNet& Net)
	{
		std::ifstream In(Path);
		std::string Text((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		const size_t At = Text.find("TrainedVersion = ");
		const int Version = At == std::string::npos ? 0 : std::atoi(Text.c_str() + At + 17);
		if (Version)
		{
			const char* Cursor = Text.c_str() + Text.find('{') + 1;
			for (int i = 0; i < Numbers; ++i)
			{
				char* End = nullptr;
				Raw(Net)[i] = std::strtof(Cursor, &End);
				Cursor = End;
				while (*Cursor == 'f' || *Cursor == ',' || *Cursor == ' ' || *Cursor == '\n' || *Cursor == '\r') ++Cursor;
			}
		}
		return Version;
	}

	void Write(const std::string& Path, FNet& Net, int Version)
	{
		std::ofstream Out(Path, std::ios::binary);
		Out << "// Made by Tools/chess. Do not change by hand.\n";
		Out << "constexpr int TrainedVersion = " << Version << ";\n";
		Out << "constexpr float TrainedNumbers[] = {\n";
		char Text[32];
		for (int i = 0; i < Numbers; ++i)
		{
			std::snprintf(Text, sizeof(Text), "%.5ef,", Raw(Net)[i]);
			Out << Text << (i % 8 == 7 ? "\n" : " ");
		}
		Out << "\n};\n";
	}

	float Forward(const FNet& Net, const FSample& Sample)
	{
		float Out = Net.OutBias + Sample.Base;
		for (int Half = 0; Half < 2; ++Half)
		{
			float Sum[FNet::Hidden];
			std::memcpy(Sum, Net.InBias, sizeof(Sum));
			for (int k = 0; k < Sample.Count; ++k)
				for (int i = 0; i < FNet::Hidden; ++i) Sum[i] += Net.InWeights[Sample.Seen[Half][k]][i];
			for (int i = 0; i < FNet::Hidden; ++i) Out += std::clamp(Sum[i], 0.f, 1.f) * Net.OutWeights[Half * FNet::Hidden + i];
		}
		return Out;
	}

	void Probe(int Games, int Threads)
	{
		std::vector<FSample> Data = PlayItself(nullptr, Games, Threads, 99);
		std::vector<FSample> Unseen = PlayItself(nullptr, Games / 8, Threads, 7777);
		const auto Loss = [](const std::vector<FSample>& Of, auto Logit)
		{
			double Sum = 0.;
			for (const FSample& Each : Of) { const float Off = Chance(Logit(Each)) - Each.Target; Sum += Off * Off; }
			return Sum / double(Of.size());
		};
		Aim(Unseen, 0.4f);
		std::printf("unseen with the hand judge alone %.5f\n", Loss(Unseen, [](const FSample& S) { return S.Base; }));
		struct FTry { float ResultShare, Decay; int Epochs; };
		for (const FTry Try : { FTry{ 0.4f, 0.03f, 20 }, FTry{ 0.4f, 0.3f, 20 }, FTry{ 0.1f, 0.1f, 20 }, FTry{ 0.1f, 1.f, 20 } })
		{
			Aim(Data, Try.ResultShare);
			auto Net = std::make_unique<FNet>();
			Scatter(*Net);
			Train(*Net, Data, Try.Epochs, Threads, Try.Decay);
			std::printf("result %.1f decay %.2f: unseen %.5f, ", Try.ResultShare, Try.Decay, Loss(Unseen, [&](const FSample& S) { return Forward(*Net, S); }));
			std::printf("%.1f %% against the hand judge\n", 100. * Match(Net.get(), nullptr, 150, Threads));
			std::fflush(stdout);
		}
	}

	bool Check()
	{
		struct FCase { const char* Fen; int Depth; uint64_t Count; };
		const FCase Cases[] = {
			{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 5, 4865609 },
			{ "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 4, 4085603 },
			{ "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624 },
			{ "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333 },
			{ "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2103487 },
		};
		bool bGood = true;
		for (const FCase& Case : Cases)
		{
			FBoard Board;
			Board.SetFen(Case.Fen);
			const uint64_t Got = Board.Perft(Case.Depth);
			std::printf("perft %d: %llu, expected %llu\n", Case.Depth, static_cast<unsigned long long>(Got), static_cast<unsigned long long>(Case.Count));
			bGood &= Got == Case.Count;
		}
		return bGood;
	}
}

int main(int Count, char** Words)
{
	const std::string Command = Count > 1 ? Words[1] : "check";
	if (Command == "check")
	{
		return Check() ? 0 : 1;
	}
	if (Command == "probe")
	{
		Probe(Count > 2 ? std::atoi(Words[2]) : 6000, std::max(1, int(std::thread::hardware_concurrency()) - 4));
		return 0;
	}
	const std::string Path = Words[2];
	const int Generations = Count > 3 ? std::atoi(Words[3]) : 4;
	const int Games = Count > 4 ? std::atoi(Words[4]) : 20000;
	const int Threads = std::max(1, int(std::thread::hardware_concurrency()) - 4);

	auto Best = std::make_unique<FNet>();
	int Version = ReadVersion(Path, *Best);
	std::vector<FSample> Data;
	for (int Generation = 0; Generation < Generations; ++Generation)
	{
		std::printf("generation %d: version %d plays itself, %d games on %d threads\n", Generation + 1, Version, Games, Threads);
		std::fflush(stdout);
		std::vector<FSample> Fresh = PlayItself(Version ? Best.get() : nullptr, Games, Threads, 1000 * (Generation + 1) + Version);
		Data.insert(Data.end(), Fresh.begin(), Fresh.end());
		if (Data.size() > 4000000) Data.erase(Data.begin(), Data.end() - 4000000);

		auto New = std::make_unique<FNet>();
		if (Version) *New = *Best; else Scatter(*New);
		Aim(Data, ResultShare);
		Train(*New, Data, 20, Threads, Decay);

		const double Score = Match(New.get(), Version ? Best.get() : nullptr, 300, Threads);
		const double Elo = -400. * std::log10(1. / std::clamp(Score, 0.001, 0.999) - 1.);
		std::printf("generation %d: new against version %d: %.1f %% of 600 games (%+.0f Elo)\n", Generation + 1, Version, Score * 100., Elo);
		if (Score >= 0.53)
		{
			*Best = *New;
			Write(Path, *Best, ++Version);
			std::printf("kept as version %d\n", Version);
		}
		else
		{
			std::printf("thrown away\n");
		}
		std::fflush(stdout);
	}
	return 0;
}
