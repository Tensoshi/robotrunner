using UnrealBuildTool;

public class RobotRunner : ModuleRules
{
    public RobotRunner(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] {
            "Core", "CoreUObject", "Engine", "InputCore",
            "AIModule", "NavigationSystem", "GameplayTasks", "GameplayTags",
            "SmartObjectsModule", "StructUtils", "MassEntity", "MassCommon",
            "MassSpawner", "MassSimulation", "MassSignals", "MassAIBehavior",
            "StateTreeModule", "ZoneGraph"
        });
        if (Target.bBuildEditor)
            PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "LevelEditor", "Slate", "SlateCore", "AssetRegistry", "StateTreeEditorModule" });
    }
}
