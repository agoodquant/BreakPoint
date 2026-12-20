using UnrealBuildTool;

public class BreakPoint : ModuleRules
{
    public BreakPoint(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "SlateCore", "ProceduralMeshComponent",
            "MeshConversion", "MeshDescription", "StaticMeshDescription"
        });
        if (target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[] {
                "UnrealEd", "EditorSubsystem", "MetaHumanCharacter", "MetaHumanCharacterEditor", "ImageCore", "HairStrandsCore", "RigLogicModule"
            });
        }
    }
}
