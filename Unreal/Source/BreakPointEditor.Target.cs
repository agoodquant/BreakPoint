using UnrealBuildTool;

public class BreakPointEditorTarget : TargetRules
{
    public BreakPointEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("BreakPoint");
        ExtraModuleNames.Add("BreakPointTests");
    }
}
