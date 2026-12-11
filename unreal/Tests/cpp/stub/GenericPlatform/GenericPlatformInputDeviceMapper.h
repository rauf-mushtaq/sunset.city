// Stand-in for Unreal's GenericPlatform/GenericPlatformInputDeviceMapper.h (the calls SunsetCityPad.cpp makes).
#pragma once
#include "GenericPlatform/GenericApplicationMessageHandler.h"
enum class EInputDeviceConnectionState : uint8 { Invalid, Unknown, Disconnected, Connected };
class IPlatformInputDeviceMapper
{
public:
  static IPlatformInputDeviceMapper& Get() { static IPlatformInputDeviceMapper M; return M; }
  virtual ~IPlatformInputDeviceMapper() {}
  virtual bool RemapControllerIdToPlatformUserAndDevice(int32 ControllerId, FPlatformUserId& InOutUserId, FInputDeviceId& OutInputDeviceId)
  { InOutUserId.InternalId = ControllerId; OutInputDeviceId.InternalId = ControllerId; return true; }
  virtual bool Internal_MapInputDeviceToUser(FInputDeviceId DeviceId, FPlatformUserId UserId, EInputDeviceConnectionState ConnectionState)
  { (void)DeviceId; (void)UserId; (void)ConnectionState; return true; }
};
