using UnrealBuildTool;

public class UptownHaulEditorTarget : TargetRules
{
	public UptownHaulEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
		ExtraModuleNames.Add("UptownHaul");
	}
}
