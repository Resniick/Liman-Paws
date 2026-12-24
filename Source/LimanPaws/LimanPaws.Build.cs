using UnrealBuildTool;

public class LimanPaws : ModuleRules
{
	public LimanPaws(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Lets files include "Core/LimanTags.h" from any system folder.
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"EnhancedInput",
			"GameplayTags",
			"InputCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"ApplicationCore",
			"AssetRegistry",
			"EngineSettings",
			"HairStrandsCore",
			"HTTP",
			"Json",
			"Niagara",
			"RenderCore",
			"RHI",
			"Slate",
			"SlateCore"
		});
	}
}
