using UnrealBuildTool;

public class TLDM_ARTarget : TargetRules
{
	public TLDM_ARTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TLDM_AR");
	}
}
