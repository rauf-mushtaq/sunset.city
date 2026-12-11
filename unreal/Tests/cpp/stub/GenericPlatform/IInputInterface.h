// Stand-in for Unreal's GenericPlatform/IInputInterface.h (force feedback).
#pragma once
#include "CoreMinimal.h"
enum class FForceFeedbackChannelType { LEFT_LARGE, LEFT_SMALL, RIGHT_LARGE, RIGHT_SMALL };
struct FForceFeedbackValues { float LeftLarge = 0.f, LeftSmall = 0.f, RightLarge = 0.f, RightSmall = 0.f; };
struct FInputDeviceProperty;
