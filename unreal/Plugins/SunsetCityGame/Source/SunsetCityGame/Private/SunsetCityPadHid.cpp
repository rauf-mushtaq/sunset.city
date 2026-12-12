// Reading a PlayStation controller's own reports (see SunsetCityPadHid.h). The report layouts:
//
//   PS5 by USB, report 0x01 (64 bytes), and PS5 by Bluetooth once it is sending its full report, 0x31 (78 bytes, one byte further on):
//     sticks LX LY RX RY, triggers L2 R2, a counter, then three button bytes. PS5 by Bluetooth before that, and PS4 by USB, report 0x01: sticks,
//     the three button bytes, then the triggers. PS4 by Bluetooth, reports 0x11 to 0x19: the same, two bytes further on.
//   Button bytes: [0] the d-pad (0 up, then clockwise to 7 up-left; 8 none) in the low four bits, Square Cross Circle Triangle in the high four;
//     [1] L1 R1 L2 R2 Create(Share) Options L3 R3; [2] PS, the touchpad's click.
//   Vibration, the light bar and the PS5's triggers: PS5 report 0x02 by USB (48 bytes), 0x31 by Bluetooth (78 bytes, a CRC-32 at the end); PS4 0x05
//     by USB (32), 0x11 by Bluetooth (78, CRC). The layouts are the ones Linux's own driver (hid-playstation) sends.
//   By Bluetooth a PS5 sends only its short report until it is asked for its calibration (feature report 0x05), a PS4 likewise (0x02).
#include "SunsetCityPadHid.h"

#if defined(_WIN32)
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <setupapi.h>
extern "C"          // (hid.dll's functions are C ones; not every Windows SDK's hidsdi.h says so itself)
{
#include <hidsdi.h>
}
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"          // (this takes TRUE and FALSE away again: true and false are used below)
#endif

namespace SunsetPad
{
	static const uint32 Sony = 0x054C;

	EKind KindOf(uint32 Vendor, uint32 Product)
	{
		if (Vendor != Sony) return EKind::None;
		switch (Product)
		{
		case 0x0CE6: case 0x0DF2: return EKind::DualSense;                   // DualSense, DualSense Edge
		case 0x05C4: case 0x09CC: case 0x0BA0: return EKind::DualShock4;     // DualShock 4 (first and second), its USB wireless adapter
		default: return EKind::None;
		}
	}

	EKind KindFromPath(const std::wstring& Path)
	{
		std::wstring P = Path;
		for (wchar_t& C : P) if (C >= L'A' && C <= L'Z') C = wchar_t(C - L'A' + L'a');
		const bool bSony = P.find(L"vid_054c") != std::wstring::npos || P.find(L"vid&0002054c") != std::wstring::npos || P.find(L"vid&0001054c") != std::wstring::npos;
		if (!bSony) return EKind::None;
		static const uint32 Products[] = { 0x0CE6, 0x0DF2, 0x05C4, 0x09CC, 0x0BA0 };
		static const wchar_t* Hex = L"0123456789abcdef";
		for (uint32 Id : Products)
		{
			std::wstring H;
			for (int32 Shift = 12; Shift >= 0; Shift -= 4) H += Hex[(Id >> Shift) & 0xF];
			if (P.find(L"pid_" + H) != std::wstring::npos || P.find(L"pid&" + H) != std::wstring::npos) return KindOf(Sony, Id);
		}
		return EKind::None;
	}

	static float StickAxis(uint8 B)
	{
		const float V = (float(B) - 128.f) / 127.f;
		return V < -1.f ? -1.f : V > 1.f ? 1.f : V;
	}

