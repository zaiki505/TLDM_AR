using UnrealBuildTool;

public class TLDM_AR : ModuleRules
{
	public TLDM_AR(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Lets us write includes like "AR/TldmReticle.h" from any file in the module.
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"UMG",
			"Slate",
			"SlateCore",
			"AugmentedReality",
			"Json",
			"JsonUtilities",
			"HTTP"
		});
	}
}
