using UnrealBuildTool;

public class MeylanOfficeTarget : TargetRules
{
	public MeylanOfficeTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MeylanOffice");
	}
}
