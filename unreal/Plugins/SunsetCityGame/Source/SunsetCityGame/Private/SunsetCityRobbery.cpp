// More to rob than a till: a jeweller's cases (smash the glass, the alarm rings), an office's desks and safe, and what is worth taking in someone's
// house. Each thing can be taken once; a place is as it was again ten minutes later. What there is and where is in SunsetCityInteriorData.h (the
// rooms' spots "case", "loot" and "safe", and their pieces "take0", "glass0"...). The tills and the bank are in SunsetCityInteriors.cpp.
#include "SunsetCityDirector.h"
#include "SunsetCityRooms.h"
#include "SunsetCitySynth.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"

namespace SunsetRobbery
{
	const double Restock = 600.0;          // (seconds until a place that was robbed is as it was)
	const float CaseSeconds = 1.8f, LootSeconds = 2.2f, SafeSeconds = 9.f;
}

// Which thing a spot is: the first case, loot or safe of the room is 0, the next 1... (-1: nothing to take there).
int32 ASunsetCityDirector::TakeOf(int32 Spot) const
{
	if (BuiltRoom < 0) return -1;
	const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[BuiltRoom];
	int32 N = 0;
	for (int32 i = 0; i < R.NumSpots; ++i)
	{
		const char* Kind = R.Spots[i].Kind;
		if (!SunsetRooms::Is(Kind, "case") && !SunsetRooms::Is(Kind, "loot") && !SunsetRooms::Is(Kind, "safe")) continue;
		if (i == Spot) return N;
		++N;
	}
	return -1;
}

bool ASunsetCityDirector::IsTaken(int32 Take) const
{
	return Take >= 0 && Doors.IsValidIndex(BuiltFor) && (Doors[BuiltFor].Taken >> Take & 1u) != 0u;
}

// A piece or a thing of the room that goes when something is taken ("..._take2_X"), or the glass (or the safe's door) in front of it and what stands
// on it ("..._glass2_X"), or that is only there once that is broken ("..._shards2_X").
void ASunsetCityDirector::KeepTake(const FString& Token, UStaticMeshComponent* Part)
{
	for (int32 n = 0; n < 16; ++n)
	{
		const bool bGoods = Token.EndsWith(FString::Printf(TEXT("_take%d_X"), n)), bGlass = Token.EndsWith(FString::Printf(TEXT("_glass%d_X"), n)), bShards = Token.EndsWith(FString::Printf(TEXT("_shards%d_X"), n));
		if (!bGoods && !bGlass && !bShards) continue;
		FSunsetTake T;
		T.Number = n;
		T.bGlass = bGlass;
		T.bShards = bShards;
		if (bShards && Part) Part->SetVisibility(false);
		T.Part = Part;
		Takes.Add(T);
		return;
	}
}

// What was taken from the place before is gone from its room (and its glass broken), until it is restocked.
void ASunsetCityDirector::ShowTaken()
{
	if (Doors.IsValidIndex(BuiltFor) && Doors[BuiltFor].Taken != 0u && GetWorld()->GetTimeSeconds() - Doors[BuiltFor].RobbedAt > SunsetRobbery::Restock) Doors[BuiltFor].Taken = 0u;
	for (const FSunsetTake& T : Takes) if (IsValid(T.Part)) T.Part->SetVisibility(T.bShards == IsTaken(T.Number));
}

void ASunsetCityDirector::StartRobbing(APlayerController* PC, int32 Spot)
{
	const int32 Take = TakeOf(Spot);
	if (Take < 0 || InRoom < 0 || Robbing >= 0) return;
	if (IsTaken(Take)) { Note(TEXT("There is nothing left here.")); return; }
	const SunsetInteriorData::FSpot& S = SunsetInteriorData::Rooms[InRoom].Spots[Spot];
	Robbing = Spot;
	RobTime = 0.f;
	RobStage = 0;
	RobAt = PlayerLoc;
	const bool bCase = SunsetRooms::Is(S.Kind, "case");
	RobNeed = bCase ? SunsetRobbery::CaseSeconds : SunsetRooms::Is(S.Kind, "safe") ? SunsetRobbery::SafeSeconds : SunsetRobbery::LootSeconds;
	if (PlayerPawn.Get()) PlayerPawn->SetActorRotation(FRotator(0.f, S.Yaw, 0.f));
	if (bCase) PlayAction(TEXT("Punch"));
	else PlayMove(TEXT("Take"));
	if (PC && bCase) Rumble(0.5f, 0.12f, true);
}

