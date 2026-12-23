#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatCharacter.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatVoiceComponent.h"
#include "Core/LimanSettings.h"
#include "Core/PosedMeshComponent.h"
#include "GroomComponent.h"
#include "NPC/HumanPoseComponent.h"

// A forgotten mesh or sound does not crash the game. It is just invisible or silent, so look for it here.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlueprintAssetsTest, "LimanPaws.Assets.BlueprintsHaveTheirMeshesAndSounds", LimanTestFlags)
bool FBlueprintAssetsTest::RunTest(const FString& Parameters)
{
	int32 Checked = 0;
	for (const TCHAR* Path : { TEXT("/Game/Cat/BP_Cat.BP_Cat_C"), TEXT("/Game/NPC/BP_Person.BP_Person_C"), TEXT("/Game/NPC/BP_Trinket.BP_Trinket_C") })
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
			if (!Component->IsA<UCatPoseComponent>() && !Component->IsA<UCatVoiceComponent>() && !Component->IsA<UHumanPoseComponent>())
			{
				continue;
			}
			for (TFieldIterator<FObjectProperty> Slot(Component->GetClass(), EFieldIterationFlags::None); Slot; ++Slot)
			{
				if (Slot->HasAnyPropertyFlags(CPF_Edit))
				{
					TestNotNull(FString::Printf(TEXT("%s of %s in %s"), *Slot->GetName(), *Component->GetName(), Path),
						Slot->GetObjectPropertyValue_InContainer(Component));
					++Checked;
				}
			}
		}
	}
	TestEqual(TEXT("Slots checked: a body, its fur, what ties them together and 4 sounds for the cat, 6 meshes for people, 1 for the trinket"), Checked, 14);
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
