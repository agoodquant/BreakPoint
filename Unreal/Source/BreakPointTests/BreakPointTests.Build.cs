using UnrealBuildTool;

public class BreakPointTests : ModuleRules
{
    public BreakPointTests(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bEnableExceptions = true;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "BreakPoint" });
    }
}
