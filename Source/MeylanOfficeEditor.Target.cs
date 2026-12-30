using UnrealBuildTool;

public class MeylanOfficeEditorTarget : TargetRules
{
	public MeylanOfficeEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MeylanOffice");
	}
}
