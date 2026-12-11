// The module. It is an input device module as well, so Unreal asks it once for its input device: the PS5 / PS4 controller (SunsetCityPad.cpp).
#include "SunsetCityPad.h"

#include "Features/IModularFeatures.h"
#include "IInputDevice.h"
#include "IInputDeviceModule.h"
#include "Modules/ModuleManager.h"

class FSunsetCityGameModule : public IInputDeviceModule
{
public:
	virtual void StartupModule() override
	{
		IInputDeviceModule::StartupModule();          // (offers this module to Unreal as one that makes an input device)
	}

	virtual void ShutdownModule() override
	{
		IModularFeatures::Get().UnregisterModularFeature(IInputDeviceModule::GetModularFeatureName(), this);
	}

	virtual TSharedPtr<IInputDevice> CreateInputDevice(const TSharedRef<FGenericApplicationMessageHandler>& InMessageHandler) override
	{
		return SunsetCityMakePad(InMessageHandler);
	}
};

IMPLEMENT_MODULE(FSunsetCityGameModule, SunsetCityGame)
