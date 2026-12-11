// Stand-in for Unreal's Windows/WindowsHWrapper.h (windows.h the way Unreal includes it: wide characters, no min/max macros), for the MinGW check of the PS controller reader.
#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
