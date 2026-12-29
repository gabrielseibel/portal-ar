using UnrealBuildTool;

public class UptownHaulTarget : TargetRules
{
	public UptownHaulTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
		ExtraModuleNames.Add("UptownHaul");
	}
}
