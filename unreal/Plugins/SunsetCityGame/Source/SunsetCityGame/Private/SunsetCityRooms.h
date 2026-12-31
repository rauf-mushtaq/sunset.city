// What SunsetCityInteriors.cpp (the rooms), SunsetCityDoors.cpp (the doors on the city's buildings) and SunsetCityRobbery.cpp (what can be taken)
// share. The functions are in SunsetCityInteriors.cpp.
#pragma once

#include "CoreMinimal.h"
#include "SunsetCityInteriorData.h"
#include "SunsetCityPlaces.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
struct FHitResult;
struct FPostProcessSettings;

namespace SunsetRooms
{
	enum EPlace : int32 { Shop = SunsetPlaces::Shop, Home = SunsetPlaces::Home, Gym = SunsetPlaces::Gym, Garage = SunsetPlaces::Garage, Bank = SunsetPlaces::Bank,
		Liquor = SunsetPlaces::Liquor, Diner = SunsetPlaces::Diner, Jeweller = SunsetPlaces::Jeweller, Office = SunsetPlaces::Office, House = SunsetPlaces::House,
		NumPlaces = SunsetPlaces::NumPlaces };

	// What DoorPhase is: a fade (going in and out where a building has no door of its own, sleeping, the car taken out), or walking through a door.
	enum EDoorPhase : int32 { NoDoor = 0, FadeIn = 1, FadeOut = 2, FadeSleep = 3, FadeCar = 4, WalkIn = 5, WalkOut = 6, WalkWait = 7 };

	constexpr float WaitsFor = 12.f;          // (how long a place waits for the one who always works there to be made ready, before anybody will do)

	FString Str(const char* S);
	bool Is(const char* A, const char* B);
	FString Cash(int64 N);
	int32 RoomOf(int32 Place);                                    // the room for a place (-1: none)
	const char* KindOf(int32 Place);                              // "shop", "home"...
	const TCHAR* PlaceName(int32 Place);                          // "corner shop", "apartment"...
	FIntPoint CellOf(const FVector& P);
	const SunsetInteriorData::FSpot* FindSpot(const SunsetInteriorData::FRoom& R, const char* Kind);
	bool HasClerk(const SunsetInteriorData::FRoom& R);
	UMaterialInstanceDynamic* Tint(UMaterialInterface* Base, UObject* Outer, const FLinearColor& Color);
	bool WallLike(const FHitResult& Got, bool bTall, FString& Not);
	// The camera's exposure held near what a room was made for (Ev, in EV100), getting there this fast (stops a second).
	void RoomExposure(FPostProcessSettings& S, float Ev, float Speed);
}
