// A PlayStation controller (PS5 DualSense, DualSense Edge, PS4 DualShock 4) read straight from Windows, by USB or Bluetooth, with no other program.
// Unreal on Windows only hears Xbox (XInput) controllers, so on its own it never sees a PS5 controller; this reads the controller's own reports
// (the same layout SDL and Linux's hid-playstation read) and SunsetCityPad.cpp hands them to Unreal as an ordinary gamepad.
//
// Plain C++ apart from the Windows calls (which only build on Windows), so tests/unrealcode.mjs can compile the report reading with g++ and test it,
// and the Windows part with MinGW when it is there.
#pragma once

#include "CoreMinimal.h"

#include <string>
#include <vector>

namespace SunsetPad
{
	enum class EKind : uint8 { None, DualSense, DualShock4 };

	// The controller's buttons, as read from a report.
	enum EButton : uint32
	{
		Cross = 1u << 0, Circle = 1u << 1, Square = 1u << 2, Triangle = 1u << 3,
		L1 = 1u << 4, R1 = 1u << 5, L3 = 1u << 6, R3 = 1u << 7,
		Create = 1u << 8, Options = 1u << 9, PS = 1u << 10, Touchpad = 1u << 11,
		Up = 1u << 12, Down = 1u << 13, Left = 1u << 14, Right = 1u << 15,
	};

	// Sticks -1..1 (up is +), triggers 0..1.
	struct FState
	{
		float LX = 0.f, LY = 0.f, RX = 0.f, RY = 0.f, L2 = 0.f, R2 = 0.f;
		uint32 Buttons = 0;
	};

	// The gamepad buttons Unreal is told about, in this order (SunsetCityPad.cpp gives each its FGamepadKeyNames name). The trigger and stick ones are
	// worked out from the axes the way Unreal's own XInput reading does, so menus that look for "left stick up" work too.
	enum EKey : int32
	{
		KFaceBottom, KFaceRight, KFaceLeft, KFaceTop, KLeftShoulder, KRightShoulder, KLeftThumb, KRightThumb, KSpecialLeft, KSpecialRight,
		KDPadUp, KDPadDown, KDPadLeft, KDPadRight, KLeftTrigger, KRightTrigger,
		KLeftStickUp, KLeftStickDown, KLeftStickLeft, KLeftStickRight, KRightStickUp, KRightStickDown, KRightStickLeft, KRightStickRight,
		KNum
	};

	// Which controller a USB vendor and product id are (None if not one of these).
	EKind KindOf(uint32 Vendor, uint32 Product);
	// The same from a Windows device path: "...vid_054c&pid_0ce6..." (USB) or "..._vid&0002054c_pid&0ce6..." (Bluetooth).
	EKind KindFromPath(const std::wstring& Path);
	// Reads one input report (Data[0] is its report id) into Out. False (Out untouched) if it is not a report this knows or it is too short.
	bool Parse(EKind Kind, bool bBluetooth, const uint8* Data, int32 Len, FState& Out);
	// The keys (bit i is EKey i) that are down in S.
	uint32 KeysDown(const FState& S);
	// One adaptive trigger's push-back (PS5 controller only): the controller's own effects, the ones PS5 games use.
	//   Feedback: pushes back from Start (0..9, of ten steps down the pull) to the bottom, with Strength (1..8).
	//   Weapon: stiff from Start (2..7) and gives way with a click at End (Start+1..8), like a gun's trigger; Strength 1..8.
	//   Vibration: buzzes from Start (0..9) to the bottom, Strength (1..8) hard, Frequency times a second.
	enum class ETrigger : uint8 { Off, Feedback, Weapon, Vibration };
	struct FTrigger
	{
		ETrigger Kind = ETrigger::Off;
		uint8 Start = 0, End = 0, Strength = 0, Frequency = 0;
		bool operator==(const FTrigger& O) const { return Kind == O.Kind && Start == O.Start && End == O.End && Strength == O.Strength && Frequency == O.Frequency; }
		bool operator!=(const FTrigger& O) const { return !(*this == O); }
	};
	// What the controller shows and how its triggers feel: the light bar's colour (a PS4 controller's too), the PS5 controller's player lights
	// under the touchpad (bit 2, 0x04, is the middle one: player 1) and its two triggers.
	struct FLook
	{
		uint8 R = 0, G = 0, B = 0, PlayerLights = 0x04;
		FTrigger L2, R2;
		bool operator==(const FLook& O) const { return R == O.R && G == O.G && B == O.B && PlayerLights == O.PlayerLights && L2 == O.L2 && R2 == O.R2; }
		bool operator!=(const FLook& O) const { return !(*this == O); }
	};

