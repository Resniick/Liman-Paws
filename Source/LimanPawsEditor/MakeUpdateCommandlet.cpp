#include "MakeUpdateCommandlet.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Update/Updater.h"

int32 UMakeUpdateCommandlet::Main(const FString& Parameters)
{
	FString Folder, Version, Out;
	if (!FParse::Value(*Parameters, TEXT("Folder="), Folder) || !FParse::Value(*Parameters, TEXT("Version="), Version) || !FParse::Value(*Parameters, TEXT("Out="), Out))
	{
		UE_LOG(LogTemp, Error, TEXT("Needs -Folder=, -Version= and -Out="));
		return 1;
	}
	const FString Name = Out / FString::Printf(TEXT("LimanPaws-%s"), *Version);
	FUpdateManifest Manifest;
	if (!LimanUpdate::Make(Folder, Version, Name + TEXT(".parts"), Manifest))
	{
		UE_LOG(LogTemp, Error, TEXT("Could not read %s or write to %s"), *Folder, *Out);
		return 1;
	}
	const TArray<uint8> Bytes = Manifest.Save();
	if (!FUpdateManifest::Load(Bytes) // What the game would refuse must not be published.
		|| !FFileHelper::SaveArrayToFile(Bytes, *(Name + TEXT(".manifest")))
		|| !FFileHelper::SaveArrayToFile(Bytes, *(Folder / LimanUpdate::ManifestName))
		|| !FFileHelper::SaveStringToFile(LimanUpdate::Describe(Manifest), *(Out / TEXT("update.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogTemp, Error, TEXT("The list of files is not usable"));
		return 1;
	}
	UE_LOG(LogTemp, Display, TEXT("MakeUpdate: %d files in %d pieces, %lld MB, packed %lld MB"), Manifest.Files.Num(), Manifest.Blocks.Num(),
		Manifest.GetSize() / 1'000'000, IFileManager::Get().FileSize(*(Name + TEXT(".parts"))) / 1'000'000);
	return 0;
}
