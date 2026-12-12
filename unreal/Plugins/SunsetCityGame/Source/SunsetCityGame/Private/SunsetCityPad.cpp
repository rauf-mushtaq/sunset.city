// The PS5 / PS4 controller as an Unreal input device: every frame it reads what the controller has sent (SunsetCityPadHid) and tells Unreal of the
// buttons pressed and let go and the sticks and triggers that moved, as controller 0, with the same key names an Xbox controller gives
// (Gamepad_FaceButton_Bottom for Cross, and so on). So City Sample's own controls, Enhanced Input and the game's SETTINGS all just work.
// Vibration comes back the other way: Unreal hands every input device the force feedback values, and the two motors are set from them. So do the
// light bar, the player lights and (on a PS5 controller) the adaptive triggers: SunsetCitySetPadLook, from the game.
//
// Every three seconds, off the game thread, it looks for a controller (when none is open) and for an Xbox-style one. If DS4Windows or Steam is
// already passing the PS controller on as an Xbox one, or a real Xbox controller is plugged in, this lets go of the PS controller and leaves it to
// that, so no button is pressed twice.
#include "SunsetCityPad.h"
#include "SunsetCityPadHid.h"

#include "Async/Async.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "GenericPlatform/IInputInterface.h"
#include "IInputDevice.h"
#if !defined(_WIN32)
#include "Framework/Application/SlateApplication.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogSunsetPad, Log, All);

namespace
{
	FString GPadNote;

	void PadNote(const FString& Text)
	{
		GPadNote = Text;
		UE_LOG(LogSunsetPad, Log, TEXT("Sunset City: controller: %s"), *Text);
	}

#if defined(_WIN32)
	SunsetPad::FLook GPadLook;          // (what the game last asked for: SunsetCitySetPadLook)
	bool GbPadLook = false;

	struct FPadScan
	{
		bool bXInput = false;
		std::vector<std::wstring> Paths;
	};

	const FGamepadKeyNames::Type& PadKeyName(int32 Key)
	{
		switch (Key)
		{
		case SunsetPad::KFaceBottom: return FGamepadKeyNames::FaceButtonBottom;
		case SunsetPad::KFaceRight: return FGamepadKeyNames::FaceButtonRight;
		case SunsetPad::KFaceLeft: return FGamepadKeyNames::FaceButtonLeft;
		case SunsetPad::KFaceTop: return FGamepadKeyNames::FaceButtonTop;
		case SunsetPad::KLeftShoulder: return FGamepadKeyNames::LeftShoulder;
		case SunsetPad::KRightShoulder: return FGamepadKeyNames::RightShoulder;
		case SunsetPad::KLeftThumb: return FGamepadKeyNames::LeftThumb;
		case SunsetPad::KRightThumb: return FGamepadKeyNames::RightThumb;
		case SunsetPad::KSpecialLeft: return FGamepadKeyNames::SpecialLeft;
		case SunsetPad::KSpecialRight: return FGamepadKeyNames::SpecialRight;
		case SunsetPad::KDPadUp: return FGamepadKeyNames::DPadUp;
		case SunsetPad::KDPadDown: return FGamepadKeyNames::DPadDown;
		case SunsetPad::KDPadLeft: return FGamepadKeyNames::DPadLeft;
		case SunsetPad::KDPadRight: return FGamepadKeyNames::DPadRight;
		case SunsetPad::KLeftTrigger: return FGamepadKeyNames::LeftTriggerThreshold;
		case SunsetPad::KRightTrigger: return FGamepadKeyNames::RightTriggerThreshold;
		case SunsetPad::KLeftStickUp: return FGamepadKeyNames::LeftStickUp;
		case SunsetPad::KLeftStickDown: return FGamepadKeyNames::LeftStickDown;
		case SunsetPad::KLeftStickLeft: return FGamepadKeyNames::LeftStickLeft;
		case SunsetPad::KLeftStickRight: return FGamepadKeyNames::LeftStickRight;
		case SunsetPad::KRightStickUp: return FGamepadKeyNames::RightStickUp;
		case SunsetPad::KRightStickDown: return FGamepadKeyNames::RightStickDown;
		case SunsetPad::KRightStickLeft: return FGamepadKeyNames::RightStickLeft;
		default: return FGamepadKeyNames::RightStickRight;
		}
	}

	class FSunsetCityPad : public IInputDevice
	{
	public:
		explicit FSunsetCityPad(const TSharedRef<FGenericApplicationMessageHandler>& InMessageHandler) : Handler(InMessageHandler) {}
		virtual ~FSunsetCityPad() override { Pad.Close(); }

