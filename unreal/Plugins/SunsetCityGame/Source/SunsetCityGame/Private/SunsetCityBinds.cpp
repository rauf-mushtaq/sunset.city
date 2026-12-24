#include "SunsetCityBinds.h"
#include "SunsetCityGraphics.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedActionKeyMapping.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "UObject/UObjectIterator.h"

namespace SunsetControls
{
	static const TCHAR* Section = TEXT("SunsetCity.Controls");

	struct FDef { const TCHAR* Id; const TCHAR* Name; FKey Key, Key2, Pad; };
	static const FDef& Def(int32 i)
	{
		static const FDef D[FSunsetControls::NumActs] = {
			{ TEXT("Fire"), TEXT("Shoot, punch or stab"), EKeys::LeftMouseButton, FKey(), EKeys::Gamepad_RightTrigger },
			{ TEXT("Aim"), TEXT("Aim"), EKeys::RightMouseButton, FKey(), EKeys::Gamepad_LeftTrigger },
			{ TEXT("Reload"), TEXT("Reload"), EKeys::R, FKey(), EKeys::Gamepad_FaceButton_Left },
			{ TEXT("Kick"), TEXT("Kick"), EKeys::Q, FKey(), EKeys::Gamepad_FaceButton_Right },
			{ TEXT("Grenade"), TEXT("Throw a grenade"), EKeys::G, FKey(), EKeys::Gamepad_RightShoulder },
			{ TEXT("Hostage"), TEXT("Grab a hostage / let go"), EKeys::T, FKey(), EKeys::Gamepad_DPad_Down },
			{ TEXT("HoldUp"), TEXT("Hold up a shop (a gun out) or buy (fists)"), EKeys::E, FKey(), EKeys::Gamepad_DPad_Up },
			{ TEXT("NextWeapon"), TEXT("Next weapon"), EKeys::MouseScrollUp, FKey(), EKeys::Gamepad_DPad_Right },
			{ TEXT("PrevWeapon"), TEXT("Previous weapon"), EKeys::MouseScrollDown, FKey(), EKeys::Gamepad_DPad_Left },
			{ TEXT("Duck"), TEXT("Duck"), EKeys::LeftControl, FKey(), EKeys::Gamepad_RightThumbstick },
			{ TEXT("Help"), TEXT("Show the keys"), EKeys::F1, EKeys::H, FKey() },
			{ TEXT("Graphics"), TEXT("Change the graphics"), EKeys::F10, EKeys::Nine, FKey() },
			{ TEXT("Mark"), TEXT("Mark the spot you look at on the radar"), EKeys::B, FKey(), FKey() },          // (M was this, until M opened SETTINGS)
			{ TEXT("Jobs"), TEXT("Jobs and taxi (the phone)"), EKeys::J, FKey(), FKey() },
			{ TEXT("Radio"), TEXT("Next radio station"), EKeys::N, FKey(), FKey() },
			{ TEXT("People"), TEXT("PEOPLE: be anyone you have seen"), EKeys::P, FKey(), FKey() },
			{ TEXT("Jump"), TEXT("Jump, climb over (aiming: roll)"), EKeys::SpaceBar, FKey(), EKeys::Gamepad_FaceButton_Bottom },
		};
		return D[i];
	}

	static FString Short(const FString& Name)
	{
		FString S = Name;
		S.RemoveFromStart(TEXT("IMC_")); S.RemoveFromStart(TEXT("IA_")); S.RemoveFromStart(TEXT("InputAction_")); S.RemoveFromStart(TEXT("MappingContext_"));
		return S.Replace(TEXT("_"), TEXT(" "));
	}
	static FString KeyToText(const FKey& K) { return K.IsValid() ? K.GetFName().ToString() : FString(TEXT("None")); }
	static FKey TextToKey(const FString& S) { const FKey K{ FName(*S.TrimStartAndEnd()) }; return K.IsValid() ? K : FKey(); }
	// the keys that open and close SETTINGS
	static bool IsSettingsKey(const FKey& K) { return K == EKeys::M || K == EKeys::F2; }
	// keys that can be chosen: not the sticks' and the mouse's movement, not touches, not the ones that open and close the screen
	static bool Choosable(const FKey& K)
	{
		return K.IsValid() && !K.IsAxis1D() && !K.IsAxis2D() && !K.IsAxis3D() && !K.IsTouch() && !K.IsGesture() && !IsSettingsKey(K)
			&& K != EKeys::AnyKey && K != EKeys::Escape;
	}
}
using namespace SunsetControls;

