// The PS controller reader (SunsetCityPadHid.cpp), without Windows or a controller: reports laid out the way a PS5 / PS4 controller sends them
// (the layouts SDL's and Linux's drivers read), read back; the keys Unreal is told about; the vibration reports and their CRC.
#include "SunsetCityPadHid.h"

#include <cstdio>
#include <cmath>

using namespace SunsetPad;

static int Failed = 0;
static void Check(const char* Name, bool bOk)
{
	if (!bOk) Failed++;
	std::printf("%s %s\n", bOk ? "  ok  " : "  FAIL", Name);
}
static bool Near(float A, float B) { return std::fabs(A - B) < 0.01f; }

// Fills the short layout (sticks, buttons, triggers) at At.
static void Short(uint8* D, int At, uint8 LX, uint8 LY, uint8 RX, uint8 RY, uint8 B0, uint8 B1, uint8 B2, uint8 L2, uint8 R2)
{
	D[At] = LX; D[At + 1] = LY; D[At + 2] = RX; D[At + 3] = RY; D[At + 4] = B0; D[At + 5] = B1; D[At + 6] = B2; D[At + 7] = L2; D[At + 8] = R2;
}
// Fills the full layout (sticks, triggers, counter, buttons) at At.
static void Full(uint8* D, int At, uint8 LX, uint8 LY, uint8 RX, uint8 RY, uint8 B0, uint8 B1, uint8 B2, uint8 L2, uint8 R2)
{
	D[At] = LX; D[At + 1] = LY; D[At + 2] = RX; D[At + 3] = RY; D[At + 4] = L2; D[At + 5] = R2; D[At + 6] = 0x5A; D[At + 7] = B0; D[At + 8] = B1; D[At + 9] = B2;
}

// The test press: left stick right and up, right stick down, R2 all the way, the d-pad right, Cross, L1, Create and PS.
static bool IsTestPress(const FState& S)
{
	return Near(S.LX, 1.f) && Near(S.LY, 1.f) && Near(S.RX, 0.f) && Near(S.RY, -1.f) && Near(S.L2, 0.f) && Near(S.R2, 1.f)
		&& S.Buttons == (Right | Cross | L1 | Create | PS);
}

