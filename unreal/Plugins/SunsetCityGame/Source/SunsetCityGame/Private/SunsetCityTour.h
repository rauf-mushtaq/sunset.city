// A list of things for the game to do on its own and photograph, for whoever works on it (never while playing): see SunsetCityTour.cpp.
#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "SunsetCityStudio.h"
#include "UObject/WeakObjectPtr.h"

class ACameraActor;

struct FSunsetTourKey
{
	FKey Key;
	float Left = 0.f;            // (seconds until it is let go of)
	float Push = 0.f;            // (a stick or a trigger: how far, sent every frame; 0: a key)
};

struct FSunsetTour
{
	TArray<FString> Lines;       // what is still to do, in order
	int32 At = 0;
	FString Folder;              // where the pictures go
	FString LiveFile;            // -SunsetLive=<file>: done again each time the file changes, until it says quit or nobody has changed it for a while
	FDateTime LiveStamp;
	float LiveIdle = 0.f;
	float Clock = 0.f, Wait = 0.f;
	float ReadyFor = 0.f, ReadyMost = 0.f, Calm = 0.f;          // (waiting for shaders, textures and meshes to be ready)
	bool bShot = false;          // (a picture asked for, not taken yet)
	FString ShotName;
	TArray<FSunsetTourKey> Held;
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<AActor> Shown;          // (a mesh shown on its own, up in the air)
	TArray<TWeakObjectPtr<AActor>> Put;    // (whoever was put there to be looked at, the last one last)
	TWeakObjectPtr<AActor> Who;            // (whoever was hit last)
	// a page of pictures: each shot goes on it, small, as well as in a file of its own
	FString Sheet;
	int32 SheetCols = 3, SheetWide = 640;
	TArray<TArray<FColor>> Cells;
	TArray<FIntPoint> CellSize;
	// the frame rate over a while
	FString Rate;
	float RateLeft = 0.f, RateSum = 0.f, RateWorst = 0.f, RateGame = 0.f, RateDraw = 0.f, RateGpu = 0.f;
	TArray<float> RateAll;
	int32 RoomTried = -1;        // (the room asked for that was made ready once already)
	bool bAims = false;          // (the player aims where they look, whatever the tour's camera looks at)
	FSunsetStudio Studio;        // lamps, a backdrop, and people cut out in front of it
	bool bQuit = false;
};