// ------------------------------------------------------------------------------------------------------------------------ saved

void FSunsetControls::Load()
{
	for (int32 i = 0; i < NumActs; ++i)
	{
		const FDef& D = Def(i);
		Keys[i][0] = D.Key; Keys[i][1] = D.Key2; Keys[i][2] = D.Pad;
		FString V;
		if (GConfig && GConfig->GetString(Section, D.Id, V, GGameUserSettingsIni))
		{
			TArray<FString> Parts;
			V.ParseIntoArray(Parts, TEXT(","), false);
			for (int32 s = 0; s < 3 && s < Parts.Num(); ++s) Keys[i][s] = TextToKey(Parts[s]);
		}
	}
	// A saved key that can no longer be chosen (M, kept before M opened SETTINGS) goes back to what that action came with, if nothing else has it.
	for (int32 i = 0; i < NumActs; ++i)
		for (int32 s = 0; s < 3; ++s)
		{
			if (!Keys[i][s].IsValid() || Choosable(Keys[i][s])) continue;
			const FDef& D = Def(i);
			const FKey Was = s == 0 ? D.Key : s == 1 ? D.Key2 : D.Pad;
			bool bTaken = false;
			for (int32 j = 0; j < NumActs; ++j) for (int32 t = 0; t < 3; ++t) bTaken |= Keys[j][t] == Was;
			Keys[i][s] = bTaken ? FKey() : Was;
		}
	if (GConfig) GConfig->GetBool(Section, TEXT("PlayStationNames"), bPs, GGameUserSettingsIni);
	Remaps.Reset();
	TArray<FString> Saved;
	if (GConfig) GConfig->GetArray(Section, TEXT("CitySample"), Saved, GGameUserSettingsIni);
	for (const FString& L : Saved)
	{
		TArray<FString> P;
		L.ParseIntoArray(P, TEXT("|"), false);
		if (P.Num() != 4) continue;
		FRemap R{ P[0], P[1], TextToKey(P[2]), TextToKey(P[3]) };
		if (R.From.IsValid() && R.To.IsValid() && R.From != R.To) Remaps.Add(R);
	}
}