	// Sticks at D[0..3], the three button bytes at Btn, the triggers' bytes.
	static void Read(const uint8* D, const uint8* Btn, uint8 L2, uint8 R2, FState& Out)
	{
		FState S;
		S.LX = StickAxis(D[0]); S.LY = -StickAxis(D[1]); S.RX = StickAxis(D[2]); S.RY = -StickAxis(D[3]);
		const uint8 Hat = Btn[0] & 0x0F, Face = Btn[0], Mid = Btn[1], Top = Btn[2];
		uint32 B = 0;
		if (Hat == 0 || Hat == 1 || Hat == 7) B |= Up;
		if (Hat == 1 || Hat == 2 || Hat == 3) B |= Right;
		if (Hat == 3 || Hat == 4 || Hat == 5) B |= Down;
		if (Hat == 5 || Hat == 6 || Hat == 7) B |= Left;
		if (Face & 0x10) B |= Square;
		if (Face & 0x20) B |= Cross;
		if (Face & 0x40) B |= Circle;
		if (Face & 0x80) B |= Triangle;
		if (Mid & 0x01) B |= L1;
		if (Mid & 0x02) B |= R1;
		if (Mid & 0x10) B |= Create;
		if (Mid & 0x20) B |= Options;
		if (Mid & 0x40) B |= L3;
		if (Mid & 0x80) B |= R3;
		if (Top & 0x01) B |= PS;
		if (Top & 0x02) B |= Touchpad;
		S.Buttons = B;
		// (some controllers report a trigger as pressed with no analog value: count that as all the way)
		S.L2 = (L2 == 0 && (Mid & 0x04)) ? 1.f : float(L2) / 255.f;
		S.R2 = (R2 == 0 && (Mid & 0x08)) ? 1.f : float(R2) / 255.f;
		Out = S;
	}

	bool Parse(EKind Kind, bool bBluetooth, const uint8* Data, int32 Len, FState& Out)
	{
		if (!Data || Len < 10) return false;
		const uint8 Id = Data[0];
		// the full layout: sticks, triggers, counter, buttons
		auto Full = [&](int32 At) { if (Len < At + 10) return false; Read(Data + At, Data + At + 7, Data[At + 4], Data[At + 5], Out); return true; };
		// the short layout: sticks, buttons, triggers
		auto Short = [&](int32 At) { if (Len < At + 9) return false; Read(Data + At, Data + At + 4, Data[At + 7], Data[At + 8], Out); return true; };
		if (Kind == EKind::DualSense)
		{
			if (Id == 0x01) return bBluetooth ? Short(1) : Full(1);
			if (Id == 0x31) return Full(2);
			return false;
		}
		if (Kind == EKind::DualShock4)
		{
			if (Id == 0x01) return Short(1);
			if (Id >= 0x11 && Id <= 0x19) return Short(3);
			return false;
		}
		return false;
	}

	uint32 KeysDown(const FState& S)
	{
		uint32 K = 0;
		auto Set = [&K](int32 Key, bool bDown) { if (bDown) K |= 1u << Key; };
		const uint32 B = S.Buttons;
		Set(KFaceBottom, (B & Cross) != 0);
		Set(KFaceRight, (B & Circle) != 0);
		Set(KFaceLeft, (B & Square) != 0);
		Set(KFaceTop, (B & Triangle) != 0);
		Set(KLeftShoulder, (B & L1) != 0);
		Set(KRightShoulder, (B & R1) != 0);
		Set(KLeftThumb, (B & L3) != 0);
		Set(KRightThumb, (B & R3) != 0);
		Set(KSpecialLeft, (B & (Create | Touchpad)) != 0);            // Create, or a click of the touchpad (the "back" button of most PC games)
		Set(KSpecialRight, (B & Options) != 0);
		Set(KDPadUp, (B & Up) != 0);
		Set(KDPadDown, (B & Down) != 0);
		Set(KDPadLeft, (B & Left) != 0);
		Set(KDPadRight, (B & Right) != 0);
		// the thresholds Unreal's XInput reading uses (30 of 255 for a trigger, 7849 and 8689 of 32767 for the sticks)
		const float Trig = 30.f / 255.f, LStick = 7849.f / 32767.f, RStick = 8689.f / 32767.f;
		Set(KLeftTrigger, S.L2 > Trig);
		Set(KRightTrigger, S.R2 > Trig);
		Set(KLeftStickUp, S.LY > LStick);
		Set(KLeftStickDown, S.LY < -LStick);
		Set(KLeftStickLeft, S.LX < -LStick);
		Set(KLeftStickRight, S.LX > LStick);
		Set(KRightStickUp, S.RY > RStick);
		Set(KRightStickDown, S.RY < -RStick);
		Set(KRightStickLeft, S.RX < -RStick);
		Set(KRightStickRight, S.RX > RStick);
		return K;
	}

	uint32 Crc32(uint32 Crc, const uint8* Data, int32 Len)
	{
		Crc = ~Crc;
		for (int32 i = 0; i < Len; ++i)
		{
			Crc ^= Data[i];
			for (int32 Bit = 0; Bit < 8; ++Bit) Crc = (Crc >> 1) ^ (0xEDB88320u & (0u - (Crc & 1u)));
		}
		return ~Crc;
	}

