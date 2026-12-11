// Stand-in for Unreal's Features/IModularFeatures.h.
#pragma once
#include "CoreMinimal.h"
class IModularFeature { public: virtual ~IModularFeature() {} };
class IModularFeatures
{
public:
  static IModularFeatures& Get() { static IModularFeatures F; return F; }
  void RegisterModularFeature(const FName Type, IModularFeature* Feature) { (void)Type; (void)Feature; }
  void UnregisterModularFeature(const FName Type, IModularFeature* Feature) { (void)Type; (void)Feature; }
};
