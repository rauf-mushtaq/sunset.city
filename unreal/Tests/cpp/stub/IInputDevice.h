// Stand-in for Unreal's IInputDevice.h (Unreal 5.x).
#pragma once
#include "CoreMinimal.h"
#include "GenericPlatform/IInputInterface.h"
class FGenericApplicationMessageHandler;
class IInputDevice
{
public:
  virtual ~IInputDevice() {}
  virtual void Tick(float DeltaTime) = 0;
  virtual void SendControllerEvents() = 0;
  virtual void SetMessageHandler(const TSharedRef<FGenericApplicationMessageHandler>& InMessageHandler) = 0;
  virtual bool Exec(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar) = 0;
  virtual void SetChannelValue(int32 ControllerId, FForceFeedbackChannelType ChannelType, float Value) = 0;
  virtual void SetChannelValues(int32 ControllerId, const FForceFeedbackValues& Values) = 0;
  virtual bool SupportsForceFeedback(int32 ControllerId) { (void)ControllerId; return true; }
  virtual void ResetLightColor(int32 ControllerId) { (void)ControllerId; }
  virtual void SetDeviceProperty(int32 ControllerId, const FInputDeviceProperty* Property) { (void)ControllerId; (void)Property; }
  virtual bool IsGamepadAttached() const { return false; }
};