	// The trigger effects are the controller's own, laid out as Sony's library sends them (as worked out and written up by the DualSense community:
	// Nielk1's "trigger effect" notes, used by DualSenseX, DSX and SDL). Ten steps down the pull; a 16-bit mask of the steps it acts on, then 3 bits
	// of strength per step.
	bool MakeTrigger(const FTrigger& T, uint8* Out11)
	{
		if (!Out11) return false;
		for (int32 i = 0; i < 11; ++i) Out11[i] = 0;
		Out11[0] = 0x05;                                                   // off: a plain trigger
		auto Zones = [&](uint8 Mode)
		{
			uint32 Steps = 0, Force = 0;
			for (uint32 i = T.Start; i < 10; ++i) { Steps |= 1u << i; Force |= uint32((T.Strength - 1) & 7) << (3 * i); }
			Out11[0] = Mode;
			Out11[1] = uint8(Steps); Out11[2] = uint8(Steps >> 8);
			Out11[3] = uint8(Force); Out11[4] = uint8(Force >> 8); Out11[5] = uint8(Force >> 16); Out11[6] = uint8(Force >> 24);
		};
		switch (T.Kind)
		{
		case ETrigger::Off:
			return true;
		case ETrigger::Feedback:
			if (T.Start > 9 || T.Strength < 1 || T.Strength > 8) return false;
			Zones(0x21);
			return true;
		case ETrigger::Weapon:
		{
			if (T.Start < 2 || T.Start > 7 || T.End <= T.Start || T.End > 8 || T.Strength < 1 || T.Strength > 8) return false;
			const uint32 Ends = (1u << T.Start) | (1u << T.End);
			Out11[0] = 0x25;
			Out11[1] = uint8(Ends); Out11[2] = uint8(Ends >> 8);
			Out11[3] = uint8(T.Strength - 1);
			return true;
		}
		case ETrigger::Vibration:
			if (T.Start > 9 || T.Strength < 1 || T.Strength > 8 || T.Frequency == 0) return false;
			Zones(0x26);
			Out11[9] = T.Frequency;
			return true;
		}
		return false;
	}

	// The report's first bytes: its id, the Bluetooth header, and where the settings that follow start.
	static int32 Begin(EKind Kind, bool bBluetooth, uint8 Seq, uint8* Out, int32 OutSize, int32& At)
	{
		if (!Out || OutSize < 78 || Kind == EKind::None) return 0;
		for (int32 i = 0; i < OutSize; ++i) Out[i] = 0;
		if (Kind == EKind::DualSense)
		{
			if (bBluetooth) { Out[0] = 0x31; Out[1] = uint8((Seq & 0x0F) << 4); Out[2] = 0x10; At = 3; return 78; }
			Out[0] = 0x02; At = 1; return 48;
		}
		if (bBluetooth) { Out[0] = 0x11; Out[1] = 0xC4; At = 3; return 78; }
		Out[0] = 0x05; At = 1; return 32;
	}

	// By Bluetooth the report ends with a CRC-32 of the Bluetooth header byte (0xA2) and the rest of the report.
	static int32 Finish(bool bBluetooth, uint8* Out, int32 Size)
	{
		if (bBluetooth)
		{
			const uint8 Header = 0xA2;
			const uint32 C = Crc32(Crc32(0, &Header, 1), Out, Size - 4);
			Out[Size - 4] = uint8(C); Out[Size - 3] = uint8(C >> 8); Out[Size - 2] = uint8(C >> 16); Out[Size - 1] = uint8(C >> 24);
		}
		return Size;
	}

