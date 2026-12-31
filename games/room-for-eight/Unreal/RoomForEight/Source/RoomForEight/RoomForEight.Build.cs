using UnrealBuildTool;

public class RoomForEight : ModuleRules
{
	public RoomForEight(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "AudioMixer", "InputCore", "EnhancedInput", "DeveloperSettings", "Slate", "SlateCore", "MeshDescription", "StaticMeshDescription"
		});
	}
}