int main()
{
	// --- which controller
	Check("DualSense, DualSense Edge, DualShock 4 (both) and its adapter are known by their ids; an Xbox pad and a PS3 pad are not",
		KindOf(0x054C, 0x0CE6) == EKind::DualSense && KindOf(0x054C, 0x0DF2) == EKind::DualSense && KindOf(0x054C, 0x05C4) == EKind::DualShock4
		&& KindOf(0x054C, 0x09CC) == EKind::DualShock4 && KindOf(0x054C, 0x0BA0) == EKind::DualShock4 && KindOf(0x045E, 0x02EA) == EKind::None
		&& KindOf(0x054C, 0x0268) == EKind::None);
	Check("a USB device path and a Bluetooth one are read (any case); others are not",
		KindFromPath(L"\\\\?\\hid#vid_054c&pid_0ce6&mi_03#7&1a2b3c4d&0&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}") == EKind::DualSense
		&& KindFromPath(L"\\\\?\\hid#{00001124-0000-1000-8000-00805f9b34fb}_vid&0002054c_pid&0ce6#9&2b3c4d5e&0&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}") == EKind::DualSense
		&& KindFromPath(L"\\\\?\\HID#VID_054C&PID_09CC&MI_03#8&ABC&0&0000#{4D1E55B2-F16F-11CF-88CB-001111000030}") == EKind::DualShock4
		&& KindFromPath(L"\\\\?\\hid#vid_045e&pid_02ea&ig_00#8&abc&0&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}") == EKind::None
		&& KindFromPath(L"\\\\?\\hid#vid_054c&pid_0268#8&abc&0&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}") == EKind::None);

	// --- reports: the same press in each layout
	{
		uint8 D[64] = {}; D[0] = 0x01;
		Full(D, 1, 255, 0, 128, 255, 0x22, 0x11, 0x01, 0, 255);
		FState S; const bool bOk = Parse(EKind::DualSense, false, D, 64, S);
		Check("PS5 by USB (report 0x01, 64 bytes): sticks, triggers, d-pad and buttons", bOk && IsTestPress(S));
	}
	{
		uint8 D[78] = {}; D[0] = 0x31; D[1] = 0x40;
		Full(D, 2, 255, 0, 128, 255, 0x22, 0x11, 0x01, 0, 255);
		FState S; const bool bOk = Parse(EKind::DualSense, true, D, 78, S);
		Check("PS5 by Bluetooth, its full report (0x31, one byte further on)", bOk && IsTestPress(S));
	}
	{
		uint8 D[78] = {}; D[0] = 0x01;
		Short(D, 1, 255, 0, 128, 255, 0x22, 0x11, 0x01, 0, 255);
		FState S; const bool bOk = Parse(EKind::DualSense, true, D, 78, S);
		Check("PS5 by Bluetooth before its full report (0x01, the short layout, padded by Windows)", bOk && IsTestPress(S));
	}
	{
		uint8 D[64] = {}; D[0] = 0x01;
		Short(D, 1, 255, 0, 128, 255, 0x22, 0x11, 0x01, 0, 255);
		FState S; const bool bOk = Parse(EKind::DualShock4, false, D, 64, S);
		Check("PS4 by USB (0x01, the short layout)", bOk && IsTestPress(S));
	}
	{
		uint8 D[78] = {}; D[0] = 0x11; D[1] = 0xC0;
		Short(D, 3, 255, 0, 128, 255, 0x22, 0x11, 0x01, 0, 255);
		FState S; const bool bOk = Parse(EKind::DualShock4, true, D, 78, S);
		Check("PS4 by Bluetooth (0x11, two bytes further on)", bOk && IsTestPress(S));
	}
	{
		uint8 D[64] = {}; D[0] = 0x01;
		Full(D, 1, 128, 128, 128, 128, 0x08 | 0x10 | 0x40 | 0x80, 0x02 | 0x20 | 0x40 | 0x80, 0x02, 0, 0);
		FState S; Parse(EKind::DualSense, false, D, 64, S);
		Check("the rest: no d-pad (8), Square Circle Triangle, R1 Options L3 R3, the touchpad's click; sticks centred",
			S.Buttons == (Square | Circle | Triangle | R1 | Options | L3 | R3 | Touchpad) && Near(S.LX, 0.f) && Near(S.LY, 0.f));
		const uint8 Hats[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
		const uint32 Want[8] = { Up, Up | Right, Right, Right | Down, Down, Down | Left, Left, Left | Up };
		bool bHats = true;
		for (int i = 0; i < 8; ++i) { D[8] = Hats[i]; Parse(EKind::DualSense, false, D, 64, S); bHats = bHats && (S.Buttons & (Up | Down | Left | Right)) == Want[i]; }
		Check("the d-pad's eight directions", bHats);
		D[8] = 0x08; D[9] = 0x04; D[5] = 0;
		Parse(EKind::DualSense, false, D, 64, S);
		Check("a trigger that says pressed with no analog value counts as all the way", Near(S.L2, 1.f));
	}
	{
		uint8 D[64] = {}; D[0] = 0x05;
		FState S; S.LX = 0.5f;
		const bool bOther = Parse(EKind::DualSense, false, D, 64, S);
		D[0] = 0x01;
		const bool bShort = Parse(EKind::DualSense, false, D, 9, S);
		const bool bNone = Parse(EKind::None, false, D, 64, S);
		Check("another report, one too short, or no controller: not read, and the last state is left as it was", !bOther && !bShort && !bNone && Near(S.LX, 0.5f));
	}

	// --- the keys Unreal is told about
	{
		FState S; S.LY = 0.2f; S.LX = -0.3f; S.RX = 0.27f; S.RY = -0.25f; S.L2 = 0.1f; S.R2 = 0.2f; S.Buttons = Touchpad | Down;
		const uint32 K = KeysDown(S);
		const uint32 Want = (1u << KSpecialLeft) | (1u << KDPadDown) | (1u << KLeftStickLeft) | (1u << KRightStickRight) | (1u << KRightTrigger);
		Check("stick and trigger buttons at Unreal's XInput thresholds; the touchpad's click is Create (back)", K == Want);
		FState Press; Press.LX = 1.f; Press.LY = 1.f; Press.RY = -1.f; Press.R2 = 1.f; Press.Buttons = Right | Cross | L1 | Create | PS;
		const uint32 K2 = KeysDown(Press);
		const uint32 Want2 = (1u << KFaceBottom) | (1u << KLeftShoulder) | (1u << KSpecialLeft) | (1u << KDPadRight) | (1u << KRightTrigger)
			| (1u << KLeftStickUp) | (1u << KLeftStickRight) | (1u << KRightStickDown);
		Check("the test press gives Cross (face button bottom), L1, Create, d-pad right, R2, left stick up and right, right stick down", K2 == Want2);
		Check("nothing held gives no keys", KeysDown(FState()) == 0);
	}

	// --- vibration
	{
		const uint8 Digits[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
		Check("CRC-32 of \"123456789\" is CBF43926 (the zlib one), and it chains", Crc32(0, Digits, 9) == 0xCBF43926u && Crc32(Crc32(0, Digits, 4), Digits + 4, 5) == 0xCBF43926u);
		uint8 R[80];
		const uint8 A2 = 0xA2;
		auto CrcOk = [&](int Len) { const uint32 C = Crc32(Crc32(0, &A2, 1), R, Len - 4); return R[Len - 4] == uint8(C) && R[Len - 3] == uint8(C >> 8) && R[Len - 2] == uint8(C >> 16) && R[Len - 1] == uint8(C >> 24); };
		int Len = MakeRumble(EKind::DualSense, false, 200, 50, R, 80);
		Check("PS5 by USB: report 0x02, 48 bytes, rumble flags 0x03, light then heavy motor", Len == 48 && R[0] == 0x02 && R[1] == 0x03 && R[3] == 50 && R[4] == 200);
		Len = MakeRumble(EKind::DualSense, true, 200, 50, R, 80);
		Check("PS5 by Bluetooth: report 0x31, 78 bytes, tag 0x10, the same at byte 3, ending in its CRC", Len == 78 && R[0] == 0x31 && R[2] == 0x10 && R[3] == 0x03 && R[5] == 50 && R[6] == 200 && CrcOk(78));
		Len = MakeRumble(EKind::DualShock4, false, 200, 50, R, 80);
		Check("PS4 by USB: report 0x05, 32 bytes, motors only (the light bar left alone)", Len == 32 && R[0] == 0x05 && R[1] == 0x01 && R[4] == 50 && R[5] == 200 && R[6] == 0);
		Len = MakeRumble(EKind::DualShock4, true, 200, 50, R, 80);
		Check("PS4 by Bluetooth: report 0x11, 78 bytes, ending in its CRC", Len == 78 && R[0] == 0x11 && R[1] == 0xC4 && R[3] == 0x01 && R[6] == 50 && R[7] == 200 && CrcOk(78));
		Check("no controller, or too small a buffer: nothing", MakeRumble(EKind::None, false, 1, 1, R, 80) == 0 && MakeRumble(EKind::DualSense, false, 1, 1, R, 40) == 0);
	}

	// --- the PS5 controller's trigger effects (bytes as in the DualSense community's notes on Sony's own effects)
	{
		uint8 T[11];
		auto Is = [&T](std::initializer_list<int> Want) { int i = 0; for (int V : Want) if (T[i++] != uint8(V)) return false; return true; };
		auto Make = [](ETrigger Kind, uint8 Start, uint8 End, uint8 Strength, uint8 Frequency) { FTrigger F; F.Kind = Kind; F.Start = Start; F.End = End; F.Strength = Strength; F.Frequency = Frequency; return F; };
		bool bOk = MakeTrigger(FTrigger(), T);
		Check("off: 0x05 then nothing", bOk && Is({ 0x05, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }));
		bOk = MakeTrigger(Make(ETrigger::Feedback, 2, 0, 3, 0), T);
		Check("push-back from step 2, strength 3: 0x21, steps 2-9 (0x03FC), 3 bits of 2 per step", bOk && Is({ 0x21, 0xFC, 0x03, 0x80, 0x24, 0x49, 0x12, 0, 0, 0, 0 }));
		bOk = MakeTrigger(Make(ETrigger::Feedback, 0, 0, 8, 0), T);
		Check("push-back all the way, as hard as it goes", bOk && Is({ 0x21, 0xFF, 0x03, 0xFF, 0xFF, 0xFF, 0x3F, 0, 0, 0, 0 }));
		bOk = MakeTrigger(Make(ETrigger::Weapon, 4, 6, 5, 0), T);
		Check("a gun's trigger from step 4, giving way at 6, strength 5: 0x25, the two steps (0x0050), strength - 1", bOk && Is({ 0x25, 0x50, 0x00, 4, 0, 0, 0, 0, 0, 0, 0 }));
		bOk = MakeTrigger(Make(ETrigger::Vibration, 3, 0, 5, 14), T);
		Check("buzzing from step 3, strength 5, 14 a second: 0x26, steps 3-9, 3 bits of 4 per step, the frequency at [9]", bOk && Is({ 0x26, 0xF8, 0x03, 0x00, 0x48, 0x92, 0x24, 0, 0, 14, 0 }));
		const bool bBad = !MakeTrigger(Make(ETrigger::Weapon, 1, 6, 5, 0), T) && !MakeTrigger(Make(ETrigger::Weapon, 4, 4, 5, 0), T) && !MakeTrigger(Make(ETrigger::Weapon, 4, 9, 5, 0), T)
			&& !MakeTrigger(Make(ETrigger::Feedback, 10, 0, 3, 0), T) && !MakeTrigger(Make(ETrigger::Feedback, 2, 0, 9, 0), T) && !MakeTrigger(Make(ETrigger::Vibration, 3, 0, 5, 0), T);
		Check("out of range (a gun's trigger starting before 2, ending where it starts or past 8; step 10; strength 9; no frequency): refused, and left off",
			bBad && T[0] == 0x05 && T[1] == 0);
	}

	// --- the light bar, player lights and triggers in the output report
	{
		uint8 R[80];
		const uint8 A2 = 0xA2;
		auto CrcOk = [&](int Len) { const uint32 C = Crc32(Crc32(0, &A2, 1), R, Len - 4); return R[Len - 4] == uint8(C) && R[Len - 3] == uint8(C >> 8) && R[Len - 2] == uint8(C >> 16) && R[Len - 1] == uint8(C >> 24); };
		FLook L;
		L.R = 255; L.G = 80; L.B = 10; L.PlayerLights = 0x07;
		L.R2.Kind = ETrigger::Weapon; L.R2.Start = 4; L.R2.End = 6; L.R2.Strength = 5;
		L.L2.Kind = ETrigger::Feedback; L.L2.Start = 2; L.L2.Strength = 3;
		int Len = MakeOutput(EKind::DualSense, false, 0, 100, 20, &L, R, 80);
		Check("PS5 by USB: flags 0x0F (motors and both triggers) and 0x14 (light bar, player lights); the motors where they were",
			Len == 48 && R[0] == 0x02 && R[1] == 0x0F && R[2] == 0x14 && R[3] == 20 && R[4] == 100);
		Check("PS5 by USB: the right trigger's effect at byte 11, the left's at 22", R[11] == 0x25 && R[12] == 0x50 && R[14] == 4 && R[22] == 0x21 && R[23] == 0xFC && R[24] == 0x03);
		Check("PS5 by USB: player lights at byte 44, the colour at 45-47, nothing touched in between", R[44] == 0x07 && R[45] == 255 && R[46] == 80 && R[47] == 10 && R[39] == 0 && R[42] == 0);
		Len = MakeOutput(EKind::DualSense, true, 5, 100, 20, &L, R, 80);
		Check("PS5 by Bluetooth: the same two bytes further on, the report count in the top four bits of byte 1, ending in its CRC",
			Len == 78 && R[0] == 0x31 && R[1] == 0x50 && R[2] == 0x10 && R[3] == 0x0F && R[4] == 0x14 && R[13] == 0x25 && R[24] == 0x21 && R[46] == 0x07 && R[47] == 255 && R[49] == 10 && CrcOk(78));
		Len = MakeOutput(EKind::DualShock4, false, 0, 100, 20, &L, R, 80);
		Check("PS4 by USB: flags 0x03 (motors and light bar), the colour at 6-8 (no triggers or player lights to set)",
			Len == 32 && R[0] == 0x05 && R[1] == 0x03 && R[4] == 20 && R[5] == 100 && R[6] == 255 && R[7] == 80 && R[8] == 10);
		Len = MakeOutput(EKind::DualShock4, true, 0, 100, 20, &L, R, 80);
		Check("PS4 by Bluetooth: flags 0x03 at byte 3, the colour at 8-10, ending in its CRC", Len == 78 && R[3] == 0x03 && R[6] == 20 && R[7] == 100 && R[8] == 255 && R[9] == 80 && R[10] == 10 && CrcOk(78));
		Len = MakeLightTakeover(EKind::DualSense, false, 0, R, 80);
		Check("PS5: taking the light bar over from its start-up light: flag 0x02 at byte 39, fade-out 0x02 at 42, nothing else asked for",
			Len == 48 && R[0] == 0x02 && R[1] == 0 && R[2] == 0 && R[39] == 0x02 && R[42] == 0x02 && R[45] == 0);
		Len = MakeLightTakeover(EKind::DualSense, true, 1, R, 80);
		Check("the same by Bluetooth, with its CRC; a PS4 controller needs none", Len == 78 && R[1] == 0x10 && R[41] == 0x02 && R[44] == 0x02 && CrcOk(78) && MakeLightTakeover(EKind::DualShock4, false, 0, R, 80) == 0);
	}

	if (Failed) std::printf("%d failed\n", Failed);
	return Failed ? 1 : 0;
}
