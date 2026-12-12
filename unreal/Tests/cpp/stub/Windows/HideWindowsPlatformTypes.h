// Stand-in for Unreal's Windows/HideWindowsPlatformTypes.h. Like Unreal's, it takes back the Windows names that clash with Unreal's own, TRUE and
// FALSE among them (a build on Windows stopped at TRUE and FALSE used after it), so the MinGW check fails where Unreal's build would.
#pragma once
#undef TRUE
#undef FALSE
#undef INT
#undef UINT
#undef DWORD
#undef FLOAT
