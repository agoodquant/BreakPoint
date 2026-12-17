using UnrealBuildTool;

public class BreakPointTarget : TargetRules
{
    public BreakPointTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("BreakPoint");
    }
}