void ASunsetCityDirector::UpdateRobbing(APlayerController* PC, float Real)
{
	if (Robbing < 0 || InRoom < 0) return;
	const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[InRoom];
	const SunsetInteriorData::FSpot& S = R.Spots[Robbing];
	const int32 Take = TakeOf(Robbing);
	const bool bCase = SunsetRooms::Is(S.Kind, "case"), bSafe = SunsetRooms::Is(S.Kind, "safe"), bHouse = SunsetRooms::Is(R.Kind, "house");
	if (FVector::Dist2D(PlayerLoc, RobAt) > 130.0)
	{
		Robbing = -1;
		Note(bSafe ? TEXT("You let go of the dial: start again.") : TEXT("You left it."));
		return;
	}
	const float Before = RobTime;
	RobTime += Real;

	if (bCase && RobStage == 0 && RobTime > 0.16f)
	{
		// the glass goes, and the alarm with it
		RobStage = 1;
		for (const FSunsetTake& T : Takes) if (T.Number == Take && (T.bGlass || T.bShards) && IsValid(T.Part)) T.Part->SetVisibility(T.bShards);
		if (PlayerGun) PlayerGun->Smash();
		Rumble(0.7f, 0.15f, true);
		if (Wanted < 2) SetWanted(2, TEXT("The jeweller's alarm is ringing"));
		bRobbedHere = true;
		PlayMove(TEXT("Take"));
	}
	if (bSafe)
	{
		// the dial: a click now and then, and it gives at the end
		if (FMath::FloorToInt(Before * 1.6f) != FMath::FloorToInt(RobTime * 1.6f)) { Rumble(0.12f, 0.05f, false); if (PlayerGun) PlayerGun->DoorSound(2); }
		if (FMath::FloorToInt(Before / 3.f) != FMath::FloorToInt(RobTime / 3.f)) PlayMove(TEXT("Take"));
	}
	if (RobTime < RobNeed) return;

	// taken
	Robbing = -1;
	if (Doors.IsValidIndex(BuiltFor) && Take >= 0) { Doors[BuiltFor].Taken |= 1u << Take; Doors[BuiltFor].RobbedAt = GetWorld()->GetTimeSeconds(); }
	for (const FSunsetTake& T : Takes) if (T.Number == Take && IsValid(T.Part)) T.Part->SetVisibility(T.bShards);
	const int64 Got = 100 * int64(bCase ? FMath::RandRange(15, 48) : bSafe ? FMath::RandRange(45, 130) : FMath::RandRange(2, 14));
	AddMoney(Got);
	Rumble(0.25f, 0.1f, false);
	AddCharge(bCase ? TEXT("Robbing a jeweller's") : TEXT("Burglary"));
	if (Job == 0 && (bCase || bSafe)) ++JobCount;
	// someone hears: a safe nearly always, a drawer now and then
	const float Heard = bSafe ? 0.85f : bHouse ? 0.3f : 0.4f;
	if (!bCase && FMath::FRand() < Heard && Wanted < (bSafe ? 2 : 1)) SetWanted(bSafe ? 2 : 1, bHouse ? TEXT("A neighbour called the police") : TEXT("A silent alarm went off"));
	const TCHAR* What = bCase ? TEXT("Watches, rings and gold: into the bag") : bSafe ? TEXT("The safe is empty: now get away") : TEXT("Into the bag");
	if (bCase || bSafe) Say(TEXT("+") + SunsetRooms::Cash(Got), What);
	else Note(FString::Printf(TEXT("+%s.  %s"), *SunsetRooms::Cash(Got), What));
}
