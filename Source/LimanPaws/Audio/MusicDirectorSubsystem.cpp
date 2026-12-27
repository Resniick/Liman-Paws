#include "Audio/MusicDirectorSubsystem.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "Components/AudioComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "LimanPaws.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"
#include "Sound/SoundBase.h"

namespace LimanMusic
{
	const TCHAR* AmbientFolder = TEXT("/Game/Audio/Music/Ambient");
	const TCHAR* CombatFolder = TEXT("/Game/Audio/Music/Combat");
	const TCHAR* TensionSound = TEXT("/Game/Audio/Music/MS_TensionBed.MS_TensionBed");

	constexpr float MoodFade = 3.f;       // seconds
	constexpr float TrackFadeIn = 2.f;    // seconds
	constexpr float TensionVolume = 0.5f;

	/** Never quite zero: Unreal stops silent sounds, and then the music would not come back when turned up. */
	static float GetGain() { return FMath::Max(ULimanSettings::Get().GetMusicGain(), 0.0001f); }
}

void UMusicDirectorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Mood = LimanTags::Music_Mood_Ambient;
	Random.GenerateNewSeed();
	MissionHandle = Collection.InitializeDependency<UMissionSubsystem>()->OnMissionChanged.AddUObject(
		this, &UMusicDirectorSubsystem::HandleMissionChanged);
	StandoffHandle = Collection.InitializeDependency<UGameEventSubsystem>()->Subscribe(FGameplayTag::RequestGameplayTag(TEXT("World.Event.Standoff")),
		FOnLimanEvent::FDelegate::CreateUObject(this, &UMusicDirectorSubsystem::HandleStandoff));
	OtherMusicHandle = Collection.InitializeDependency<UGameEventSubsystem>()->Subscribe(LimanTags::World_Event_OtherMusic,
		FOnLimanEvent::FDelegate::CreateUObject(this, &UMusicDirectorSubsystem::HandleOtherMusic));
}

void UMusicDirectorSubsystem::Deinitialize()
{
	if (UMissionSubsystem* Missions = GetGameInstance()->GetSubsystem<UMissionSubsystem>())
	{
		Missions->OnMissionChanged.Remove(MissionHandle);
	}
	if (UGameEventSubsystem* Events = GetGameInstance()->GetSubsystem<UGameEventSubsystem>())
	{
		Events->Unsubscribe(StandoffHandle);
		Events->Unsubscribe(OtherMusicHandle);
	}
	for (UAudioComponent* Player : { AmbientPlayer.Get(), CombatPlayer.Get(), TensionPlayer.Get() })
	{
		if (Player)
		{
			Player->OnAudioFinishedNative.RemoveAll(this);
			Player->Stop();
		}
	}
	Super::Deinitialize();
}

void UMusicDirectorSubsystem::Play()
{
	if (AmbientPlayer && AmbientPlayer->IsPlaying())
	{
		return;
	}

	AmbientTracks.Reset();
	CombatTracks.Reset();
	FindTracks(LimanMusic::AmbientFolder, AmbientTracks);
	FindTracks(LimanMusic::CombatFolder, CombatTracks);
	UE_LOG(LogLimanPaws, Display, TEXT("Music: %d ambient and %d combat tracks"), AmbientTracks.Num(), CombatTracks.Num());

	PlayNextAmbientTrack();
	ApplyMood(0.f);
}

void UMusicDirectorSubsystem::SetMood(FGameplayTag NewMood)
{
	if (NewMood != Mood)
	{
		Mood = NewMood;
		ApplyMood(LimanMusic::MoodFade);
	}
}

void UMusicDirectorSubsystem::UpdateVolume()
{
	for (UAudioComponent* Player : { AmbientPlayer.Get(), CombatPlayer.Get(), TensionPlayer.Get() })
	{
		if (Player)
		{
			Player->SetVolumeMultiplier(LimanMusic::GetGain());
		}
	}
}

int32 UMusicDirectorSubsystem::PickNextTrack(int32 Count, int32 Last, FRandomStream& Random)
{
	if (Count <= 1)
	{
		return Count - 1;
	}
	if (Last < 0 || Last >= Count)
	{
		return Random.RandHelper(Count);
	}
	// Pick among the others by stepping past the last one.
	return (Last + 1 + Random.RandHelper(Count - 1)) % Count;
}

FMusicPlan UMusicDirectorSubsystem::ResolveMood(FGameplayTag Mood, int32 CombatTrackCount)
{
	FMusicPlan Plan;
	if (Mood.MatchesTag(LimanTags::Music_Mood_Elsewhere))
	{
		Plan.AmbientVolume = 0.f;
	}
	else if (Mood.MatchesTag(LimanTags::Music_Mood_Combat))
	{
		Plan.bCombatTrack = CombatTrackCount > 0;
		Plan.bTensionLayer = !Plan.bCombatTrack;
		Plan.AmbientVolume = Plan.bCombatTrack ? 0.f : 0.4f;
		Plan.AmbientLowPass = Plan.bCombatTrack ? 0.f : 800.f;
	}
	return Plan;
}

