using UnrealBuildTool;
public class PoyingTarget : TargetRules
{
    public PoyingTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        ExtraModuleNames.Add("Poying");
    }
}

