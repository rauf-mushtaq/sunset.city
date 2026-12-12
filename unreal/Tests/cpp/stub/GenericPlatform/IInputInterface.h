// Stand-in for Unreal's GenericPlatform/IInputInterface.h (force feedback, and the device properties SunsetCityPad.cpp sets off Windows: the light
// bar's colour and the trigger effects, with Unreal's own member names, "Strengh" too).
#pragma once
#include "CoreMinimal.h"
enum class FForceFeedbackChannelType { LEFT_LARGE, LEFT_SMALL, RIGHT_LARGE, RIGHT_SMALL };
struct FForceFeedbackValues { float LeftLarge = 0.f, LeftSmall = 0.f, RightLarge = 0.f, RightSmall = 0.f; };
struct FInputDeviceProperty { FName Name; virtual ~FInputDeviceProperty() {} };
struct FInputDeviceLightColorProperty : FInputDeviceProperty { bool bEnable = true; FColor Color; };
enum class EInputDeviceTriggerMask : uint8 { None = 0, Left = 1, Right = 2, All = 3 };
struct FInputDeviceTriggerResetProperty : FInputDeviceProperty { EInputDeviceTriggerMask AffectedTriggers = EInputDeviceTriggerMask::None; };
struct FInputDeviceTriggerFeedbackProperty : FInputDeviceProperty { EInputDeviceTriggerMask AffectedTriggers = EInputDeviceTriggerMask::None; int32 Position = 0; int32 Strengh = 0; };
class IInputInterface
{
public:
  virtual ~IInputInterface() {}
  virtual void SetDeviceProperty(int32 ControllerId, const FInputDeviceProperty* Property) { (void)ControllerId; (void)Property; }
};
