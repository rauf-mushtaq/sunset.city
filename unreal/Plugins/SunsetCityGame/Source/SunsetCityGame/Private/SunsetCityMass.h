// City Sample's own crowd and traffic, from underneath: its people and cars are entries in a table (Unreal's Mass), and the ones near you are
// also actors. What the actor cannot say for itself is asked, or told, here (SunsetCityMass.cpp).
#pragma once

#include "CoreMinimal.h"

class AActor;
class UWorld;

namespace SunsetMass
{
	// Nobody sits at the wheel of this car any more (City Sample draws whoever drives it as a mesh of its own, whatever has become of the car).
	void NoDriver(UWorld* World, const AActor* Car);

	// Someone of the crowd is the crowd's no longer (someone else stands where they stood: SunsetCityHurt.cpp): their entry goes, and City Sample takes
	// the actor back to use for another. False: they were not the crowd's.
	bool LetGo(UWorld* World, const AActor* Person);
}
