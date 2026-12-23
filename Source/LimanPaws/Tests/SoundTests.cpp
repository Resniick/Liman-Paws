#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AssetRegistry/IAssetRegistry.h"
#include "AudioDeviceHandle.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundGenerator.h"
#include "Sound/SoundWave.h"
#include "UObject/StrongObjectPtr.h"

namespace LimanSoundTest
{
	constexpr int32 Rate = 48000;
	constexpr int32 Block = 480;
	constexpr float MaxSeconds = 4.f;

	/** Renders a sound straight to memory. Returns false if it could not be started. */
	bool Render(USoundWave& Sound, TArray<float>& Out, bool& bFinished)
	{
		Sound.InitResources();
		FSoundGeneratorInitParams Params;
		Params.SampleRate = Rate;
		Params.NumChannels = 1;
		Params.AudioMixerNumOutputFrames = Block;
		Params.NumFramesPerCallback = Block;
		Params.InstanceID = 1;
		Params.GraphName = Sound.GetName();
		Params.RenderMode = Audio::EDeviceRenderMode::Deterministic;
		const ISoundGeneratorPtr Generator = Sound.CreateSoundGenerator(Params, {});
		if (!Generator)
		{
			return false;
		}
		TArray<float> Buffer;
		Buffer.SetNumZeroed(Block);
		while (Out.Num() < Rate * MaxSeconds && !Generator->IsFinished())
		{
			const int32 Written = Generator->GetNextBuffer(Buffer.GetData(), Block);
			Out.Append(Buffer.GetData(), Written);
			if (Written == 0)
			{
				break;
			}
		}
		bFinished = Generator->IsFinished();
		return true;
	}

	/** Leaves a copy to listen to in Saved/SoundCheck. */
	void SaveWav(const FString& Name, const TArray<float>& Samples)
	{
		TArray<uint8> File;
		const auto Add = [&File](const auto Value) { File.Append(reinterpret_cast<const uint8*>(&Value), sizeof(Value)); };
		const auto AddText = [&File](const ANSICHAR* Text) { File.Append(reinterpret_cast<const uint8*>(Text), 4); };
		const uint32 DataSize = Samples.Num() * sizeof(int16);
		AddText("RIFF"); Add(uint32(36 + DataSize)); AddText("WAVE");
		AddText("fmt "); Add(uint32(16)); Add(uint16(1)); Add(uint16(1)); Add(uint32(Rate)); Add(uint32(Rate * 2)); Add(uint16(2)); Add(uint16(16));
		AddText("data"); Add(DataSize);
		for (const float Sample : Samples)
		{
			Add(int16(FMath::Clamp(Sample, -1.f, 1.f) * MAX_int16));
		}
		FFileHelper::SaveArrayToFile(File, *(FPaths::ProjectSavedDir() / TEXT("SoundCheck") / Name + TEXT(".wav")));
	}
}

// Breaks when a script builds a sound that is silent, distorts, or never ends.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSynthesizedSoundsTest, "LimanPaws.Audio.SynthesizedSoundsAreAudibleAndClean", LimanTestFlags)
bool FSynthesizedSoundsTest::RunTest(const FString& Parameters)
{
	FARFilter Filter;
	Filter.PackagePaths.Add(TEXT("/Game"));
	Filter.bRecursivePaths = true;
	Filter.ClassPaths.Add(FTopLevelAssetPath(TEXT("/Script/MetasoundEngine"), TEXT("MetaSoundSource")));
	TArray<FAssetData> Assets;
	IAssetRegistry::GetChecked().SearchAllAssets(true);
	IAssetRegistry::GetChecked().GetAssets(Filter, Assets);
	TestTrue(TEXT("There are synthesized sounds to check"), Assets.Num() > 0);

	for (const FAssetData& Asset : Assets)
	{
		const TStrongObjectPtr<USoundWave> Sound(Cast<USoundWave>(Asset.GetAsset()));
		const FString Name = Asset.AssetName.ToString();
		TArray<float> Samples;
		bool bFinished = false;
		if (!TestTrue(Name + TEXT(" can be played"), Sound.IsValid() && LimanSoundTest::Render(*Sound, Samples, bFinished) && Samples.Num() > 0))
		{
			continue;
		}

		double Squares = 0.0;
		float Peak = 0.f;
		bool bValid = true;
		for (const float Sample : Samples)
		{
			bValid &= FMath::IsFinite(Sample);
			Squares += double(Sample) * Sample;
			Peak = FMath::Max(Peak, FMath::Abs(Sample));
		}
		const float Loudness = FMath::Sqrt(Squares / Samples.Num());
		AddInfo(FString::Printf(TEXT("%s: %.2f s, average %.3f, peak %.3f"), *Name, Samples.Num() / float(LimanSoundTest::Rate), Loudness, Peak));

		TestTrue(Name + TEXT(" has only valid samples"), bValid);
		TestTrue(Name + TEXT(" is loud enough to hear"), Loudness > 0.02f);
		TestTrue(Name + TEXT(" does not distort"), Peak <= 1.f);
		if (Sound->GetDuration() < INDEFINITELY_LOOPING_DURATION && !Sound->IsLooping())
		{
			TestTrue(Name + TEXT(" comes to an end"), bFinished);
		}
		LimanSoundTest::SaveWav(Name, Samples);
	}
	return true;
}

#endif
