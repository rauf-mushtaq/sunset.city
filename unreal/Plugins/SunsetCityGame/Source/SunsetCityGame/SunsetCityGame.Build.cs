// The game module that runs on top of City Sample. It only needs the engine, Slate (for the HUD), Chaos vehicles (to drive City Sample's
// cars as police cars), the audio mixer (the siren and gunshots are made by code, not recordings) and the asset registry (to find the cars).
using UnrealBuildTool;

public class SunsetCityGame : ModuleRules
{
	public SunsetCityGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "InputCore", "Slate", "SlateCore", "ChaosVehicles", "AudioMixer", "AssetRegistry", "RHI" });
	}
}
