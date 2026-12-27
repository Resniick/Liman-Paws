#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/AnyOf.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatSwimComponent.h"
#include "Cat/CatTracksComponent.h"
#include "Cat/CatVoiceComponent.h"
#include "Core/LimanSettings.h"
#include "Core/PosedMeshComponent.h"
#include "GroomComponent.h"
#include "Materials/MaterialInterface.h"
#include "NPC/HumanPoseComponent.h"
#include "NPC/MissionGiver.h"

// A forgotten mesh or sound does not crash the game. It is just invisible or silent, so look for it here.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlueprintAssetsTest, "LimanPaws.Assets.BlueprintsHaveTheirMeshesAndSounds", LimanTestFlags)
bool FBlueprintAssetsTest::RunTest(const FString& Parameters)
{
	int32 Checked = 0;
	for (const TCHAR* Path : { TEXT("/Game/Cat/BP_Cat.BP_Cat_C"), TEXT("/Game/Cat/BP_Kaptan.BP_Kaptan_C"), TEXT("/Game/NPC/BP_Trinket.BP_Trinket_C"),
			 TEXT("/Game/NPC/BP_Ayse.BP_Ayse_C"), TEXT("/Game/NPC/BP_Kemal.BP_Kemal_C"), TEXT("/Game/NPC/BP_Elif.BP_Elif_C"),
			 TEXT("/Game/NPC/BP_Osman.BP_Osman_C"), TEXT("/Game/NPC/BP_Zeynep.BP_Zeynep_C"), TEXT("/Game/NPC/BP_Deniz.BP_Deniz_C"),
			 TEXT("/Game/NPC/BP_Selin.BP_Selin_C"), TEXT("/Game/NPC/BP_Mert.BP_Mert_C"), TEXT("/Game/NPC/BP_Derya.BP_Derya_C"), TEXT("/Game/NPC/BP_Cem.BP_Cem_C"), TEXT("/Game/NPC/BP_Burak.BP_Burak_C") })
	{
		const UClass* Class = LoadClass<AActor>(nullptr, Path);
		if (!TestNotNull(Path, Class))
		{
			continue;
		}
		for (const UActorComponent* Component : Class->GetDefaultObject<AActor>()->GetComponents())
		{
			if (const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component))
			{
				TestNotNull(FString::Printf(TEXT("Mesh of %s in %s"), *Mesh->GetName(), Path), Mesh->GetStaticMesh().Get());
				++Checked;
			}
			if (!Component->IsA<UCatPoseComponent>() && !Component->IsA<UCatVoiceComponent>() && !Component->IsA<UCatSwimComponent>() && !Component->IsA<UCatTracksComponent>() && !Component->IsA<UHumanPoseComponent>())
			{
				continue;
			}
			for (TFieldIterator<FObjectProperty> Slot(Component->GetClass(), EFieldIterationFlags::None); Slot; ++Slot)
			{
				static const TCHAR* const InSuits[] = { TEXT("Selin"), TEXT("Mert"), TEXT("Derya"), TEXT("Cem"), TEXT("Burak") };
				const bool bNotWorn = (Slot->GetFName() == GET_MEMBER_NAME_CHECKED(UCatPoseComponent, Collar) && !Class->IsChildOf<AMissionGiver>())
					|| (Slot->GetFName() == GET_MEMBER_NAME_CHECKED(UHumanPoseComponent, Clothes) && !Algo::AnyOf(InSuits, [&](const TCHAR* Who) { return Class->GetName().Contains(Who); }));
				if (Slot->HasAnyPropertyFlags(CPF_Edit) && !bNotWorn)
				{
					TestNotNull(FString::Printf(TEXT("%s of %s in %s"), *Slot->GetName(), *Component->GetName(), Path),
						Slot->GetObjectPropertyValue_InContainer(Component));
					++Checked;
				}
			}
		}
	}
	TestEqual(TEXT("Slots checked: a body, its fur, what ties them together, 2 sounds, its look under water and its prints for the cat, a body, fur, what ties them together and a scarf for Kaptan, 1 for the trinket, a body, hair and what ties them together for eleven people, and five suits"), Checked, 50);
	const UClass* Stray = LoadClass<ACatCharacter>(nullptr, TEXT("/Game/Cat/BP_Cat.BP_Cat_C"));
	UTEST_NOT_NULL("The cat", Stray);
	const UCatVoiceComponent* Voice = Stray->GetDefaultObject<ACatCharacter>()->FindComponentByClass<UCatVoiceComponent>();
	UTEST_NOT_NULL("The cat's voice", Voice);
	TestTrue(TEXT("Several meows to pick from"), Voice->Meows.Num() >= 3 && Voice->Yowls.Num() >= 1);
	TestFalse(TEXT("None of them missing"), Voice->Meows.Contains(nullptr) || Voice->Yowls.Contains(nullptr));
	const UClass* Old = LoadClass<AMissionGiver>(nullptr, TEXT("/Game/Cat/BP_Kaptan.BP_Kaptan_C"));
	UTEST_NOT_NULL("Kaptan", Old);
	const AMissionGiver* Kaptan = Old->GetDefaultObject<AMissionGiver>();
	TestNotNull(TEXT("Kaptan's voice"), Kaptan->Voice.Get());
	for (const TCHAR* Part : { TEXT("Coat"), TEXT("Eye") })
	{
		TestNotNull(FString::Printf(TEXT("Kaptan's own %s"), Part), Kaptan->GetPose()->Looks.FindRef(Part).Get());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatFurTest, "LimanPaws.Assets.HairsOnlyWhenThePcCanDrawThem", LimanTestFlags)
bool FCatFurTest::RunTest(const FString& Parameters)
{
	const int32 Before = ULimanSettings::Get().GetQuality();
	{
		FTestGame Game(TEXT("Fur"));
		Game.BeginPlay();
		ACatCharacter* Cat = Game.Instance->GetWorld()->SpawnActor<ACatCharacter>(LoadClass<ACatCharacter>(nullptr, TEXT("/Game/Cat/BP_Cat.BP_Cat_C")));
		UTEST_NOT_NULL("BP_Cat", Cat);
		const UGroomComponent* Hairs = Cat->FindComponentByClass<UGroomComponent>();
		const UPosedMeshComponent* Body = Cat->FindComponentByClass<UPosedMeshComponent>();
		UTEST_NOT_NULL("Hairs", Hairs);
		UTEST_NOT_NULL("A body", Body);
		for (const int32 Quality : { 0, 1, 3, 0 })
		{
			ULimanSettings::Get().SetQuality(Quality);
			Game.Run(0.1f);
			TestEqual(FString::Printf(TEXT("Hairs at graphics quality %d"), Quality), Hairs->IsVisible(), Quality > 0);
			TestTrue(TEXT("The body always shows"), Body->IsVisible());
		}
	}
	ULimanSettings::Get().SetQuality(Before);
	return true;
}

#endif
