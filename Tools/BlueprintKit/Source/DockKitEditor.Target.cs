using UnrealBuildTool;

public class DockKitEditorTarget : TargetRules
{
    public DockKitEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("DockKit");
    }
}
