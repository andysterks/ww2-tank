using UnrealBuildTool;

public class ForestPatrolTarget : TargetRules
{
    public ForestPatrolTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("ForestPatrol");
    }
}