		virtual void Tick(float DeltaTime) override
		{
			if (Scan.IsValid() && Scan.IsReady())
			{
				const FPadScan Found = Scan.Get();
				Scan = TFuture<FPadScan>();
				TakeScan(Found);
			}
			ScanIn -= DeltaTime;
			if (!Scan.IsValid() && ScanIn <= 0.f)
			{
				ScanIn = 3.f;
				const bool bLook = !Pad.IsOpen();
				Scan = Async(EAsyncExecution::ThreadPool, [bLook]()
				{
					FPadScan R;
					R.bXInput = SunsetPad::AnyXInputPad();
					if (bLook && !R.bXInput) R.Paths = SunsetPad::FindPads();
					return R;
				});
			}
		}

		virtual void SendControllerEvents() override
		{
			if (!Pad.IsOpen()) return;
			if (GbPadLook) Pad.SetLook(GPadLook);          // (sent by Poll, if it changed)
			SunsetPad::FState Now = Last;
			const int32 Got = Pad.Poll(Now);
			if (Got < 0)
			{
				LetGo();
				Pad.Close();
				Announce(EInputDeviceConnectionState::Disconnected);
				PadNote(TEXT("the PS controller has gone (unplugged, switched off or out of range)"));
				return;
			}
			if (Got > 0) Send(Now);
		}

		virtual void SetMessageHandler(const TSharedRef<FGenericApplicationMessageHandler>& InMessageHandler) override { Handler = InMessageHandler; }
		virtual bool Exec(UWorld*, const TCHAR*, FOutputDevice&) override { return false; }

		virtual void SetChannelValue(int32 ControllerId, FForceFeedbackChannelType ChannelType, float Value) override
		{
			if (ControllerId != 0) return;
			switch (ChannelType)
			{
			case FForceFeedbackChannelType::LEFT_LARGE: Feedback.LeftLarge = Value; break;
			case FForceFeedbackChannelType::LEFT_SMALL: Feedback.LeftSmall = Value; break;
			case FForceFeedbackChannelType::RIGHT_LARGE: Feedback.RightLarge = Value; break;
			case FForceFeedbackChannelType::RIGHT_SMALL: Feedback.RightSmall = Value; break;
			default: break;
			}
			Vibrate();
		}

		virtual void SetChannelValues(int32 ControllerId, const FForceFeedbackValues& Values) override
		{
			if (ControllerId != 0) return;
			Feedback = Values;
			Vibrate();
		}

		virtual bool IsGamepadAttached() const override { return Pad.IsOpen(); }

	private:
		TSharedRef<FGenericApplicationMessageHandler> Handler;
		SunsetPad::FHidPad Pad;
		SunsetPad::FState Last;
		uint32 LastKeys = 0;
		TFuture<FPadScan> Scan;
		float ScanIn = 0.5f;
		FForceFeedbackValues Feedback;
		bool bStoodDown = false;
		bool bToldBusy = false;

		void TakeScan(const FPadScan& Found)
		{
			if (Found.bXInput)
			{
				// (let go quietly: the Xbox-style controller is controller 0 now, so Unreal is not told controller 0 has gone)
				if (Pad.IsOpen()) { LetGo(); Pad.Close(); }
				if (!bStoodDown) UE_LOG(LogSunsetPad, Log, TEXT("Sunset City: controller: an Xbox-style controller is connected (a real one, or DS4Windows or Steam passing a PS controller on as one): the game reads that one"));
				bStoodDown = true;
				return;
			}
			bStoodDown = false;
			if (Pad.IsOpen()) return;
			for (const std::wstring& Path : Found.Paths)
			{
				if (!Pad.Open(Path)) continue;
				bToldBusy = false;
				Announce(EInputDeviceConnectionState::Connected);
				PadNote(FString::Printf(TEXT("%s controller connected (%s)"), Pad.Kind == SunsetPad::EKind::DualSense ? TEXT("PS5") : TEXT("PS4"),
					Pad.bBluetooth ? TEXT("Bluetooth") : TEXT("USB")));
				Vibrate();
				return;
			}
			if (!Found.Paths.empty() && !bToldBusy)
			{
				bToldBusy = true;
				PadNote(TEXT("a PS controller is there but Windows would not let the game read it (is another program, like DS4Windows with \"hide\" on, keeping it to itself?)"));
			}
		}

		// Unreal's ids for controller 0 (the first player), the same an Xbox controller in the first slot gets.
		void Ids(FPlatformUserId& User, FInputDeviceId& Device) const
		{
			IPlatformInputDeviceMapper::Get().RemapControllerIdToPlatformUserAndDevice(0, User, Device);
		}

		// Tells Unreal the controller is there or gone (what it tells anything that watches for controllers coming and going).
		void Announce(EInputDeviceConnectionState State) const
		{
			FPlatformUserId User = PLATFORMUSERID_NONE;
			FInputDeviceId Device = INPUTDEVICEID_NONE;
			Ids(User, Device);
			IPlatformInputDeviceMapper::Get().Internal_MapInputDeviceToUser(Device, User, State);
		}

