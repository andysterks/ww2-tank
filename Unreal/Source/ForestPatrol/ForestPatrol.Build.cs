using UnrealBuildTool;

public class ForestPatrol : ModuleRules
{
    public ForestPatrol(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("AudioMixer");
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "ProceduralMeshComponent", "MeshDescription", "StaticMeshDescription", "MeshConversion", "SlateCore", "Sockets", "ApplicationCore", "NetCore", "WebSockets" });
    }
}