void UMusicDirectorSubsystem::PlayNextAmbientTrack()
{
	LastAmbient = PickNextTrack(AmbientTracks.Num(), LastAmbient, Random);
	if (LastAmbient == INDEX_NONE)
	{
		return;
	}
	if (!AmbientPlayer)
	{
		AmbientPlayer = MakePlayer(AmbientTracks[LastAmbient]);
		if (!AmbientPlayer)
		{
			return; // No audio device, such as in automated tests.
		}
		AmbientPlayer->OnAudioFinishedNative.AddUObject(this, &UMusicDirectorSubsystem::HandleAmbientFinished);
	}
	AmbientPlayer->SetSound(AmbientTracks[LastAmbient]);
	AmbientPlayer->FadeIn(LimanMusic::TrackFadeIn, FMath::Max(ResolveMood(Mood, CombatTracks.Num()).AmbientVolume, 0.001f));
}

void UMusicDirectorSubsystem::ApplyMood(float FadeSeconds)
{
	const FMusicPlan Plan = ResolveMood(Mood, CombatTracks.Num());

	if (AmbientPlayer)
	{
		// Kept barely audible rather than stopped, so the track is still there when things calm down.
		AmbientPlayer->AdjustVolume(FadeSeconds, FMath::Max(Plan.AmbientVolume, 0.001f));
		AmbientPlayer->SetLowPassFilterEnabled(Plan.AmbientLowPass > 0.f);
		if (Plan.AmbientLowPass > 0.f)
		{
			AmbientPlayer->SetLowPassFilterFrequency(Plan.AmbientLowPass);
		}
	}

	if (Plan.bCombatTrack)
	{
		LastCombat = PickNextTrack(CombatTracks.Num(), LastCombat, Random);
		if (!CombatPlayer)
		{
			CombatPlayer = MakePlayer(CombatTracks[LastCombat]);
		}
		if (CombatPlayer)
		{
			CombatPlayer->SetSound(CombatTracks[LastCombat]);
			CombatPlayer->FadeIn(FadeSeconds);
		}
	}
	else if (CombatPlayer)
	{
		CombatPlayer->FadeOut(FadeSeconds, 0.f);
	}

	if (Plan.bTensionLayer)
	{
		if (!TensionPlayer)
		{
			TensionPlayer = MakePlayer(LoadObject<USoundBase>(nullptr, LimanMusic::TensionSound));
		}
		if (TensionPlayer)
		{
			TensionPlayer->FadeIn(FadeSeconds, LimanMusic::TensionVolume);
		}
	}
	else if (TensionPlayer)
	{
		TensionPlayer->FadeOut(FadeSeconds, 0.f);
	}
}

void UMusicDirectorSubsystem::HandleAmbientFinished(UAudioComponent* Component)
{
	PlayNextAmbientTrack();
}

void UMusicDirectorSubsystem::HandleMissionChanged(FGameplayTag Mission, EMissionStatus Status)
{
	const UMissionSubsystem* Missions = GetGameInstance()->GetSubsystem<UMissionSubsystem>();
	const UMissionDataAsset* Focused = Missions->GetActiveData(Missions->GetFocusedMission());
	const FGameplayTag Asked = Focused && Focused->MusicMood.IsValid() ? Focused->MusicMood : LimanTags::Music_Mood_Ambient.GetTag();
	SetMood(bOtherMusic ? LimanTags::Music_Mood_Elsewhere.GetTag() : bStandoff ? LimanTags::Music_Mood_Combat.GetTag() : Asked);
}

void UMusicDirectorSubsystem::HandleOtherMusic(const FLimanGameEvent& Event)
{
	bOtherMusic = Event.Tag == LimanTags::World_Event_OtherMusic_Began;
	HandleMissionChanged(FGameplayTag(), EMissionStatus());
}

void UMusicDirectorSubsystem::HandleStandoff(const FLimanGameEvent& Event)
{
	if (Event.Tag == LimanTags::World_Event_Standoff_Began || Event.Tag == LimanTags::World_Event_Standoff_Over)
	{
		bStandoff = Event.Tag == LimanTags::World_Event_Standoff_Began;
		HandleMissionChanged(FGameplayTag(), EMissionStatus());
	}
}

UAudioComponent* UMusicDirectorSubsystem::MakePlayer(USoundBase* Sound) const
{
	UAudioComponent* Player = Sound
		? UGameplayStatics::CreateSound2D(GetGameInstance()->GetWorld(), Sound, 1.f, 1.f, 0.f, nullptr, /*bPersistAcrossLevelTransition*/ true, /*bAutoDestroy*/ false)
		: nullptr;
	if (Player)
	{
		Player->bIsUISound = true; // Keeps playing while the game is paused.
		Player->SetVolumeMultiplier(LimanMusic::GetGain());
	}
	return Player;
}

void UMusicDirectorSubsystem::FindTracks(const TCHAR* Folder, TArray<TObjectPtr<USoundBase>>& OutTracks)
{
	TArray<FAssetData> Found;
	IAssetRegistry::GetChecked().GetAssetsByPath(Folder, Found, /*bRecursive*/ true);
	Found.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
	for (const FAssetData& Asset : Found)
	{
		if (USoundBase* Track = Cast<USoundBase>(Asset.GetAsset()))
		{
			OutTracks.Add(Track);
		}
	}
}
