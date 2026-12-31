// The graphics presets, made for an RTX 40 or 50 series card, and the city's look (a post-process volume over the whole map).
//   Fast:      ray-traced Lumen lit from its surface cache (City Sample has no distance fields for software Lumen), drawn from about 860 lines and
//              brought up to full size by TSR.
//   PS5:       (the default) about what a PS5 does with a game like this, aimed at a steady 30 frames a second or more: the same ray-traced light,
//              Nanite at full detail, High where Epic is hardly seen, a resolution that goes up and down with the load (720 to 1440 lines), V-sync,
//              less loaded in one frame, and detail taken off a step at a time when the game stays under 30 (SunsetCitySteady.h): how far things
//              are drawn when the processor is what is slow, how finely when it is the graphics card.
//   Ultra:     hardware ray-traced Lumen with hit lighting (real reflections in glass, wet streets and car paint), virtual shadow maps, a longer
//              view distance.
//   Cinematic: Ultra from 1440 lines and Cinematic settings, MegaLights (ray-traced shadows from every street lamp) where the engine has it.
// On a card with 8 GB or less (RTX 4060, 5060) each preset is trimmed to fit its memory.
// 9 or F10 in the game goes to the next one; the choice is remembered.
#pragma once

#include "CoreMinimal.h"

class APostProcessVolume;
class UWorld;
struct FPostProcessSettings;

// Whose settings for the camera win: the city's look, over it a room's, over that the light easing on the way through a door. (City Sample has one of
// its own at 1e18 that puts every colour back.)
namespace SunsetCityLook
{
	constexpr float City = 1.5e18f;
	constexpr float Room = 2.e18f;
	constexpr float Door = 2.1e18f;
}

struct SUNSETCITYGAME_API FSunsetCityGraphics
{
	enum { Fast = 0, Ultra = 1, Cinematic = 2, PS5 = 3, NumPresets = 4 };          // (as kept between games)
	static int32 Saved();
	static int32 Next(int32 Preset, bool bBack = false);
	static void Hold(float Seconds);                          // every frame: the PS5 graphics kept to 30 a second or more
	static bool SmallCard();                                  // 8 GB of graphics memory or less
	static bool LowMemory();                                  // 24 GB of memory or less (City Sample wants 32)
	static void Apply(UWorld* World, int32 Preset);          // and remembers it
	static void ApplySavedPreset(UWorld* World) { Apply(World, Saved()); }
	static const TCHAR* Name(int32 Preset);
	static void SpawnLook(UWorld* World);
	static const APostProcessVolume* CityVolume(const UWorld* World);          // City Sample's own volume that sets its camera's exposure, or none
	static float StreetBias(const UWorld* World);             // how much brighter than middle grey the street is drawn, in stops (sc.Bright)
	static float StreetMost(const UWorld* World);             // the brightest the street's camera takes it to be
	static int32 Now();                                       // the preset in force
	static bool SoftLamps();                                  // every lamp casts a soft shadow of its own (MegaLights): all but Fast
	static void Indoors(FPostProcessSettings& S, float WhiteKelvin);             // the camera's settings in a room: its light, its glass, its colours
	static void WhiteBalance(FPostProcessSettings& S, float Kelvin);             // what the camera takes for white (0: as the engine has it)
	static bool Grade(FPostProcessSettings& S, const TCHAR* Name, double Value);          // one of the camera's settings by its name, if this engine has it
};
