// Stand-in for Unreal's Modules/ModuleManager.h.
#pragma once
#include "CoreMinimal.h"
class IModuleInterface { public: virtual ~IModuleInterface() {} virtual void StartupModule() {} virtual void ShutdownModule() {} };
#define IMPLEMENT_MODULE(Class, Name) static Class GModule_##Name;