		void Send(const SunsetPad::FState& Now)
		{
			FPlatformUserId User = PLATFORMUSERID_NONE;
			FInputDeviceId Device = INPUTDEVICEID_NONE;
			Ids(User, Device);
			FGenericApplicationMessageHandler& H = Handler.Get();
			auto Axis = [&H, &User, &Device](const FGamepadKeyNames::Type& Key, float Value, float Before)
			{
				if (Value != Before) H.OnControllerAnalog(Key, User, Device, Value);
			};
			Axis(FGamepadKeyNames::LeftAnalogX, Now.LX, Last.LX);
			Axis(FGamepadKeyNames::LeftAnalogY, Now.LY, Last.LY);
			Axis(FGamepadKeyNames::RightAnalogX, Now.RX, Last.RX);
			Axis(FGamepadKeyNames::RightAnalogY, Now.RY, Last.RY);
			Axis(FGamepadKeyNames::LeftTriggerAnalog, Now.L2, Last.L2);
			Axis(FGamepadKeyNames::RightTriggerAnalog, Now.R2, Last.R2);
			const uint32 Keys = SunsetPad::KeysDown(Now);
			const uint32 Changed = Keys ^ LastKeys;
			for (int32 K = 0; K < SunsetPad::KNum; ++K)
			{
				if (!(Changed & (1u << K))) continue;
				if (Keys & (1u << K)) H.OnControllerButtonPressed(PadKeyName(K), User, Device, false);
				else H.OnControllerButtonReleased(PadKeyName(K), User, Device, false);
			}
			Last = Now;
			LastKeys = Keys;
		}

		// Lets go of everything held (the controller has gone, or something else is reading it now), so no button stays down.
		void LetGo()
		{
			Send(SunsetPad::FState());
		}

		void Vibrate()
		{
			if (!Pad.IsOpen()) return;
			const float HeavyNow = FMath::Clamp(FMath::Max(Feedback.LeftLarge, Feedback.RightLarge), 0.f, 1.f);
			const float LightNow = FMath::Clamp(FMath::Max(Feedback.LeftSmall, Feedback.RightSmall), 0.f, 1.f);
			// (a PS5 controller's motors at full are much stronger than an Xbox controller's: half, as SDL does)
			const float Scale = Pad.Kind == SunsetPad::EKind::DualSense ? 127.f : 255.f;
			Pad.Rumble(uint8(FMath::RoundToInt(HeavyNow * Scale)), uint8(FMath::RoundToInt(LightNow * Scale)));
		}
	};
#endif
}

TSharedPtr<IInputDevice> SunsetCityMakePad(const TSharedRef<FGenericApplicationMessageHandler>& MessageHandler)
{
#if defined(_WIN32)
	UE_LOG(LogSunsetPad, Log, TEXT("Sunset City: controller: reading PS5 and PS4 controllers directly (USB or Bluetooth)"));
	return MakeShared<FSunsetCityPad>(MessageHandler);
#else
	return nullptr;
#endif
}

FString SunsetCityTakePadNote()
{
	FString Text = GPadNote;
	GPadNote.Reset();
	return Text;
}

void SunsetCitySetPadLook(const SunsetPad::FLook& Look)
{
#if defined(_WIN32)
	GPadLook = Look;
	GbPadLook = true;
#else
	// Unreal's own controller code (a console's) takes the light bar's colour and simple trigger push-back as device properties. Only those go this
	// way: the player lights, and the Weapon and Vibration effects' finer shape, are left to what that platform offers (a Weapon effect becomes
	// push-back from where it starts). Not tried yet: there is no console build of the game.
	static SunsetPad::FLook Sent;
	static bool bSent = false;
	if (bSent && Sent == Look) return;
	IInputInterface* Input = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetInputInterface() : nullptr;
	if (!Input) return;
	const bool bColour = !bSent || Look.R != Sent.R || Look.G != Sent.G || Look.B != Sent.B;
	const bool bLeft = !bSent || Look.L2 != Sent.L2, bRight = !bSent || Look.R2 != Sent.R2;
	Sent = Look;
	bSent = true;
	if (bColour)
	{
		FInputDeviceLightColorProperty Colour;
		Colour.bEnable = true;
		Colour.Color = FColor(Look.R, Look.G, Look.B);
		Input->SetDeviceProperty(0, &Colour);
	}
	auto Trigger = [Input](const SunsetPad::FTrigger& T, EInputDeviceTriggerMask Which)
	{
		if (T.Kind == SunsetPad::ETrigger::Off || T.Strength == 0)
		{
			FInputDeviceTriggerResetProperty Reset;
			Reset.AffectedTriggers = Which;
			Input->SetDeviceProperty(0, &Reset);
			return;
		}
		FInputDeviceTriggerFeedbackProperty Push;
		Push.AffectedTriggers = Which;
		Push.Position = T.Start;
		Push.Strengh = T.Strength;          // (Unreal's own spelling)
		Input->SetDeviceProperty(0, &Push);
	};
	if (bLeft) Trigger(Look.L2, EInputDeviceTriggerMask::Left);
	if (bRight) Trigger(Look.R2, EInputDeviceTriggerMask::Right);
#endif
}
