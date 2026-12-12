using UnrealBuildTool;

public class Poying : ModuleRules
{
    public Poying(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicIncludePaths.Add(ModuleDirectory);

        PublicDependencyModuleNames.AddRange(new[] {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "EnhancedInput",
            "UMG",
            "Slate",
            "SlateCore",
            "Niagara",
            "AIModule",
            "NavigationSystem",
            "GameplayTags",
            "PhysicsCore",
            "ProceduralMeshComponent",
            "RenderCore",
            "RHI"
        });
    }
}