	int32 MakeOutput(EKind Kind, bool bBluetooth, uint8 Seq, uint8 Heavy, uint8 Light, const FLook* Look, uint8* Out, int32 OutSize)
	{
		int32 At = 0;
		const int32 Size = Begin(Kind, bBluetooth, Seq, Out, OutSize, At);
		if (Size == 0) return 0;
		uint8* C = Out + At;
		if (Kind == EKind::DualSense)
		{
			// [0] flags: 0x01 vibrate like a classic two-motor pad, 0x02 the motors and not the speaker-driven haptics, 0x04 and 0x08 the right and
			// left triggers' effects; [1] flags: 0x04 the light bar's colour, 0x10 the player lights; [2] the right (light) motor, [3] the left
			// (heavy) one; [10..20] the right trigger's effect, [21..31] the left's; [43] the player lights; [44..46] the light bar's red, green, blue
			C[0] = 0x03;
			C[2] = Light;
			C[3] = Heavy;
			if (Look)
			{
				C[0] |= 0x0C;
				C[1] = 0x14;
				MakeTrigger(Look->R2, C + 10);
				MakeTrigger(Look->L2, C + 21);
				C[43] = Look->PlayerLights;
				C[44] = Look->R; C[45] = Look->G; C[46] = Look->B;
			}
		}
		else
		{
			// [0] flags: 0x01 the motors, 0x02 the light bar (without it the light bar is left as it is); [3] the right (light) motor, [4] the
			// left (heavy) one; [5..7] the light bar's red, green, blue. (A PS4 controller has no trigger effects or player lights.)
			C[0] = 0x01;
			C[3] = Light;
			C[4] = Heavy;
			if (Look)
			{
				C[0] |= 0x02;
				C[5] = Look->R; C[6] = Look->G; C[7] = Look->B;
			}
		}
		return Finish(bBluetooth, Out, Size);
	}

	int32 MakeRumble(EKind Kind, bool bBluetooth, uint8 Heavy, uint8 Light, uint8* Out, int32 OutSize)
	{
		return MakeOutput(Kind, bBluetooth, 0, Heavy, Light, nullptr, Out, OutSize);
	}

