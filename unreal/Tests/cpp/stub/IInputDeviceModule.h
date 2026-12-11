// Stand-in for Unreal's IInputDeviceModule.h.
#pragma once
#include "CoreMinimal.h"
#include "Features/IModularFeatures.h"
#include "Modules/ModuleManager.h"
class IInputDevice;
class FGenericApplicationMessageHandler;
class IInputDeviceModule : public IModuleInterface, public IModularFeature
{
public:
  static FName GetModularFeatureName() { return FName{ "InputDevice" }; }
  virtual void StartupModule() override { IModularFeatures::Get().RegisterModularFeature(GetModularFeatureName(), this); }
  virtual TSharedPtr<IInputDevice> CreateInputDevice(const TSharedRef<FGenericApplicationMessageHandler>& InMessageHandler) = 0;
};
