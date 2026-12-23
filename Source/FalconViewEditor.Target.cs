using UnrealBuildTool;

public class FalconViewEditorTarget : TargetRules
{
    public FalconViewEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("FalconView");
    }
}