	int32 MakeLightTakeover(EKind Kind, bool bBluetooth, uint8 Seq, uint8* Out, int32 OutSize)
	{
		if (Kind != EKind::DualSense) return 0;
		int32 At = 0;
		const int32 Size = Begin(Kind, bBluetooth, Seq, Out, OutSize, At);
		if (Size == 0) return 0;
		// [38] flags: 0x02 the light bar's own setup; [41] 0x02: fade its start-up light out (nothing else in this report is changed)
		Out[At + 38] = 0x02;
		Out[At + 41] = 0x02;
		return Finish(bBluetooth, Out, Size);
	}

#if defined(_WIN32)
	std::vector<std::wstring> FindPads()
	{
		std::vector<std::wstring> Found;
		GUID HidGuid;
		HidD_GetHidGuid(&HidGuid);
		HDEVINFO Set = SetupDiGetClassDevsW(&HidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
		if (Set == INVALID_HANDLE_VALUE) return Found;
		SP_DEVICE_INTERFACE_DATA Iface;
		Iface.cbSize = sizeof(Iface);
		for (DWORD i = 0; SetupDiEnumDeviceInterfaces(Set, nullptr, &HidGuid, i, &Iface); ++i)
		{
			DWORD Need = 0;
			SetupDiGetDeviceInterfaceDetailW(Set, &Iface, nullptr, 0, &Need, nullptr);
			if (Need < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) continue;
			std::vector<uint8> Buf(Need + sizeof(wchar_t), 0);
			SP_DEVICE_INTERFACE_DETAIL_DATA_W* Detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(Buf.data());
			Detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
			if (!SetupDiGetDeviceInterfaceDetailW(Set, &Iface, Detail, Need, nullptr, nullptr)) continue;
			const std::wstring Path = Detail->DevicePath;
			if (KindFromPath(Path) != EKind::None) Found.push_back(Path);
		}
		SetupDiDestroyDeviceInfoList(Set);
		return Found;
	}

	bool AnyXInputPad()
	{
		// XInput 1.4 comes with Windows 10 and 11 (and Unreal has it loaded already). XINPUT_STATE is 16 bytes.
		typedef DWORD(WINAPI* FGetState)(DWORD, void*);
		static HMODULE Dll = LoadLibraryW(L"xinput1_4.dll");
		static FGetState GetState = Dll ? reinterpret_cast<FGetState>(reinterpret_cast<void*>(GetProcAddress(Dll, "XInputGetState"))) : nullptr;
		if (!GetState) return false;
		uint8 State[16];
		for (DWORD i = 0; i < 4; ++i) if (GetState(i, State) == ERROR_SUCCESS) return true;
		return false;
	}

	struct FHidPad::FImpl
	{
		HANDLE File = INVALID_HANDLE_VALUE;
		OVERLAPPED ReadOv;
		OVERLAPPED WriteOv;
		std::vector<uint8> In, Out;
		int32 OutLen = 0;               // the length Windows wants an output report to be (0: it cannot vibrate)
		bool bReading = false, bWriting = false;
	};

	// Starts the next read. False if it could not (the controller has gone).
	static bool StartRead(HANDLE File, OVERLAPPED& Ov, std::vector<uint8>& In, bool& bReading)
	{
		ResetEvent(Ov.hEvent);
		DWORD Got = 0;
		bReading = ReadFile(File, In.data(), DWORD(In.size()), &Got, &Ov) || GetLastError() == ERROR_IO_PENDING;
		return bReading;
	}

	bool FHidPad::Open(const std::wstring& Path)
	{
		Close();
		// first a plain handle, to ask what it is (and by Bluetooth, to ask for its calibration, which makes it send its full report)
		HANDLE Ask = CreateFileW(Path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
		if (Ask == INVALID_HANDLE_VALUE) return false;
		HIDD_ATTRIBUTES Attr;
		Attr.Size = sizeof(Attr);
		const EKind Found = HidD_GetAttributes(Ask, &Attr) ? KindOf(Attr.VendorID, Attr.ProductID) : EKind::None;
		PHIDP_PREPARSED_DATA Pre = nullptr;
		HIDP_CAPS Caps;
		ZeroMemory(&Caps, sizeof(Caps));
		const bool bCaps = Found != EKind::None && HidD_GetPreparsedData(Ask, &Pre) && HidP_GetCaps(Pre, &Caps) == HIDP_STATUS_SUCCESS;
		if (Pre) HidD_FreePreparsedData(Pre);
		// (a gamepad or joystick, on the generic desktop page; anything else the controller shows Windows is not its buttons)
		if (!bCaps || Caps.UsagePage != 0x01 || (Caps.Usage != 0x05 && Caps.Usage != 0x04) || Caps.InputReportByteLength < 10)
		{
			CloseHandle(Ask);
			return false;
		}
		// by USB both send 64-byte reports; by Bluetooth they are longer
		const bool bBt = Caps.InputReportByteLength != 64;
		if (bBt && Caps.FeatureReportByteLength > 0)
		{
			std::vector<uint8> Feature(Caps.FeatureReportByteLength, 0);
			Feature[0] = uint8(Found == EKind::DualSense ? 0x05 : 0x02);
			HidD_GetFeature(Ask, Feature.data(), ULONG(Feature.size()));        // (if it says no, its short report is read instead)
		}
		CloseHandle(Ask);

		HANDLE File = CreateFileW(Path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
		if (File == INVALID_HANDLE_VALUE) return false;
		FImpl* I = new FImpl;
		I->File = File;
		ZeroMemory(&I->ReadOv, sizeof(I->ReadOv));
		ZeroMemory(&I->WriteOv, sizeof(I->WriteOv));
		I->ReadOv.hEvent = CreateEventW(nullptr, true, false, nullptr);
		I->WriteOv.hEvent = CreateEventW(nullptr, true, false, nullptr);
		I->In.assign(Caps.InputReportByteLength, 0);
		I->OutLen = Caps.OutputReportByteLength;
		I->Out.assign(Caps.OutputReportByteLength > 78 ? Caps.OutputReportByteLength : 78, 0);
		Impl = I;
		Kind = Found;
		bBluetooth = bBt;
		WantHeavy = WantLight = SentHeavy = SentLight = 0;
		WantLook = SentLook = FLook();
		bWantLook = bSentLook = bTookLight = false;
		Seq = 0;
		if (!I->ReadOv.hEvent || !I->WriteOv.hEvent || !StartRead(I->File, I->ReadOv, I->In, I->bReading))
		{
			Close();
			return false;
		}
		return true;
	}

	void FHidPad::Close()
	{
		if (!Impl) return;
		FImpl* I = Impl;
		DWORD Got = 0;
		// stop the motors and put the triggers back to plain ones first, or it would go on shaking, or the triggers stay stiff, after the game
		// (the light bar keeps its last colour)
		if (SentHeavy || SentLight || bSentLook)
		{
			if (I->bWriting && WaitForSingleObject(I->WriteOv.hEvent, 100) == WAIT_OBJECT_0) { GetOverlappedResult(I->File, &I->WriteOv, &Got, false); I->bWriting = false; }
			if (!I->bWriting && I->OutLen > 0)
			{
				FLook Plain = SentLook;
				Plain.L2 = FTrigger();
				Plain.R2 = FTrigger();
				if (Write(MakeOutput(Kind, bBluetooth, Seq, 0, 0, bSentLook ? &Plain : nullptr, I->Out.data(), int32(I->Out.size()))))
					WaitForSingleObject(I->WriteOv.hEvent, 100);
			}
		}
		if (I->File != INVALID_HANDLE_VALUE)
		{
			CancelIoEx(I->File, nullptr);
			// (wait for Windows to let go of the buffers before freeing them)
			if (I->bReading) GetOverlappedResult(I->File, &I->ReadOv, &Got, true);
			if (I->bWriting) GetOverlappedResult(I->File, &I->WriteOv, &Got, true);
			CloseHandle(I->File);
		}
		if (I->ReadOv.hEvent) CloseHandle(I->ReadOv.hEvent);
		if (I->WriteOv.hEvent) CloseHandle(I->WriteOv.hEvent);
		delete I;
		Impl = nullptr;
		Kind = EKind::None;
		bBluetooth = false;
		WantHeavy = WantLight = SentHeavy = SentLight = 0;
		WantLook = SentLook = FLook();
		bWantLook = bSentLook = bTookLight = false;
		Seq = 0;
	}

	int32 FHidPad::Poll(FState& Out)
	{
		if (!Impl) return -1;
		FImpl* I = Impl;
		int32 Result = 0;
		for (int32 Guard = 0; Guard < 64; ++Guard)          // (all that has come in since the last frame, so the newest is what counts)
		{
			DWORD Got = 0;
			if (!GetOverlappedResult(I->File, &I->ReadOv, &Got, false))
			{
				if (GetLastError() == ERROR_IO_INCOMPLETE) break;      // nothing new yet
				I->bReading = false;
				return -1;
			}
			I->bReading = false;
			if (Got > 0 && Parse(Kind, bBluetooth, I->In.data(), int32(Got), Out)) Result = 1;
			if (!StartRead(I->File, I->ReadOv, I->In, I->bReading)) return -1;
		}
		SendRumble();
		return Result;
	}

	void FHidPad::Rumble(uint8 Heavy, uint8 Light)
	{
		WantHeavy = Heavy;
		WantLight = Light;
		SendRumble();
	}

	void FHidPad::SetLook(const FLook& Look)
	{
		WantLook = Look;
		bWantLook = true;
		SendRumble();
	}

	bool FHidPad::Write(int32 Len)
	{
		FImpl* I = Impl;
		if (!I || Len <= 0) return false;
		// (Windows wants every output report padded to the length the controller gave; the report's own bytes, and its CRC, come first)
		DWORD Got = 0;
		ResetEvent(I->WriteOv.hEvent);
		I->bWriting = WriteFile(I->File, I->Out.data(), DWORD(I->OutLen), &Got, &I->WriteOv) || GetLastError() == ERROR_IO_PENDING;
		if (I->bWriting) Seq = uint8((Seq + 1) & 0x0F);
		return I->bWriting;
	}

	void FHidPad::SendRumble()
	{
		if (!Impl || Impl->OutLen <= 0) return;
		const bool bTakeLight = bWantLook && !bTookLight && Kind == EKind::DualSense;
		const bool bLookNew = bWantLook && (!bSentLook || WantLook != SentLook);
		if (!bTakeLight && !bLookNew && WantHeavy == SentHeavy && WantLight == SentLight) return;
		FImpl* I = Impl;
		DWORD Got = 0;
		if (I->bWriting)
		{
			if (!GetOverlappedResult(I->File, &I->WriteOv, &Got, false) && GetLastError() == ERROR_IO_INCOMPLETE) return;     // (the last one is still going)
			I->bWriting = false;
		}
		if (bTakeLight)
		{
			// (the colour, triggers and motors go in the next report, once this one has gone)
			if (Write(MakeLightTakeover(Kind, bBluetooth, Seq, I->Out.data(), int32(I->Out.size())))) bTookLight = true;
			return;
		}
		if (Write(MakeOutput(Kind, bBluetooth, Seq, WantHeavy, WantLight, bWantLook ? &WantLook : nullptr, I->Out.data(), int32(I->Out.size()))))
		{
			SentHeavy = WantHeavy;
			SentLight = WantLight;
			if (bWantLook) { SentLook = WantLook; bSentLook = true; }
		}
	}
#endif
}
