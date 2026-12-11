// Stand-in for Unreal's GenericPlatform/GenericApplicationMessageHandler.h (the controller part, as in Unreal 5.1 and later).
#pragma once
#include "CoreMinimal.h"
struct FPlatformUserId { int32 InternalId = -1; };
struct FInputDeviceId { int32 InternalId = -1; };
#define PLATFORMUSERID_NONE FPlatformUserId()
#define INPUTDEVICEID_NONE FInputDeviceId()
struct FGamepadKeyNames
{
  typedef FName Type;
  static const FName LeftAnalogX, LeftAnalogY, RightAnalogX, RightAnalogY, LeftTriggerAnalog, RightTriggerAnalog, LeftThumb, RightThumb,
    SpecialLeft, SpecialRight, FaceButtonBottom, FaceButtonRight, FaceButtonLeft, FaceButtonTop, LeftShoulder, RightShoulder,
    LeftTriggerThreshold, RightTriggerThreshold, DPadUp, DPadDown, DPadRight, DPadLeft, LeftStickUp, LeftStickDown, LeftStickRight,
    LeftStickLeft, RightStickUp, RightStickDown, RightStickRight, RightStickLeft;
};
class FGenericApplicationMessageHandler
{
public:
  virtual ~FGenericApplicationMessageHandler() {}
  virtual bool OnControllerAnalog(FGamepadKeyNames::Type KeyName, FPlatformUserId PlatformUserId, FInputDeviceId InputDeviceId, float AnalogValue) { (void)KeyName; (void)PlatformUserId; (void)InputDeviceId; (void)AnalogValue; return false; }
  virtual bool OnControllerButtonPressed(FGamepadKeyNames::Type KeyName, FPlatformUserId PlatformUserId, FInputDeviceId InputDeviceId, bool IsRepeat) { (void)KeyName; (void)PlatformUserId; (void)InputDeviceId; (void)IsRepeat; return false; }
  virtual bool OnControllerButtonReleased(FGamepadKeyNames::Type KeyName, FPlatformUserId PlatformUserId, FInputDeviceId InputDeviceId, bool IsRepeat) { (void)KeyName; (void)PlatformUserId; (void)InputDeviceId; (void)IsRepeat; return false; }
};
