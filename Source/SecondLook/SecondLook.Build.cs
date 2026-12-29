using UnrealBuildTool;

public class SecondLook : ModuleRules
{
	public SecondLook(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"UMG",
			"Slate",
			"SlateCore",
			"Niagara",
			"DeveloperSettings",
			"Json",
			"JsonUtilities"
		});
	}
}
