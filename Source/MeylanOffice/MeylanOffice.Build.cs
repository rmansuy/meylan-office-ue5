using System.IO;
using UnrealBuildTool;

public class MeylanOffice : ModuleRules
{
	public MeylanOffice(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		bUseUnity = false;         // the files of Rules each have their own small helpers, with the same names
		bEnableExceptions = true;  // how Rules tells that a map has a mistake

		PublicIncludePaths.AddRange(new string[] { ModuleDirectory, Path.Combine(ModuleDirectory, "Rules") });
		PublicDependencyModuleNames.AddRange(new string[] {
			"ApplicationCore", "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent", "RHI", "SlateCore", "Slate" });
	}
}
