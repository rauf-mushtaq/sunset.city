// A PS5 or PS4 controller as an ordinary gamepad (see SunsetCityPadHid.h for why Unreal needs this). The module (SunsetCityGameModule.cpp) gives
// Unreal the input device made here; Unreal then ticks it with its own controllers, every frame, in the game and in the editor.
#pragma once

#include "CoreMinimal.h"

class IInputDevice;
class FGenericApplicationMessageHandler;

TSharedPtr<IInputDevice> SunsetCityMakePad(const TSharedRef<FGenericApplicationMessageHandler>& MessageHandler);

// What happened to the controller since the last call ("PS5 controller connected (USB)", ...), or empty: shown by the game, on the game thread.
FString SunsetCityTakePadNote();
