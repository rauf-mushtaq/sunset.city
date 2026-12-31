// The game module that runs on top of City Sample. It only needs the engine, Slate (for the HUD), Chaos vehicles (to drive City Sample's
// cars as police cars), the audio mixer (the siren and gunshots are made by code, not recordings), the asset registry (to find the cars) and
// Enhanced Input (to change City Sample's own controls from the CONTROLS screen); and the input device modules and Windows' HID and SetupAPI
// libraries, to read a PS5 or PS4 controller itself (Unreal only hears Xbox controllers on Windows); and the procedural mesh component, to
// build the weapons' models (SunsetCityGunMesh.h); and the image and render cores, for the pictures and timings whoever works on it takes
// (SunsetCityTour.cpp); and the zone graph, City Sample's own record of its streets, for the map and the way along them (SunsetCityMap.cpp); and
// Niagara, for the explosions, the fire and what bullets do (SunsetCityBlast.cpp), and the physics core, for what a thing hit is made of; and
// Mass, which City Sample's crowd and traffic are kept in (SunsetCityMass.cpp).
using UnrealBuildTool;

public class SunsetCityGame : ModuleRules
{
	public SunsetCityGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "InputCore", "Slate", "SlateCore", "ChaosVehicles", "AudioMixer", "AssetRegistry", "RHI", "EnhancedInput", "ApplicationCore", "InputDevice", "ProceduralMeshComponent", "ImageCore", "RenderCore", "ZoneGraph", "Niagara", "PhysicsCore", "MassCore", "MassEntity", "MassCommon", "MassActors" });
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.AddRange(new string[] { "hid.lib", "setupapi.lib" });
		}
	}
}
