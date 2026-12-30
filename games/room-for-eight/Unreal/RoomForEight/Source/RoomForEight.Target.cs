using UnrealBuildTool;

public class RoomForEightTarget : TargetRules
{
	public RoomForEightTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("RoomForEight");
	}
}
