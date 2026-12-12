// Builds the PS controller reader's Windows part (finding the controller, opening it, reading, vibrating) against Windows' own headers and libraries
// (MinGW's): tests/unrealcode.mjs only compiles and links this, it does not run it (there is no Windows or controller on the build server).
#include "SunsetCityPadHid.h"
#include "Windows/WindowsHWrapper.h"

#include <cstdio>

int main()
{
	const bool bXbox = SunsetPad::AnyXInputPad();
	const std::vector<std::wstring> Paths = SunsetPad::FindPads();
	std::printf("Xbox-style controller: %s; PS controllers: %d\n", bXbox ? "yes" : "no", int(Paths.size()));
	for (const std::wstring& Path : Paths)
	{
		SunsetPad::FHidPad Pad;
		if (!Pad.Open(Path)) continue;
		SunsetPad::FState State;
		Pad.Rumble(255, 64);
		SunsetPad::FLook Look;
		Look.R = 255; Look.G = 80;
		Look.R2.Kind = SunsetPad::ETrigger::Weapon; Look.R2.Start = 4; Look.R2.End = 6; Look.R2.Strength = 5;
		Pad.SetLook(Look);
		for (int Frame = 0; Frame < 300 && Pad.Poll(State) >= 0; ++Frame) Sleep(10);
		std::printf("left stick %.2f %.2f, buttons %08x\n", double(State.LX), double(State.LY), unsigned(State.Buttons));
		Pad.Close();
	}
	return 0;
}
