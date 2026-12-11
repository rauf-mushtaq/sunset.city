// SETTINGS, changed in game and kept: M (or F2, or holding Create / View on the controller for a second) opens it, and M closes it. Two pages:
//   SUNSET CITY: the controller's button names, the graphics (Fast, Ultra, Cinematic), and the game's own actions (shooting, aiming, reloading, kicking, grenades, hostages, hold-ups, ducking...), two keys and a
//     controller button each, saved in GameUserSettings.ini, section [SunsetCity.Controls].
//   CITY SAMPLE: City Sample's own controls (walking, driving, the car door, the drone...), read from its input mapping contexts. A change is
//     made to them in memory while the game runs, saved in the same section, made again each time the game starts, and taken back out when it
//     stops (so City Sample's files are never changed).
// The controller's buttons are named the PlayStation way (Cross, Circle, Square, Triangle, L1, R2, Options...) or the Xbox way.
#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class APlayerController;
class UInputMappingContext;
class UInputAction;

enum class ESunsetAct : uint8 { Fire, Aim, Reload, Kick, Grenade, Hostage, HoldUp, NextWeapon, PrevWeapon, Duck, Help, Graphics, Mark, Jobs, Radio, Count };

// One line of the SETTINGS screen, as the HUD draws it.
struct FSunsetControlsLine
{
	FString Label;
	FString Cells[3];
	int32 NumCells = 0;
	bool bHeading = false;
	bool bSelectable = false;
	bool bDim = false;            // (the second cell of a City Sample line: what it was, shown dimmed)
};

struct SUNSETCITYGAME_API FSunsetControls
{
	static constexpr int32 NumActs = int32(ESunsetAct::Count);
	static constexpr int32 FirstAct = 2;          // (the first page's rows: the button names, the graphics, then the actions)
	FKey Keys[NumActs][3];        // key, second key, controller button

	void Load();
	void Save() const;
	bool Pressed(APlayerController* PC, ESunsetAct A) const;
	bool Down(APlayerController* PC, ESunsetAct A) const;
	FString Label(ESunsetAct A) const;          // "R / Square", for the help lines
	FString KeyName(const FKey& K) const;

	// City Sample's own controls: the saved changes are made on the first frame with a player, and taken back out when the game stops.
	void RestoreCitySample();

	// The SETTINGS screen. Returns true while it is open (the game is paused then, and takes no keys).
	bool Tick(APlayerController* PC);

	bool bOpen = false;
	bool bPs = true;              // PlayStation names for the controller's buttons
	int32 Page = 0;               // 0 Sunset City, 1 City Sample
	int32 Row = 0, Col = 0;
	bool bWaiting = false;
	FString Message;
	TArray<FSunsetControlsLine> Lines;     // what the HUD draws
	int32 Cursor = -1;                     // the line picked (an index in Lines)

private:
	struct FRemap { FString Imc, Action; FKey From, To; };
	struct FCsRow { TWeakObjectPtr<UInputMappingContext> Imc; TWeakObjectPtr<const UInputAction> Action; FKey Key, Default; FString Group, Name; };
	TArray<FRemap> Remaps;
	TArray<FCsRow> CsRows;
	bool bApplied = false;
	float WaitTime = 0.f, CreateHeld = 0.f, MessageTime = 0.f;

	void ApplyCitySample(APlayerController* PC);
	void Gather();
	void Build();
	void Open(APlayerController* PC);
	void Close(APlayerController* PC);
	void Assign(APlayerController* PC, const FKey& K);
	void Note(const FString& Text) { Message = Text; MessageTime = 5.f; }
	static bool Remap(APlayerController* PC, UInputMappingContext* Imc, const UInputAction* Action, const FKey& From, const FKey& To);
	int32 NumRows() const;
};
