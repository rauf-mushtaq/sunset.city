// The city's map: its streets, as City Sample's own traffic knows them (its zone graph), and one picture of the whole city painted from them
// (SunsetCityMapLogic.h does both; this is what gives it the streets and shows the picture).
//
//   The streets are read from the city as it is loaded. The picture is painted once, away from the game, half a minute at most after the start: the
//   streets over a photograph of the city from above, which the one-click script takes in Unreal's editor (Saved\SunsetCity\map, see map.txt
//   there). Without the photograph the land round the streets is worked out from the streets themselves.
#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

#include "SunsetCityMapLogic.h"

class UWorld;

struct FSunsetMap
{
	SunsetMap::FCity City;
	SunsetMap::FPicture Picture;          // (how it lies in the world; what is in it is the texture's)
	FSlateBrush Brush;
	bool bStreets = false, bPicture = false;

	// Every frame, the game paused or not (Real: how long it took).
	void Tick(UWorld* World, float Real);

private:
	struct FWork;
	TSharedPtr<FWork, ESPMode::ThreadSafe> Work;
	TStrongObjectPtr<UTexture2D> Texture;
	float Wait = 0.f;
	int32 Looks = 0;

	bool ReadStreets(UWorld* World);
	void StartPainting();
	void ShowPicture();
};
