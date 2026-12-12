// Stand-in for Unreal's Framework/Application/SlateApplication.h (the one call SunsetCityPad.cpp makes off Windows).
#pragma once
#include "CoreMinimal.h"
#include "GenericPlatform/IInputInterface.h"
class FSlateApplication
{
public:
  static bool IsInitialized() { return true; }
  static FSlateApplication& Get() { static FSlateApplication App; return App; }
  IInputInterface* GetInputInterface() const { static IInputInterface Input; return &Input; }
};