	// A trigger effect's 11 bytes, as the PS5 controller takes them. False, and Out made "off", if a number is out of its range.
	bool MakeTrigger(const FTrigger& T, uint8* Out11);
	// The output report that sets the two vibration motors (0..255) and, given Look, the light bar, player lights and triggers too (without it they
	// are left as they are): written to Out (OutSize at least 78), returns its length (0 if it cannot). Seq counts the reports sent (0..15: a PS5
	// controller by Bluetooth wants it).
	int32 MakeOutput(EKind Kind, bool bBluetooth, uint8 Seq, uint8 Heavy, uint8 Light, const FLook* Look, uint8* Out, int32 OutSize);
	// The same with the motors only.
	int32 MakeRumble(EKind Kind, bool bBluetooth, uint8 Heavy, uint8 Light, uint8* Out, int32 OutSize);
	// A PS5 controller's light bar runs its own blue start-up light until it is told to stop: this report fades that out, so the game's colour
	// shows. Sent once, before the first colour (Linux's own driver does the same). 0 for a PS4 controller, which needs nothing.
	int32 MakeLightTakeover(EKind Kind, bool bBluetooth, uint8 Seq, uint8* Out, int32 OutSize);
	// CRC-32 (the zlib one), which Bluetooth output reports end with. Start with Crc = 0.
	uint32 Crc32(uint32 Crc, const uint8* Data, int32 Len);

#if defined(_WIN32)
	// The device paths of the PlayStation controllers plugged in or paired now. Slow-ish (it asks Windows for every HID device): not on the game thread.
	std::vector<std::wstring> FindPads();
	// An Xbox-style controller is connected: a real one, or a PS controller that DS4Windows or Steam is passing on as one. Then the game reads that
	// and leaves the PS controller alone, so nothing is pressed twice.
	bool AnyXInputPad();

	// One open controller.
	class FHidPad
	{
	public:
		FHidPad() {}
		~FHidPad() { Close(); }
		FHidPad(const FHidPad&) = delete;
		FHidPad& operator=(const FHidPad&) = delete;

		// Opens the controller at Path and starts reading it. False if it is not a PS controller or Windows will not open it (another program may
		// have it to itself).
		bool Open(const std::wstring& Path);
		// Stops the motors and closes it.
		void Close();
		bool IsOpen() const { return Impl != nullptr; }
		// Reads every report that has come in since the last call into Out: 1 if there was one, 0 if not, -1 if the controller has gone (unplugged,
		// switched off, out of range). Also sends a vibration change that had to wait.
		int32 Poll(FState& Out);
		// Sets the motors (0..255); sent now, or by Poll when the last one has gone.
		void Rumble(uint8 Heavy, uint8 Light);
		// Sets the light bar, player lights and triggers the same way. Close puts the triggers back to plain ones, so they are not left stiff.
		void SetLook(const FLook& Look);

		EKind Kind = EKind::None;
		bool bBluetooth = false;

	private:
		struct FImpl;
		FImpl* Impl = nullptr;
		uint8 WantHeavy = 0, WantLight = 0, SentHeavy = 0, SentLight = 0;
		FLook WantLook, SentLook;
		bool bWantLook = false, bSentLook = false, bTookLight = false;
		uint8 Seq = 0;
		void SendRumble();
		bool Write(int32 Len);
	};
#endif
}