void FSunsetControls::Save() const
{
	if (!GConfig) return;
	for (int32 i = 0; i < NumActs; ++i)
		GConfig->SetString(Section, Def(i).Id, *FString::Printf(TEXT("%s,%s,%s"), *KeyToText(Keys[i][0]), *KeyToText(Keys[i][1]), *KeyToText(Keys[i][2])), GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("PlayStationNames"), bPs, GGameUserSettingsIni);
	TArray<FString> Saved;
	for (const FRemap& R : Remaps) Saved.Add(FString::Printf(TEXT("%s|%s|%s|%s"), *R.Imc, *R.Action, *KeyToText(R.From), *KeyToText(R.To)));
	GConfig->SetArray(Section, TEXT("CitySample"), Saved, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

// ------------------------------------------------------------------------------------------------------------------------ reading

bool FSunsetControls::Pressed(APlayerController* PC, ESunsetAct A) const
{
	if (!PC || bOpen) return false;
	for (const FKey& K : Keys[int32(A)]) if (K.IsValid() && PC->WasInputKeyJustPressed(K)) return true;
	return false;
}

bool FSunsetControls::Down(APlayerController* PC, ESunsetAct A) const
{
	if (!PC || bOpen) return false;
	for (const FKey& K : Keys[int32(A)]) if (K.IsValid() && PC->IsInputKeyDown(K)) return true;
	return false;
}

FString FSunsetControls::KeyName(const FKey& K) const
{
	if (!K.IsValid()) return TEXT("-");
	static const TMap<FName, FString> Ps = [] {
		TMap<FName, FString> M;
		M.Add(EKeys::Gamepad_FaceButton_Bottom.GetFName(), TEXT("Cross"));
		M.Add(EKeys::Gamepad_FaceButton_Right.GetFName(), TEXT("Circle"));
		M.Add(EKeys::Gamepad_FaceButton_Left.GetFName(), TEXT("Square"));
		M.Add(EKeys::Gamepad_FaceButton_Top.GetFName(), TEXT("Triangle"));
		M.Add(EKeys::Gamepad_LeftShoulder.GetFName(), TEXT("L1"));
		M.Add(EKeys::Gamepad_RightShoulder.GetFName(), TEXT("R1"));
		M.Add(EKeys::Gamepad_LeftTrigger.GetFName(), TEXT("L2"));
		M.Add(EKeys::Gamepad_RightTrigger.GetFName(), TEXT("R2"));
		M.Add(EKeys::Gamepad_LeftTriggerAxis.GetFName(), TEXT("L2 (analog)"));
		M.Add(EKeys::Gamepad_RightTriggerAxis.GetFName(), TEXT("R2 (analog)"));
		M.Add(EKeys::Gamepad_LeftThumbstick.GetFName(), TEXT("L3"));
		M.Add(EKeys::Gamepad_RightThumbstick.GetFName(), TEXT("R3"));
		M.Add(EKeys::Gamepad_Special_Left.GetFName(), TEXT("Create"));
		M.Add(EKeys::Gamepad_Special_Right.GetFName(), TEXT("Options"));
		M.Add(EKeys::Gamepad_DPad_Up.GetFName(), TEXT("D-pad up"));
		M.Add(EKeys::Gamepad_DPad_Down.GetFName(), TEXT("D-pad down"));
		M.Add(EKeys::Gamepad_DPad_Left.GetFName(), TEXT("D-pad left"));
		M.Add(EKeys::Gamepad_DPad_Right.GetFName(), TEXT("D-pad right"));
		M.Add(EKeys::Gamepad_Left2D.GetFName(), TEXT("Left stick"));
		M.Add(EKeys::Gamepad_Right2D.GetFName(), TEXT("Right stick"));
		M.Add(EKeys::Gamepad_LeftX.GetFName(), TEXT("Left stick (across)"));
		M.Add(EKeys::Gamepad_LeftY.GetFName(), TEXT("Left stick (up/down)"));
		M.Add(EKeys::Gamepad_RightX.GetFName(), TEXT("Right stick (across)"));
		M.Add(EKeys::Gamepad_RightY.GetFName(), TEXT("Right stick (up/down)"));
		return M;
	}();
	if (bPs) if (const FString* N = Ps.Find(K.GetFName())) return *N;
	return K.GetDisplayName().ToString();
}

FString FSunsetControls::Label(ESunsetAct A) const
{
	TArray<FString> P;
	for (const FKey& K : Keys[int32(A)]) if (K.IsValid()) P.Add(KeyName(K));
	return P.Num() ? FString::Join(P, TEXT(" / ")) : FString(TEXT("(none)"));
}

// ------------------------------------------------------------------------------------------------------------------------ City Sample's controls

// One of City Sample's mappings to another key, keeping what it does (its triggers and modifiers: which way a key moves you, for one).
bool FSunsetControls::Remap(APlayerController* PC, UInputMappingContext* Imc, const UInputAction* Action, const FKey& From, const FKey& To)
{
	if (!Imc || !Action || !From.IsValid() || !To.IsValid() || From == To) return false;
	const FEnhancedActionKeyMapping* Src = nullptr;
	for (const FEnhancedActionKeyMapping& M : Imc->GetMappings()) if (M.Action == Action && M.Key == From) { Src = &M; break; }
	if (!Src) return false;
	auto Triggers = Src->Triggers;
	auto Modifiers = Src->Modifiers;
	Imc->UnmapKey(Action, From);
	FEnhancedActionKeyMapping& N = Imc->MapKey(Action, To);
	N.Triggers = Triggers;
	N.Modifiers = Modifiers;
	if (PC)
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
			if (UEnhancedInputLocalPlayerSubsystem* S = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
				S->RequestRebuildControlMappings();
	return true;
}

void FSunsetControls::ApplyCitySample(APlayerController* PC)
{
	bApplied = true;
	for (FRemap& R : Remaps)
	{
		UInputMappingContext* Imc = LoadObject<UInputMappingContext>(nullptr, *R.Imc);
		const UInputAction* Action = LoadObject<UInputAction>(nullptr, *R.Action);
		Remap(PC, Imc, Action, R.From, R.To);
	}
}

void FSunsetControls::RestoreCitySample()
{
	if (!bApplied) return;
	bApplied = false;
	for (int32 i = Remaps.Num() - 1; i >= 0; --i)
	{
		const FRemap& R = Remaps[i];
		UInputMappingContext* Imc = FindObject<UInputMappingContext>(nullptr, *R.Imc);
		const UInputAction* Action = FindObject<UInputAction>(nullptr, *R.Action);
		Remap(nullptr, Imc, Action, R.To, R.From);
	}
}

void FSunsetControls::Gather()
{
	CsRows.Reset();
	for (TObjectIterator<UInputMappingContext> It; It; ++It)
	{
		UInputMappingContext* Imc = *It;
		if (!Imc || Imc->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)) continue;
		const FString ImcPath = Imc->GetPathName();
		for (const FEnhancedActionKeyMapping& M : Imc->GetMappings())
		{
			const UInputAction* A = M.Action.Get();
			if (!A || !M.Key.IsValid()) continue;
			FCsRow R;
			R.Imc = Imc; R.Action = A; R.Key = M.Key; R.Default = M.Key;
			const FString ActionPath = A->GetPathName();
			for (const FRemap& X : Remaps) if (X.Imc == ImcPath && X.Action == ActionPath && X.To == M.Key) R.Default = X.From;
			R.Group = Short(Imc->GetName());
			R.Name = Short(A->GetName());
			CsRows.Add(R);
		}
	}
	CsRows.Sort([](const FCsRow& A, const FCsRow& B) { return A.Group != B.Group ? A.Group < B.Group : A.Name != B.Name ? A.Name < B.Name : A.Default.GetFName().LexicalLess(B.Default.GetFName()); });
}

// ------------------------------------------------------------------------------------------------------------------------ the screen

// The main page's rows: the graphics, the button names, the actions, then City Sample's page, everything back, and done.
// City Sample's page: its controls, then all of them back, and back to the main page.
int32 FSunsetControls::NumRows() const { return Page == 0 ? FirstAct + NumActs + 3 : CsRows.Num() + 2; }

void FSunsetControls::Build()
{
	Lines.Reset();
	Cursor = -1;
	auto Add = [this](const FString& Text, bool bHead, bool bSel) -> FSunsetControlsLine& { FSunsetControlsLine& L = Lines.AddDefaulted_GetRef(); L.Label = Text; L.bHeading = bHead; L.bSelectable = bSel; return L; };
	int32 Sel = 0;
	auto Pick = [&](int32 Index) { if (Sel++ == Row) Cursor = Index; };
	if (Page == 0)
	{
		{
			FSunsetControlsLine& L = Add(TEXT("Graphics"), false, true);
			L.NumCells = 1; L.Cells[0] = FString::Printf(TEXT("<   %s   >"), FSunsetCityGraphics::Name(FSunsetCityGraphics::Saved()));
			Pick(Lines.Num() - 1);
		}
		{
			FSunsetControlsLine& L = Add(TEXT("Controller buttons named"), false, true);
			L.NumCells = 1; L.Cells[0] = bPs ? TEXT("<   PlayStation   >") : TEXT("<   Xbox   >");
			Pick(Lines.Num() - 1);
		}
		FSunsetControlsLine& H = Add(TEXT("CONTROLS"), true, false);
		H.NumCells = 2; H.Cells[0] = TEXT("KEY"); H.Cells[1] = TEXT("CONTROLLER");
		for (int32 i = 0; i < NumActs; ++i)
		{
			FSunsetControlsLine& L = Add(Def(i).Name, false, true);
			L.NumCells = 2;
			if (bWaiting && Row == i + FirstAct) { L.Cells[0] = TEXT("press a key"); L.Cells[1] = TEXT("or a button"); }
			else
			{
				// (a second key, if it has one, is shown with the first: F1 / H)
				TArray<FString> Ks;
				for (int32 s = 0; s < 2; ++s) if (Keys[i][s].IsValid()) Ks.Add(KeyName(Keys[i][s]));
				L.Cells[0] = Ks.Num() ? FString::Join(Ks, TEXT(" / ")) : FString(TEXT("-"));
				L.Cells[1] = KeyName(Keys[i][2]);
			}
			Pick(Lines.Num() - 1);
		}
		Add(FString(), true, false);          // (a gap)
		Add(TEXT("City Sample's own controls (walking, driving, the drone)   >"), false, true);
		Pick(Lines.Num() - 1);
		Add(TEXT("Put everything back as it came"), false, true);
		Pick(Lines.Num() - 1);
		Add(TEXT("Done"), false, true);
		Pick(Lines.Num() - 1);
	}
	else
	{
		FString Group;
		for (int32 i = 0; i < CsRows.Num(); ++i)
		{
			const FCsRow& R = CsRows[i];
			if (R.Group != Group) { Group = R.Group; FSunsetControlsLine& H = Add(Group, true, false); H.NumCells = 2; H.Cells[0] = TEXT("KEY OR BUTTON"); H.Cells[1] = TEXT("AT FIRST"); }
			FSunsetControlsLine& L = Add(R.Name, false, true);
			L.NumCells = 2; L.bDim = true;
			L.Cells[0] = bWaiting && Row == i ? FString(TEXT("press...")) : (R.Key.IsAxis1D() || R.Key.IsAxis2D() ? KeyName(R.Key) + TEXT(" (fixed)") : KeyName(R.Key));
			L.Cells[1] = R.Default != R.Key ? KeyName(R.Default) : FString();
			Pick(Lines.Num() - 1);
		}
		if (CsRows.Num() == 0) Add(TEXT("(City Sample's controls are not loaded yet: walk or drive a little, then look again)"), false, false);
		Add(FString(), true, false);
		Add(TEXT("Put City Sample's all back as they came"), false, true);
		Pick(Lines.Num() - 1);
		Add(TEXT("<   Back"), false, true);
		Pick(Lines.Num() - 1);
	}
}

void FSunsetControls::Open(APlayerController* PC)
{
	bOpen = true; bWaiting = false; Page = 0; Row = 0;
	Gather();
	if (PC) UGameplayStatics::SetGamePaused(PC, true);
	Note(TEXT(""));
	Build();
}

void FSunsetControls::Close(APlayerController* PC)
{
	bOpen = false; bWaiting = false;
	if (PC) UGameplayStatics::SetGamePaused(PC, false);
	Save();
}

void FSunsetControls::Assign(APlayerController* PC, const FKey& K)
{
	bWaiting = false;
	if (Page == 0)
	{
		const int32 A = Row - FirstAct;
		if (A < 0 || A >= NumActs) return;
		// a button goes in the controller's column; a key (or a mouse button) is the action's key, the only one it has now
		const int32 Slot = K.IsGamepadKey() ? 2 : 0;
		TArray<FString> Took;
		for (int32 i = 0; i < NumActs; ++i)
			for (int32 s = 0; s < 3; ++s)
				if (Keys[i][s] == K && (i != A || s != Slot)) { Keys[i][s] = FKey(); if (i != A) Took.AddUnique(Def(i).Name); }
		Keys[A][Slot] = K;
		if (Slot == 0) Keys[A][1] = FKey();
		FString Also;
		for (const FCsRow& R : CsRows) if (R.Key == K) { Also = R.Name; break; }
		Note(Took.Num() ? FString::Printf(TEXT("%s was taken from: %s"), *KeyName(K), *FString::Join(Took, TEXT(", ")))
			: Also.Len() ? FString::Printf(TEXT("%s also does City Sample's \"%s\" (change that under City Sample's own controls if they clash)"), *KeyName(K), *Also) : FString());
	}
	else
	{
		if (!CsRows.IsValidIndex(Row)) return;
		FCsRow& R = CsRows[Row];
		if (K.IsGamepadKey() != R.Key.IsGamepadKey()) { Note(R.Key.IsGamepadKey() ? TEXT("This one is a controller button: press a button") : TEXT("This one is a key: press a key")); return; }
		UInputMappingContext* Imc = R.Imc.Get();
		const UInputAction* Action = R.Action.Get();
		if (!Remap(PC, Imc, Action, R.Key, K)) { Note(TEXT("That one could not be changed")); return; }
		const FString ImcPath = Imc->GetPathName(), ActionPath = Action->GetPathName();
		// keep one saved change per mapping: from what it was at first to what it is now (none if it is back as it was)
		int32 Found = INDEX_NONE;
		for (int32 i = 0; i < Remaps.Num(); ++i) if (Remaps[i].Imc == ImcPath && Remaps[i].Action == ActionPath && Remaps[i].To == R.Key) Found = i;
		if (Found == INDEX_NONE) Remaps.Add(FRemap{ ImcPath, ActionPath, R.Key, K });
		else if (Remaps[Found].From == K) Remaps.RemoveAt(Found);
		else Remaps[Found].To = K;
		bApplied = true;
		R.Key = K;
		Note(FString());
	}
	Save();
}

bool FSunsetControls::Tick(APlayerController* PC)
{
	if (!PC) return bOpen;
	if (!bApplied && Remaps.Num()) ApplyCitySample(PC);
	const float Dt = float(FApp::GetDeltaTime());
	auto P = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
	MessageTime -= Dt;
	if (MessageTime <= 0.f) Message.Reset();

	if (!bOpen)
	{
		const UWorld* W = PC->GetWorld();
		CreateHeld = PC->IsInputKeyDown(EKeys::Gamepad_Special_Left) ? CreateHeld + Dt : 0.f;
		if (W && !W->IsPaused() && (P(EKeys::M) || P(EKeys::F2) || CreateHeld > 1.f)) { CreateHeld = -100.f; Open(PC); return true; }
		return false;
	}

	if (bWaiting)
	{
		WaitTime += Dt;
		if (P(EKeys::M) || P(EKeys::F2) || WaitTime > 8.f) { bWaiting = false; Note(TEXT("Not changed")); Build(); return true; }
		if (WaitTime < 0.15f) { Build(); return true; }          // (not the press that started it)
		TArray<FKey> All;
		EKeys::GetAllKeys(All);
		for (const FKey& K : All) if (Choosable(K) && P(K)) { Assign(PC, K); break; }
		Build();
		return true;
	}

	// Up and down pick a line; Enter (Cross) changes it; left and right change the graphics and the button names; Backspace (Circle) goes
	// back from City Sample's page, or closes; M closes.
	const int32 N = NumRows();
	if (P(EKeys::Up) || P(EKeys::Gamepad_DPad_Up) || P(EKeys::Gamepad_LeftStick_Up) || P(EKeys::W)) Row = (Row + N - 1) % N;
	if (P(EKeys::Down) || P(EKeys::Gamepad_DPad_Down) || P(EKeys::Gamepad_LeftStick_Down) || P(EKeys::S)) Row = (Row + 1) % N;
	if (P(EKeys::PageUp) || P(EKeys::Gamepad_LeftTrigger)) Row = FMath::Max(0, Row - 12);
	if (P(EKeys::PageDown) || P(EKeys::Gamepad_RightTrigger)) Row = FMath::Min(N - 1, Row + 12);
	const bool bLeft = P(EKeys::Left) || P(EKeys::Gamepad_DPad_Left) || P(EKeys::Gamepad_LeftStick_Left) || P(EKeys::A);
	const bool bRight = P(EKeys::Right) || P(EKeys::Gamepad_DPad_Right) || P(EKeys::Gamepad_LeftStick_Right) || P(EKeys::D);
	const bool bOk = P(EKeys::Enter) || P(EKeys::SpaceBar) || P(EKeys::Gamepad_FaceButton_Bottom);
	const bool bBack = P(EKeys::BackSpace) || P(EKeys::Gamepad_FaceButton_Right);
	const int32 CsLine = FirstAct + NumActs;          // (the main page's line for City Sample's page; everything back and done follow it)

	if (P(EKeys::M) || P(EKeys::F2) || (bBack && Page == 0) || (bOk && Page == 0 && Row == CsLine + 2))
	{
		Close(PC);
		return true;
	}
	if (Page == 0)
	{
		if (Row == 0 && (bOk || bLeft || bRight))
		{
			const int32 Next = FSunsetCityGraphics::Next(FSunsetCityGraphics::Saved(), bLeft);
			FSunsetCityGraphics::Apply(PC->GetWorld(), Next);
			Note(FString::Printf(TEXT("Graphics: %s"), FSunsetCityGraphics::Name(Next)));
		}
		else if (Row == 1 && (bOk || bLeft || bRight)) { bPs = !bPs; Save(); }
		else if (bOk && Row >= FirstAct && Row < CsLine) { bWaiting = true; WaitTime = 0.f; }
		else if (bOk && Row == CsLine) { Page = 1; Row = 0; Gather(); }
		else if (bOk && Row == CsLine + 1)
		{
			for (int32 i = 0; i < NumActs; ++i) { const FDef& D = Def(i); Keys[i][0] = D.Key; Keys[i][1] = D.Key2; Keys[i][2] = D.Pad; }
			RestoreCitySample();
			Remaps.Reset();
			bPs = true;
			Note(TEXT("Every control is back as it came"));
			Save();
		}
	}
	else
	{
		const int32 Everything = CsRows.Num();
		if (bBack || (bOk && Row == Everything + 1)) { Page = 0; Row = CsLine; }
		else if (bOk && Row == Everything) { RestoreCitySample(); Remaps.Reset(); Gather(); Note(TEXT("City Sample's controls are back as they came")); Save(); }
		else if (bOk && CsRows.IsValidIndex(Row) && (CsRows[Row].Key.IsAxis1D() || CsRows[Row].Key.IsAxis2D())) Note(TEXT("A stick or a trigger's travel stays where it is"));
		else if (bOk && CsRows.IsValidIndex(Row)) { bWaiting = true; WaitTime = 0.f; }
	}
	Build();
	return true;
}
