// The graphics presets, made for an RTX 40 or 50 series card, and the city's look (a post-process volume over the whole map).
//   0 Fast:      ray-traced Lumen lit from its surface cache (City Sample has no distance fields for software Lumen), Epic settings, rendered at 67% and brought up to full size by TSR.
//   1 Ultra:     (the default) hardware ray-traced Lumen with hit lighting (real reflections in glass, wet streets and car paint),
//                virtual shadow maps, Nanite at full detail, rendered at 75% and brought up by TSR.
//   2 Cinematic: Ultra at full resolution and Cinematic settings, MegaLights (ray-traced shadows from every street lamp) where the engine has it.
// On a card with 8 GB or less (RTX 4060, 5060) each preset is trimmed to fit its memory and the first start uses Fast.
// 9 or F10 in the game goes to the next one; the choice is remembered.
#pragma once

#include "CoreMinimal.h"

class UWorld;

struct SUNSETCITYGAME_API FSunsetCityGraphics
{
	static int32 Saved();
	static bool SmallCard();                                  // 8 GB of graphics memory or less
	static bool LowMemory();                                  // 24 GB of memory or less (City Sample wants 32)
	static void Apply(UWorld* World, int32 Preset);          // and remembers it
	static void ApplySavedPreset(UWorld* World) { Apply(World, Saved()); }
	static const TCHAR* Name(int32 Preset);
	static void SpawnLook(UWorld* World);
};
