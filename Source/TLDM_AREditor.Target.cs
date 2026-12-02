using UnrealBuildTool;

public class TLDM_AREditorTarget : TargetRules
{
	public TLDM_AREditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TLDM_AR");
	}
}
