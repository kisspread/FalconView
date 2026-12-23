using UnrealBuildTool;

public class FalconViewTarget : TargetRules
{
    public FalconViewTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("FalconView");
    }
}
