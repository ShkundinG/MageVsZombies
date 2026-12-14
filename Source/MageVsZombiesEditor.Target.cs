using UnrealBuildTool;

public class MageVsZombiesEditorTarget : TargetRules
{
    public MageVsZombiesEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("MageVsZombies");
    }
}