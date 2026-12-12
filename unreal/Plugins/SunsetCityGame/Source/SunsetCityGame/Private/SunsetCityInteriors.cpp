// Interiors: a corner shop, an apartment, a boxing gym and a garage to walk into.
//
//   City Sample's buildings are shells with nothing inside. Walk up to a building with your fists out (facing it, or right beside its wall) and
//   press E (the shop key):
//   each 50 m stretch of street is one place, and always the same one. Half are corner shops; the rest are apartments and garages for sale
//   and boxing gyms. The bottom of the screen says which, as you face it.
//   The rooms are built from Poly Haven's free (CC0) models and textures. The one-click script downloads them and the editor imports them
//   (Interiors/sunset_interiors.py), listing them in Saved\SunsetCityInteriors.txt. SunsetCityInteriorData.h says where everything goes; it is
//   made by unreal/tools/interiors/rooms.mjs. A room is built out of sight, deep under the street where you stand, and the screen fades while
//   you are taken into it. E by the door inside takes you back out where you were.
//   While you are in, the sun, the sky and the fog are switched off, the street's sound is turned down and the police wait outside: stars do
//   not go down, and no one comes in after you.
//
//   Inside, the bottom of the screen says what E does where you stand:
//     the shop's counter: buy (the shop's menu); with a gun out, hold up the till (the clerk puts their hands up).
//     an apartment ($25,000, bought at its door): the fridge (+25 health) and the bed (full health, and the game is saved). After the cells
//       or the hospital you are let out at your door, and H on the radar is your home.
//     a boxing gym ($1,500 membership, for every gym): the heavy bags, the speed bag and the weights. A few seconds of training makes your
//       punches and kicks harder, up to ten times, a minute apart.
//     a garage ($15,000): get out of a car by its door, then go in, and the car is kept inside (one car). E by it takes it back out. G on
//       the radar is your garage.
//   Without the interiors (no Saved\SunsetCityInteriors.txt), E at a shop front opens the shop's menu, as before.
#include "SunsetCityDirector.h"
#include "SunsetCityArmedAnim.h"
#include "SunsetCityInteriorData.h"
#include "SunsetCitySynth.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "AudioDevice.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/UObjectIterator.h"

// (Names here are always written in full, SunsetRooms:: and SunsetInteriorData::, as the build may put this file together with the others.)
namespace SunsetRooms
{
	const TCHAR* const Section = TEXT("SunsetCity");
	const float FadeOut = 0.35f, FadeHold = 0.8f, FadeIn = 0.6f, SleepHold = 2.5f;
	const float CellSize = 5000.f;                 // (one place to each 50 m of street)
	const int64 HomePrice = 25000, GaragePrice = 15000, GymPrice = 1500;
	const float TrainSeconds = 5.f;
	const int32 MaxStrength = 10;
	const int32 NumRooms = UE_ARRAY_COUNT(SunsetInteriorData::Rooms);
	enum EPlace : int32 { Shop = 0, Home = 1, Gym = 2, Garage = 3 };
	const char* const PlaceKinds[4] = { "shop", "home", "gym", "garage" };
	const TCHAR* const ClothesNames[] = { TEXT("Tint"), TEXT("BodyTint"), TEXT("Body Tint"), TEXT("BaseColor"), TEXT("Base Color"), TEXT("Color") };

	FString Str(const char* S) { return FString(ANSI_TO_TCHAR(S)); }
	bool Is(const char* A, const char* B) { return A && B && FCStringAnsi::Strcmp(A, B) == 0; }
	FString Cash(int64 N) { return TEXT("$") + FText::AsNumber(N).ToString(); }

	int32 RoomOf(int32 Place)
	{
		if (Place < 0 || Place > 3) return -1;
		for (int32 i = 0; i < NumRooms; ++i) if (Is(SunsetInteriorData::Rooms[i].Kind, PlaceKinds[Place])) return i;
		return -1;
	}

	FIntPoint CellOf(const FVector& P) { return FIntPoint(FMath::FloorToInt(float(P.X) / CellSize), FMath::FloorToInt(float(P.Y) / CellSize)); }

	// Which place a stretch of street is: the same every game (a mix of its square's numbers, not a random roll).
	int32 PlaceOf(const FIntPoint& C)
	{
		uint32 H = uint32(C.X) * 73856093u ^ uint32(C.Y) * 19349663u;
		H ^= H >> 13;
		H *= 0x5bd1e995u;
		H ^= H >> 15;
		const uint32 N = H % 100u;
		return N < 50u ? Shop : N < 70u ? Home : N < 85u ? Gym : Garage;
	}

	const SunsetInteriorData::FSpot* FindSpot(const SunsetInteriorData::FRoom& R, const char* Kind)
	{
		for (int32 i = 0; i < R.NumSpots; ++i) if (Is(R.Spots[i].Kind, Kind)) return &R.Spots[i];
		return nullptr;
	}

	UMaterialInstanceDynamic* Tint(UMaterialInterface* Base, UObject* Outer, const FLinearColor& Color)
	{
		if (!Base) return nullptr;
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, Outer);
		if (D) D->SetVectorParameterValue(TEXT("Color"), Color);
		return D;
	}

	// A door kept between games: its 50 m square, where you stood and which way you face coming out.
	FString DoorText(const FIntPoint& C, const FVector& L, float Yaw)
	{
		return FString::Printf(TEXT("%d,%d,%.0f,%.0f,%.0f,%.1f"), C.X, C.Y, L.X, L.Y, L.Z, Yaw);
	}

	bool ParseDoor(const FString& S, FIntPoint& C, FVector& L, float& Yaw)
	{
		TArray<FString> P;
		S.ParseIntoArray(P, TEXT(","), true);
		if (P.Num() != 6) return false;
		C = FIntPoint(FCString::Atoi(*P[0]), FCString::Atoi(*P[1]));
		L = FVector(FCString::Atod(*P[2]), FCString::Atod(*P[3]), FCString::Atod(*P[4]));
		Yaw = FCString::Atof(*P[5]);
		return true;
	}

	const TCHAR* PlaceName(int32 Place)
	{
		switch (Place)
		{
		case Shop: return TEXT("corner shop");
		case Home: return TEXT("apartment");
		case Gym: return TEXT("boxing gym");
		default: return TEXT("garage");
		}
	}
}

// ------------------------------------------------------------------------------------------------------------------------ what there is

void ASunsetCityDirector::LoadInteriors()
{
	InteriorPaths.Reset();
	InteriorMeshes.Reset();
	RoomReady.Reset();
	const FString File = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCityInteriors.txt"));
	TArray<FString> Lines;
	if (FFileHelper::LoadFileToStringArray(Lines, *File))
	{
		for (const FString& Raw : Lines)
		{
			const FString Line = Raw.TrimStartAndEnd();
			if (Line.StartsWith(TEXT("#warning"))) { UE_LOG(LogTemp, Warning, TEXT("Sunset City interiors: %s"), *Line.Mid(9)); continue; }
			FString Key, Path;
			if (Line.IsEmpty() || Line.StartsWith(TEXT("#")) || !Line.Split(TEXT("="), &Key, &Path)) continue;
			InteriorPaths.Add(Key.TrimStartAndEnd(), Path.TrimStartAndEnd());
		}
	}
	else UE_LOG(LogTemp, Log, TEXT("Sunset City: no %s, so no interiors (E at a shop front opens the shop's menu)."), *File);

	// A room can be used when nearly all of its pieces are there, its floor and walls among them. A missing model is only left out.
	int32 Ready = 0;
	for (int32 i = 0; i < SunsetRooms::NumRooms; ++i)
	{
		const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[i];
		int32 Have = 0;
		bool bFloor = false;
		for (int32 p = 0; p < R.NumPieces; ++p)
		{
			const FString Tok = SunsetRooms::Str(R.Pieces[p]);
			if (!InteriorPaths.Contains(Tok)) continue;
			++Have;
			bFloor |= Tok.EndsWith(TEXT("_floor_X"));
		}
		const bool bOk = bFloor && R.NumPieces > 0 && Have * 10 >= R.NumPieces * 8;
		RoomReady.Add(bOk);
		if (bOk) ++Ready;
		if (InteriorPaths.Num() > 0)
			UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: %s, %d of %d pieces%s"), *SunsetRooms::Str(R.Name), Have, R.NumPieces, bOk ? TEXT("") : TEXT(" (not enough: left out)"));
	}
	bInteriors = Ready > 0;

	// what you own, and how strong you are
	if (GConfig)
	{
		FString V;
		bOwnHome = GConfig->GetString(SunsetRooms::Section, TEXT("Home"), V, GGameUserSettingsIni) && SunsetRooms::ParseDoor(V, HomeCell, HomeDoor, HomeDoorYaw);
		bOwnGarage = GConfig->GetString(SunsetRooms::Section, TEXT("Garage"), V, GGameUserSettingsIni) && SunsetRooms::ParseDoor(V, GarageCell, GarageDoor, GarageDoorYaw);
		int32 G = 0;
		GConfig->GetInt(SunsetRooms::Section, TEXT("Gym"), G, GGameUserSettingsIni);
		bGym = G != 0;
		GConfig->GetInt(SunsetRooms::Section, TEXT("Strength"), GymStrength, GGameUserSettingsIni);
		GymStrength = FMath::Clamp(GymStrength, 0, SunsetRooms::MaxStrength);
		StoredCar.Empty();
		GConfig->GetString(SunsetRooms::Section, TEXT("GarageCar"), StoredCar, GGameUserSettingsIni);
	}
	if (bOwnHome)
	{
		// (your door is where you are let out after the cells or the hospital)
		HomeLoc = HomeDoor;
		HomeRot = FRotator(0.f, HomeDoorYaw, 0.f);
		bHaveHome = true;
	}
}

void ASunsetCityDirector::SaveInteriors()
{
	if (!GConfig) return;
	const TCHAR* S = SunsetRooms::Section;
	if (bOwnHome) GConfig->SetString(S, TEXT("Home"), *SunsetRooms::DoorText(HomeCell, HomeDoor, HomeDoorYaw), GGameUserSettingsIni);
	else GConfig->RemoveKey(S, TEXT("Home"), GGameUserSettingsIni);
	if (bOwnGarage) GConfig->SetString(S, TEXT("Garage"), *SunsetRooms::DoorText(GarageCell, GarageDoor, GarageDoorYaw), GGameUserSettingsIni);
	else GConfig->RemoveKey(S, TEXT("Garage"), GGameUserSettingsIni);
	GConfig->SetInt(S, TEXT("Gym"), bGym ? 1 : 0, GGameUserSettingsIni);
	GConfig->SetInt(S, TEXT("Strength"), GymStrength, GGameUserSettingsIni);
	GConfig->SetString(S, TEXT("GarageCar"), *StoredCar, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

// ------------------------------------------------------------------------------------------------------------------------ doors

// The wall ahead, close enough to be a door: what a hold-up or the shop needs too (still, upright, not a car or a person).
bool ASunsetCityDirector::DoorAhead(FHitResult& H) const
{
	return WallAhead(H);
}

namespace SunsetRooms
{
	// What was hit, for the note and the log: its actor's name, or the city's fixed scenery when it has none.
	static FString WhatIs(const FHitResult& Got)
	{
		if (const AActor* Thing = Got.GetActor()) return Thing->GetName().Left(60);
		return Got.GetComponent() ? GetNameSafe(Got.GetComponent()).Left(60) : FString(TEXT("the city's fixed scenery"));
	}

	// What can be a door: upright, not a person or a car, not something loose, and not small (a bin, a parking meter). Not: why not, if not.
	// (Whether a thing can move is not asked: City Sample's buildings can be made movable, and then no door was ever found.)
	// Something solid with no part or actor behind it is the city's fixed scenery: in Unreal 5.6 City Sample's buildings can come in as bare
	// collision with no object of their own (so every door was turned down as "not a thing"). Its size cannot be asked, so it counts when it is
	// head-high (bTall: something was hit at head height that way too), which a bin or a bollard is not.
	static bool WallLike(const FHitResult& Got, bool bTall, FString& Not)
	{
		const AActor* Thing = Got.GetActor();
		const UPrimitiveComponent* Part = Got.GetComponent();
		if (FMath::Abs(Got.ImpactNormal.Z) >= 0.5f) { Not = TEXT("a step, a slope or the ground"); return false; }
		if (!Part && !Thing)
		{
			if (!bTall) Not = TEXT("something low that is part of the city's fixed scenery");
			return bTall;
		}
		if (!Part) { Not = TEXT("a thing with no solid part"); return false; }
		if (Cast<APawn>(Thing) || (Thing && Thing->FindComponentByClass<UChaosVehicleMovementComponent>())) { Not = TEXT("a person or a car"); return false; }
		if (Part->IsSimulatingPhysics()) { Not = TEXT("loose"); return false; }
		const FVector Size = Part->Bounds.BoxExtent;
		if (FMath::Max(Size.X, Size.Y) < 40.0 || Size.Z < 90.0) { Not = TEXT("too small to be a door"); return false; }
		return true;
	}
}

// The wall in front of the player or right beside them. Looked for all around except behind, 3 m out ahead (where the camera looks or the
// player faces) and 1.5 m to the sides, at head, chest and waist height, three ways: as what stops the player walking (a ball swept with the
// player's own collision, as the walking itself does it), as any static or dynamic object, and as a line of sight. The nearest wall wins,
// what is ahead before what is to the side. Why: what was nearest, if there is no wall (for the note on the screen). bTell: say it in the log.
bool ASunsetCityDirector::WallAhead(FHitResult& H, bool bTell, FString* Why) const
{
	const APawn* Me = PlayerPawn.Get();
	UWorld* W = GetWorld();
	if (!Me || !W) { if (Why) *Why = TEXT("no player"); return false; }
	const ACharacter* Body = Cast<ACharacter>(Me);
	const UCapsuleComponent* Cap = Body ? Body->GetCapsuleComponent() : Me->FindComponentByClass<UCapsuleComponent>();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetDoor), false, Me);
	Q.AddIgnoredActor(this);
	if (RoomActor) Q.AddIgnoredActor(RoomActor.Get());
	FCollisionResponseParams Stops;
	ECollisionChannel StopsChannel = ECC_Pawn;
	if (Cap)
	{
		Cap->InitSweepCollisionParams(Q, Stops);
		StopsChannel = Cap->GetCollisionObjectType();
	}
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionShape Ball = FCollisionShape::MakeSphere(18.f);

	FVector Looks = CamRot.Vector(), Faces = Me->GetActorForwardVector();
	Looks.Z = 0.0;
	Faces.Z = 0.0;
	Looks = Looks.GetSafeNormal();
	Faces = Faces.GetSafeNormal();
	if (Looks.IsNearlyZero()) Looks = Faces;
	if (Faces.IsNearlyZero()) Faces = Looks;
	if (Looks.IsNearlyZero()) { if (Why) *Why = TEXT("no way to look"); return false; }
	const float HalfHeight = Cap ? Cap->GetScaledCapsuleHalfHeight() : 90.f;
	const float Heights[3] = { HalfHeight * 0.7f, HalfHeight * 0.3f, HalfHeight * -0.2f };          // (from the middle of the body: head, chest, waist)

	bool bFound = false;
	float BestScore = TNumericLimits<float>::Max(), NearestOther = TNumericLimits<float>::Max();
	FString Other;
	for (int32 Turn = 0; Turn < 16; ++Turn)
	{
		const FVector Dir = Looks.RotateAngleAxis(22.5 * Turn, FVector::UpVector);
		const float Ahead = float(FMath::Max(FVector::DotProduct(Dir, Looks), FVector::DotProduct(Dir, Faces)));
		if (Ahead < -0.2f) continue;          // (not behind)
		const float Reach = Ahead > 0.64f ? 300.f : 150.f;
		float HeadHigh = TNumericLimits<float>::Max();          // (how far away something was hit at head height, this way)
		for (int32 Level = 0; Level < 3; ++Level)
		{
			const FVector From(PlayerLoc.X, PlayerLoc.Y, PlayerLoc.Z + Heights[Level]);
			const FVector To = From + Dir * Reach;
			for (int32 How = 0; How < 3; ++How)
			{
				FHitResult Got;
				const bool bHit = How == 0 ? W->SweepSingleByChannel(Got, From, To, FQuat::Identity, StopsChannel, Ball, Q, Stops)
					: How == 1 ? W->LineTraceSingleByObjectType(Got, From, To, Solid, Q)
					: W->LineTraceSingleByChannel(Got, From, To, ECC_Visibility, Q);
				if (!bHit) continue;
				if (Level == 0) HeadHigh = FMath::Min(HeadHigh, Got.Distance);
				FString Not;
				if (SunsetRooms::WallLike(Got, Level == 0 || HeadHigh < Got.Distance + 60.f, Not))
				{
					const float Score = Got.Distance - 100.f * Ahead;
					if (Score < BestScore) { BestScore = Score; H = Got; bFound = true; }
				}
				else if (Got.Distance < NearestOther)
				{
					NearestOther = Got.Distance;
					Other = FString::Printf(TEXT("the nearest thing, %.1f m away, was %s: %s"), Got.Distance / 100.f, *SunsetRooms::WhatIs(Got), *Not);
				}
			}
		}
	}
	// Nothing found by looking: the wall the player last walked into, if that was a moment ago and it is still right by them. (The player's
	// own movement says what stopped it, so this works whatever the building's collision is made of.)
	const double BumpAge = W->GetTimeSeconds() - LastBumpTime;
	const float BumpReach = (Cap ? Cap->GetScaledCapsuleRadius() : 40.f) + 60.f;
	bool bByBump = false;
	if (!bFound && LastBump.bBlockingHit && BumpAge < 2.0 && FVector::Dist2D(LastBump.ImpactPoint, PlayerLoc) < BumpReach)
	{
		H = LastBump;
		bFound = true;
		bByBump = true;
	}
	const FString Said = bByBump ? FString::Printf(TEXT("the wall you walked into, %s"), *SunsetRooms::WhatIs(H))
		: bFound ? FString::Printf(TEXT("a wall, %s, %.1f m away"), *SunsetRooms::WhatIs(H), H.Distance / 100.f)
		: Other.IsEmpty() ? FString(TEXT("nothing solid within 3 m ahead or 1.5 m to the side; walk into the wall, then press it")) : Other;
	if (Why) *Why = Said;
	if (bTell)
	{
		static int32 Told = 0;
		if (Told++ < 40)
		{
			// (and what the player last walked into, however long ago: what a building's collision is, if the looking finds nothing)
			const UPrimitiveComponent* BumpPart = LastBump.GetComponent();
			const FString Bumped = !LastBump.bBlockingHit ? FString(TEXT("nothing yet"))
				: FString::Printf(TEXT("%s (%s, type %d, profile %s, %s, size %s) %.1f s ago, %.0f cm away"), *GetNameSafe(LastBump.GetActor()), *GetNameSafe(BumpPart),
					BumpPart ? int32(BumpPart->GetCollisionObjectType()) : -1, BumpPart ? *BumpPart->GetCollisionProfileName().ToString() : TEXT("-"),
					BumpPart && BumpPart->GetMobility() == EComponentMobility::Movable ? TEXT("movable") : TEXT("fixed"),
					BumpPart ? *(BumpPart->Bounds.BoxExtent * 2.0).ToCompactString() : TEXT("-"), BumpAge, FVector::Dist2D(LastBump.ImpactPoint, PlayerLoc));
			UE_LOG(LogTemp, Log, TEXT("Sunset City: door check at %s (walking collision: channel %d%s): %s. Last walked into: %s"), *PlayerLoc.ToCompactString(),
				int32(StopsChannel), Cap ? TEXT("") : TEXT(", no capsule"), *Said, *Bumped);
		}
	}
	return bFound;
}

void ASunsetCityDirector::PlayerBumped(AActor* SelfActor, AActor* OtherActor, FVector, const FHitResult& Hit)
{
	UWorld* W = GetWorld();
	if (!W || !SelfActor || SelfActor != PlayerPawn.Get()) return;
	if (FMath::Abs(Hit.ImpactNormal.Z) >= 0.5f) return;          // (the ground, a step, a slope)
	if (Cast<APawn>(OtherActor) || (OtherActor && OtherActor->FindComponentByClass<UChaosVehicleMovementComponent>())) return;          // (a person, a car)
	if (const UPrimitiveComponent* Part = Hit.GetComponent()) { if (Part->IsSimulatingPhysics()) return; }          // (something loose)
	LastBump = Hit;
	LastBumpTime = W->GetTimeSeconds();
}

// E (the shop key). True when it was for a door or for something inside; false leaves it to the hold-up and the shop, as before.
bool ASunsetCityDirector::InteriorKey(APlayerController* PC)
{
	if (!bInteriors) return false;
	if (DoorPhase != 0) return true;
	if (InRoom >= 0)
	{
		if (Train >= 0.f || HoldUp >= 0.f) return true;
		if (!bOnFoot) { Note(FString::Printf(TEXT("Get out of the car first: %s by its space takes it out to the street."), *Controls.Label(ESunsetAct::HoldUp))); return true; }
		const int32 Spot = SpotHere();
		if (Spot >= 0) UseSpot(PC, Spot);
		else Note(TEXT("Nothing to do just here. The way out is the door you came in by."));
		return true;
	}
	if (!bOnFoot || Weapon != 0) return false;          // (a gun out: the hold-up, as before)
	FHitResult H;
	if (!DoorAhead(H)) return false;
	const FIntPoint Cell = SunsetRooms::CellOf(H.ImpactPoint);
	const int32 Place = SunsetRooms::PlaceOf(Cell);
	const int32 Room = SunsetRooms::RoomOf(Place);
	if (Room < 0 || !RoomReady.IsValidIndex(Room) || !RoomReady[Room])
	{
		UE_LOG(LogTemp, Log, TEXT("Sunset City: door check: a wall (%s), but its room (%d) is not ready"), *GetNameSafe(H.GetActor()), Room);
		if (Weapon == 0) Note(FString::Printf(TEXT("The room for this door (the %s) did not come in when the game was set up: the shop's menu instead."), SunsetRooms::PlaceName(Place)));
		return false;
	}
	if (Wanted > 0) { Note(TEXT("Not with the police after you: lose them first.")); return true; }
	if (Hostage.IsValid()) { Note(TEXT("Let your hostage go first.")); return true; }
	PendingCell = Cell;
	PendingAt = H.ImpactPoint;
	PendingOut = PlayerLoc;
	PendingYaw = float(H.ImpactNormal.Rotation().Yaw);
	PendingRoom = Room;
	const bool bMine = (Place == SunsetRooms::Home && bOwnHome && Cell == HomeCell) || (Place == SunsetRooms::Garage && bOwnGarage && Cell == GarageCell);
	if (Place == SunsetRooms::Shop || bMine || (Place == SunsetRooms::Gym && bGym)) StartDoor(PC, Room, 1);
	else OpenMenu(PC, Place == SunsetRooms::Home ? 3 : Place == SunsetRooms::Garage ? 4 : 5);
	return true;
}

// A fade under way: 1 going in, 2 going out, 3 sleeping, 4 going out with the car.
void ASunsetCityDirector::StartDoor(APlayerController* PC, int32 Room, int32 Phase)
{
	if (Phase == 1)
	{
		DoorCell = PendingCell;
		DoorAt = PendingAt;
		DoorOut = PendingOut;
		DoorOutYaw = PendingYaw;
	}
	DoorPhase = Phase;
	DoorRoom = Room;
	DoorTime = 0.f;
	DoorSkip = 0;
	bDoorDone = false;
	Hud.Prompt.Empty();
	if (PC) PC->SetIgnoreMoveInput(true);
}

void ASunsetCityDirector::UpdateInterior(APlayerController* PC, float Real)
{
	if (bInCar && PlayerPawn.Get()) LastCar = PlayerPawn.Get();          // (for the garage: the car you got out of)
	if (!bInteriors) { Hud.Prompt.Empty(); Hud.Fade = 0.f; return; }

	// the screen going dark, what happens behind it, and the room (or the street) coming up
	if (DoorPhase != 0)
	{
		if (DoorSkip > 0) --DoorSkip;
		else DoorTime += Real;
		const float Hold = DoorPhase == 3 ? SunsetRooms::SleepHold : SunsetRooms::FadeHold;
		if (!bDoorDone && DoorTime >= SunsetRooms::FadeOut)
		{
			bDoorDone = true;
			bool bOk = true;
			switch (DoorPhase)
			{
			case 1: bOk = GoIn(PC, DoorRoom); break;
			case 2: GoOut(PC); break;
			case 4: GoOut(PC); ParkOutside(); break;
			default:
				// sleeping: full health, and the game saved
				Health = 100.f;
				SinceHurt = 100.f;
				SaveProgress();
				SaveInteriors();
				Say(TEXT("SLEPT"), TEXT("Full health. The game is saved."));
				break;
			}
			// (building a room makes for a long frame: the dark lasts its full time after it, for the lighting and textures to settle)
			DoorTime = SunsetRooms::FadeOut;
			DoorSkip = 2;
			if (!bOk) DoorTime = SunsetRooms::FadeOut + Hold;
		}
		const float T = DoorTime;
		Hud.Fade = T < SunsetRooms::FadeOut ? T / SunsetRooms::FadeOut : T < SunsetRooms::FadeOut + Hold ? 1.f
			: FMath::Clamp(1.f - (T - SunsetRooms::FadeOut - Hold) / SunsetRooms::FadeIn, 0.f, 1.f);
		if (T >= SunsetRooms::FadeOut + Hold + SunsetRooms::FadeIn)
		{
			DoorPhase = 0;
			Hud.Fade = 0.f;
			if (PC) PC->ResetIgnoreMoveInput();
		}
		Hud.Prompt.Empty();
		return;
	}
	Hud.Fade = 0.f;

	if (InRoom >= 0)
	{
		UpdateTraining(PC, Real);
		// the clerk puts their hands up while the till is emptied (if there is a move for it)
		if (IsValid(Clerk))
		{
			if (USunsetArmedAnim* Anim = Cast<USunsetArmedAnim>(Clerk->GetMesh()->GetAnimInstance()))
			{
				UAnimSequenceBase* Up = Cast<UAnimSequenceBase>(LyraAsset(TEXT("HandsUp")));
				if (Up && Up->IsA<UAnimMontage>()) Up = nullptr;
				if (Up)
				{
					Anim->Keep.AddUnique(Up);
					Anim->Anims.Idle = HoldUp >= 0.f ? Up : ClerkIdle.Get();
				}
			}
		}
		const int32 Spot = (Train < 0.f && HoldUp < 0.f && bOnFoot) ? SpotHere() : -1;
		Hud.Prompt = Spot >= 0 ? SpotPrompt(Spot) : FString();
		return;
	}

	// in the street: what the wall ahead is (a few times a second, on foot and nearly still)
	DoorScan -= Real;
	if (DoorScan <= 0.f)
	{
		DoorScan = 0.2f;
		DoorPrompt.Empty();
		FHitResult H;
		if (bOnFoot && MenuKind == 0 && HoldUp < 0.f && CustodyKind == 0 && PlayerVel.Size2D() < 250.f && DoorAhead(H))
		{
			const FIntPoint Cell = SunsetRooms::CellOf(H.ImpactPoint);
			const int32 Place = SunsetRooms::PlaceOf(Cell);
			const int32 Room = SunsetRooms::RoomOf(Place);
			const FString Key = Controls.Label(ESunsetAct::HoldUp) + TEXT("   ");
			if (Room >= 0 && RoomReady.IsValidIndex(Room) && RoomReady[Room])
			{
				FString Name = SunsetRooms::PlaceName(Place);
				if (Weapon != 0) DoorPrompt = Key + (Place == SunsetRooms::Shop ? TEXT("hold up the shop") : TEXT("hold up the place"));
				else if (Wanted > 0) { Name[0] = FChar::ToUpper(Name[0]); DoorPrompt = Name + TEXT(": not while the police are after you"); }
				else if (Place == SunsetRooms::Shop) DoorPrompt = Key + TEXT("go in: corner shop");
				else if (Place == SunsetRooms::Home)
					DoorPrompt = bOwnHome && Cell == HomeCell ? Key + TEXT("go in: home") : Key + TEXT("apartment for sale, ") + SunsetRooms::Cash(SunsetRooms::HomePrice);
				else if (Place == SunsetRooms::Garage)
					DoorPrompt = bOwnGarage && Cell == GarageCell ? Key + TEXT("go in: your garage") : Key + TEXT("garage for sale, ") + SunsetRooms::Cash(SunsetRooms::GaragePrice);
				else DoorPrompt = bGym ? Key + TEXT("go in: boxing gym") : Key + TEXT("boxing gym, membership ") + SunsetRooms::Cash(SunsetRooms::GymPrice);
			}
		}
	}
	Hud.Prompt = DoorPrompt;
}

// ------------------------------------------------------------------------------------------------------------------------ going in and out

// Somewhere out of sight for the room: under the street where you are (deeper, if something is there), else high above it.
bool ASunsetCityDirector::FindRoomSpot(int32 Room, FVector& Out) const
{
	const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[Room];
	const AWorldSettings* WS = GetWorld()->GetWorldSettings();
	const double KillZ = WS ? double(WS->KillZ) : -1.0e7;
	const double Street = bHaveGround ? PlayerGround.Z : PlayerLoc.Z - 90.0;
	const FVector Half(R.SizeX * 0.5f + 150.f, R.SizeY * 0.5f + 150.f, R.SizeZ * 0.5f + 150.f);
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
	Obj.AddObjectTypesToQuery(ECC_Pawn);
	Obj.AddObjectTypesToQuery(ECC_PhysicsBody);
	Obj.AddObjectTypesToQuery(ECC_Vehicle);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetRoomSpot), false, this);
	if (PlayerPawn.Get()) Q.AddIgnoredActor(PlayerPawn.Get());
	for (const double Off : { -3000.0, -4500.0, -7000.0, -11000.0, 60000.0 })
	{
		const FVector O(FMath::RoundToDouble(PlayerLoc.X), FMath::RoundToDouble(PlayerLoc.Y), FMath::RoundToDouble(Street + Off));
		if (O.Z - 400.0 < KillZ) continue;
		const FVector Mid = O + FVector(R.SizeX * 0.5f, 0.f, R.SizeZ * 0.5f);
		if (GetWorld()->OverlapAnyTestByObjectType(Mid, FQuat::Identity, Obj, FCollisionShape::MakeBox(Half), Q)) continue;
		Out = O;
		return true;
	}
	return false;
}

bool ASunsetCityDirector::GoIn(APlayerController* PC, int32 Room)
{
	FVector O;
	if (!FindRoomSpot(Room, O))
	{
		Note(TEXT("This door is locked: try another building."));
		UE_LOG(LogTemp, Warning, TEXT("Sunset City interiors: no room out of sight under or above %s"), *PlayerLoc.ToString());
		return false;
	}
	const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[Room];
	const bool bGarage = SunsetRooms::Is(R.Kind, "garage");
	RoomOrigin = O;
	InRoom = Room;
	Train = -1.f;

	// a garage: the car you got out of by its door goes in with you (one car)
	bool bCarIn = false;
	if (bGarage && StoredCar.IsEmpty())
	{
		APawn* Car = LastCar.Get();
		if (IsValid(Car) && Car != PlayerPawn.Get() && !CopOf(Car) && FVector::Dist2D(Car->GetActorLocation(), DoorAt) < 1500.0 && Car->GetVelocity().Size() < 200.0)
		{
			StoredCar = Car->GetClass()->GetPathName();
			Car->Destroy();
			LastCar.Reset();
			SaveInteriors();
			bCarIn = true;
		}
	}

	HideOutside(true);
	BuildRoom(Room);
	if (SunsetRooms::Is(R.Kind, "shop")) SpawnClerk();
	if (bGarage) SpawnKeptCar();

	float Half = 92.f;
	if (const ACharacter* Ch = Cast<ACharacter>(PlayerPawn.Get())) if (Ch->GetCapsuleComponent()) Half = Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	MovePlayer(PC, O + FVector(R.SpawnX, R.SpawnY, Half + 3.f), R.SpawnYaw);
	SetStreetSound(0.3f);

	FString Sub;
	const FString Key = Controls.Label(ESunsetAct::HoldUp);
	if (SunsetRooms::Is(R.Kind, "shop")) Sub = Key + TEXT(" at the counter: buy, or with a gun out, hold up the till");
	else if (SunsetRooms::Is(R.Kind, "home")) Sub = TEXT("Home. ") + Key + TEXT(" at the bed: sleep and save; at the fridge: eat");
	else if (SunsetRooms::Is(R.Kind, "gym")) Sub = Key + FString::Printf(TEXT(" at a bag or the weights: train (strength %d of %d)"), GymStrength, SunsetRooms::MaxStrength);
	else if (bCarIn) Sub = TEXT("Your car is kept here");
	else if (!StoredCar.IsEmpty()) Sub = TEXT("Your car is here. ") + Key + TEXT(" by it: take it out");
	else Sub = TEXT("Get out of a car by the door outside, then come in: it is kept here");
	Say(SunsetRooms::Str(R.Title), Sub);
	return true;
}

void ASunsetCityDirector::GoOut(APlayerController* PC)
{
	ClearRoom();
	HideOutside(false);
	SetStreetSound(1.f);
	InRoom = -1;
	Train = -1.f;
	MovePlayer(PC, DoorOut, DoorOutYaw);
}

// Out at once, with no fade (busted or wasted inside, or the game ending): everything outside as it was.
void ASunsetCityDirector::EndInteriorNow()
{
	DoorPhase = 0;
	Hud.Fade = 0.f;
	Hud.Prompt.Empty();
	Train = -1.f;
	if (InRoom < 0 && !RoomActor && HiddenOutside.Num() == 0) return;
	ClearRoom();
	HideOutside(false);
	SetStreetSound(1.f);
	InRoom = -1;
}

void ASunsetCityDirector::MovePlayer(APlayerController* PC, const FVector& Loc, float Yaw)
{
	const FRotator Rot(0.f, Yaw, 0.f);
	if (ACharacter* Ch = Cast<ACharacter>(PlayerPawn.Get()))
	{
		if (!Ch->TeleportTo(Loc, Rot)) Ch->TeleportTo(Loc, Rot, false, true);
		if (UCharacterMovementComponent* CM = Ch->GetCharacterMovement()) CM->StopMovementImmediately();
	}
	if (PC) PC->SetControlRotation(Rot);
	PlayerLoc = Loc;
}

// The sun, the sky, the clouds and the fog are off while you are in a room (deep under the street they would light and fog it), and back on
// when you come out. How high the sun is, read first, sets how bright the daylight in the windows is.
void ASunsetCityDirector::HideOutside(bool bHide)
{
	if (!bHide)
	{
		for (const TWeakObjectPtr<USceneComponent>& C : HiddenOutside) if (C.IsValid()) C->SetVisibility(true);
		HiddenOutside.Reset();
		return;
	}
	UWorld* W = GetWorld();
	auto Mine = [W](const USceneComponent* C)
	{
		return C && !C->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && C->GetWorld() == W && C->IsRegistered() && C->IsVisible();
	};
	float SunUp = -2.f;
	for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
		if (Mine(*It)) SunUp = FMath::Max(SunUp, float(-It->GetForwardVector().Z));
	Daylight = SunUp > -2.f ? FMath::Clamp(SunUp * 4.f, 0.04f, 1.f) : 1.f;
	auto Hide = [&](USceneComponent* C) { if (Mine(C)) { C->SetVisibility(false); HiddenOutside.Add(C); } };
	for (TObjectIterator<UDirectionalLightComponent> It; It; ++It) Hide(*It);
	for (TObjectIterator<USkyLightComponent> It; It; ++It) Hide(*It);
	for (TObjectIterator<UExponentialHeightFogComponent> It; It; ++It) Hide(*It);
	for (TObjectIterator<USkyAtmosphereComponent> It; It; ++It) Hide(*It);
	for (TObjectIterator<UVolumetricCloudComponent> It; It; ++It) Hide(*It);
}

// The street's sound (and everything else) turned down while you are in.
void ASunsetCityDirector::SetStreetSound(float Volume)
{
	if (UWorld* W = GetWorld())
	{
		if (FAudioDevice* Dev = W->GetAudioDeviceRaw()) Dev->SetTransientPrimaryVolume(Volume);
	}
}

// ------------------------------------------------------------------------------------------------------------------------ the room

void ASunsetCityDirector::BuildRoom(int32 Room)
{
	ClearRoom();
	const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[Room];
	UWorld* W = GetWorld();
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags |= RF_Transient;
	AActor* A = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(RoomOrigin), SP);
	if (!A) return;
	RoomActor = A;
	USceneComponent* Root = NewObject<USceneComponent>(A, TEXT("Room"));
	Root->SetMobility(EComponentMobility::Static);
	Root->SetRelativeLocation(RoomOrigin);
	A->SetRootComponent(Root);
	Root->RegisterComponent();

	auto Mesh = [this](const char* Token) -> UStaticMesh*
	{
		const FString Key = SunsetRooms::Str(Token);
		if (const TObjectPtr<UStaticMesh>* Have = InteriorMeshes.Find(Key)) return Have->Get();
		UStaticMesh* M = nullptr;
		if (const FString* Path = InteriorPaths.Find(Key)) M = LoadObject<UStaticMesh>(nullptr, **Path);
		if (!M) UE_LOG(LogTemp, Warning, TEXT("Sunset City interiors: %s is not there (left out)"), *Key);
		InteriorMeshes.Add(Key, M);          // (tried once)
		return M;
	};
	auto Put = [Root](USceneComponent* C, EComponentMobility::Type Mobility)
	{
		C->SetMobility(Mobility);
		C->SetupAttachment(Root);
		C->RegisterComponent();
	};

	// the walls, the floor, the ceiling and what is built in: one mesh each, in the room's own frame
	static int32 Told = 0;
	const bool bTell = Told++ < 2;          // (each piece in the log, the first two times a room is built)
	int32 Pieces = 0;
	TArray<UStaticMeshComponent*> Shell;
	FBox Span(ForceInit);
	for (int32 i = 0; i < R.NumPieces; ++i)
	{
		UStaticMesh* M = Mesh(R.Pieces[i]);
		if (!M) continue;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		Put(C, EComponentMobility::Movable);
		Shell.Add(C);
		const FBox B = M->GetBoundingBox();
		Span += B;
		++Pieces;
		if (bTell)
		{
			const UMaterialInterface* Mat = M->GetMaterial(0);
			UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: piece %s: %s to %s, drawable %s, material %s"), *SunsetRooms::Str(R.Pieces[i]),
				*B.Min.ToCompactString(), *B.Max.ToCompactString(), M->HasValidRenderData() ? TEXT("yes") : TEXT("NO"), *GetNameSafe(Mat));
		}
	}

	// Together the pieces should fill the room's box (x 0 to its length, y either side of 0, z 0 to its height). Too few of them, or somewhere
	// else (an import that turned or moved them): plain walls, floor and ceiling stand in, so the room is never lights in a black void, and the
	// log says what was wrong.
	const FBox Want(FVector(0.0, -R.SizeY * 0.5, 0.0), FVector(R.SizeX, R.SizeY * 0.5, R.SizeZ));
	const double Off = Span.IsValid ? FMath::Max((Span.Min - Want.Min).GetAbsMax(), (Span.Max - Want.Max).GetAbsMax()) : -1.0;
	const bool bShell = Pieces * 10 >= R.NumPieces * 8 && Span.IsValid && Off < 150.0;
	UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: %s: %d of %d pieces, together %s to %s (the room is %s to %s)%s"), *SunsetRooms::Str(R.Name), Pieces, R.NumPieces,
		Span.IsValid ? *Span.Min.ToCompactString() : TEXT("-"), Span.IsValid ? *Span.Max.ToCompactString() : TEXT("-"), *Want.Min.ToCompactString(), *Want.Max.ToCompactString(),
		bShell ? TEXT("") : TEXT(": not right, so plain walls instead"));
	if (!bShell)
	{
		for (UStaticMeshComponent* C : Shell) C->SetVisibility(false);
		UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		const double T = 20.0, X = R.SizeX, Y = R.SizeY * 0.5, Z = R.SizeZ;
		auto Slab = [&](const FVector& Lo, const FVector& Hi, const FLinearColor& Colour)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
			C->SetStaticMesh(Cube);
			C->SetRelativeLocation((Lo + Hi) * 0.5);
			C->SetRelativeScale3D((Hi - Lo) / 100.0);
			if (UMaterialInstanceDynamic* D = SunsetRooms::Tint(Plain, C, Colour)) C->SetMaterial(0, D);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCanEverAffectNavigation(false);
			Put(C, EComponentMobility::Movable);
		};
		const FLinearColor WallColour(0.62f, 0.58f, 0.52f), FloorColour(0.22f, 0.21f, 0.2f), CeilingColour(0.8f, 0.8f, 0.78f);
		Slab(FVector(-T, -Y - T, -T), FVector(X + T, Y + T, 0.0), FloorColour);
		Slab(FVector(-T, -Y - T, Z), FVector(X + T, Y + T, Z + T), CeilingColour);
		Slab(FVector(-T, -Y - T, 0.0), FVector(0.0, Y + T, Z), WallColour);
		Slab(FVector(X, -Y - T, 0.0), FVector(X + T, Y + T, Z), WallColour);
		Slab(FVector(0.0, -Y - T, 0.0), FVector(X, -Y, Z), WallColour);
		Slab(FVector(0.0, Y, 0.0), FVector(X, Y + T, Z), WallColour);
		Note(FString::Printf(TEXT("This room's own walls and floor did not come in right (%d of %d, see the log), so plain ones stand in. Close the game, double-click Sunset City and send the checkup to have it fixed."),
			Pieces, R.NumPieces));
		Hud.SmallTime = 12.f;
	}

	// the furniture and everything on the shelves: one set of copies for each model
	TMap<FString, UInstancedStaticMeshComponent*> Sets;
	int32 Things = 0;
	for (int32 i = 0; i < R.NumProps; ++i)
	{
		const SunsetInteriorData::FProp& P = R.Props[i];
		UStaticMesh* M = Mesh(P.Model);
		if (!M) continue;
		UInstancedStaticMeshComponent*& I = Sets.FindOrAdd(SunsetRooms::Str(P.Model));
		if (!I)
		{
			I = NewObject<UInstancedStaticMeshComponent>(A);
			I->SetStaticMesh(M);
			I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			I->SetCanEverAffectNavigation(false);
		}
		I->AddInstance(FTransform(FRotator(0.f, P.Yaw, 0.f), FVector(P.X, P.Y, P.Z), FVector(P.SX, P.SY, P.SZ)));
		++Things;
	}
	for (const TPair<FString, UInstancedStaticMeshComponent*>& S : Sets)
	{
		Put(S.Value, EComponentMobility::Movable);
		if (bTell)
		{
			const UStaticMesh* M = S.Value->GetStaticMesh();
			const FBox B = M ? M->GetBoundingBox() : FBox(ForceInit);
			UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: model %s: %d placed, size %s, drawable %s"), *S.Key, S.Value->GetInstanceCount(),
				B.IsValid ? *B.GetSize().ToCompactString() : TEXT("-"), M && M->HasValidRenderData() ? TEXT("yes") : TEXT("NO"));
		}
	}

	// what stops you: the walls (the camera too) and the furniture (not the camera)
	for (int32 i = 0; i < R.NumBlocks; ++i)
	{
		const SunsetInteriorData::FBlock& B = R.Blocks[i];
		const FVector Lo(B.X0, B.Y0, B.Z0), Hi(B.X1, B.Y1, B.Z1);
		UBoxComponent* C = NewObject<UBoxComponent>(A);
		C->SetBoxExtent(((Hi - Lo) * 0.5).ComponentMax(FVector(1.0)), false);
		C->SetRelativeLocation((Lo + Hi) * 0.5);
		C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		if (B.Kind == 1) C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		C->SetCanEverAffectNavigation(false);
		C->SetHiddenInGame(true);
		Put(C, EComponentMobility::Static);
	}

	// what glows: lamp shades and panels, the chillers' strips, a standby light, and the daylight outside the windows (dimmer at dusk)
	for (int32 i = 0; i < R.NumGlows; ++i)
	{
		const SunsetInteriorData::FGlow& G = R.Glows[i];
		const FVector Lo(G.X0, G.Y0, G.Z0), Hi(G.X1, G.Y1, G.Z1);
		const float Nits = G.Nits * (G.bWindow ? Daylight : 1.f);
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetStaticMesh(Cube);
		C->SetRelativeLocation((Lo + Hi) * 0.5);
		C->SetRelativeScale3D((Hi - Lo).ComponentMax(FVector(0.3)) / 100.0);
		C->SetMaterial(0, SunsetRooms::Tint(Glow, C, FLinearColor(G.R * Nits, G.G * Nits, G.B * Nits, 1.f)));
		C->SetCastShadow(false);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		Put(C, EComponentMobility::Movable);
	}

	// the lights, in lumens and kelvin, as a real lamp of that kind gives
	for (int32 i = 0; i < R.NumLamps; ++i)
	{
		const SunsetInteriorData::FLamp& L = R.Lamps[i];
		ULocalLightComponent* C = nullptr;
		if (L.Type == 1)
		{
			USpotLightComponent* S = NewObject<USpotLightComponent>(A);
			S->SetOuterConeAngle(L.Cone);
			S->SetInnerConeAngle(L.Cone * 0.55f);
			S->SetSourceRadius(3.f);
			C = S;
		}
		else if (L.Type == 2)
		{
			URectLightComponent* Rc = NewObject<URectLightComponent>(A);
			Rc->SetSourceWidth(FMath::Max(1.f, L.W));
			Rc->SetSourceHeight(FMath::Max(1.f, L.H));
			C = Rc;
		}
		else
		{
			UPointLightComponent* P = NewObject<UPointLightComponent>(A);
			P->SetSourceRadius(4.f);
			C = P;
		}
		C->SetRelativeLocationAndRotation(FVector(L.X, L.Y, L.Z), FRotator(L.Pitch, L.Yaw, 0.f));
		C->SetIntensityUnits(ELightUnits::Lumens);
		C->SetIntensity(L.Lumens * (L.bWindow ? Daylight : 1.f));
		C->SetAttenuationRadius(L.Reach);
		C->SetUseTemperature(true);
		C->SetTemperature(L.Kelvin);
		C->SetCastShadows(L.bShadow);
		Put(C, EComponentMobility::Movable);
	}

	// the camera's exposure for a room (a lit room is far darker than a sunny street), held near what the room was made for
	{
		UPostProcessComponent* PP = NewObject<UPostProcessComponent>(A);
		PP->bUnbound = true;
		PP->Priority = 10000.f;
		PP->BlendWeight = 1.f;
		const IConsoleVariable* Ext = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"));
		const bool bEv = !Ext || Ext->GetInt() != 0;          // (the min and max are in EV100; else in luminance)
		auto Level = [bEv](float Ev) { return bEv ? Ev : FMath::Pow(2.f, Ev - 3.f); };
		FPostProcessSettings& S = PP->Settings;
		S.bOverride_AutoExposureMethod = true;
		S.AutoExposureMethod = AEM_Histogram;
		S.bOverride_AutoExposureMinBrightness = true;
		S.AutoExposureMinBrightness = Level(R.EV - 1.f);
		S.bOverride_AutoExposureMaxBrightness = true;
		S.AutoExposureMaxBrightness = Level(R.EV + 1.5f);
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = 0.f;
		S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		S.AutoExposureApplyPhysicalCameraExposure = 0;
		S.bOverride_AutoExposureBiasCurve = true;
		S.AutoExposureBiasCurve = nullptr;
		S.bOverride_AutoExposureSpeedUp = true;
		S.AutoExposureSpeedUp = 3.f;
		S.bOverride_AutoExposureSpeedDown = true;
		S.AutoExposureSpeedDown = 1.5f;
		S.bOverride_LumenSkylightLeaking = true;
		S.LumenSkylightLeaking = 0.f;
		S.bOverride_LumenFinalGatherQuality = true;
		S.LumenFinalGatherQuality = 1.5f;
		Put(PP, EComponentMobility::Movable);
	}

	A->PrestreamTextures(5.f, true);
	UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: %s at %s: %d of %d pieces, %d of %d things, %d lights"), *SunsetRooms::Str(R.Name), *RoomOrigin.ToString(),
		Pieces, R.NumPieces, Things, R.NumProps, R.NumLamps);
}

void ASunsetCityDirector::ClearRoom()
{
	if (IsValid(Clerk)) Clerk->Destroy();
	Clerk = nullptr;
	ClerkIdle = nullptr;
	if (IsValid(KeptCar)) KeptCar->Destroy();
	KeptCar = nullptr;
	if (IsValid(RoomActor)) RoomActor->Destroy();
	RoomActor = nullptr;
}

// The shop's clerk behind the counter: Lyra's mannequin standing (your own Idle move, or Lyra's), in a shop coat. No idle: no clerk (it would
// stand like a scarecrow); the counter works the same.
void ASunsetCityDirector::SpawnClerk()
{
	const SunsetInteriorData::FSpot* S = SunsetRooms::FindSpot(SunsetInteriorData::Rooms[InRoom], "clerk");
	USkeletalMesh* Manny = Cast<USkeletalMesh>(LyraAsset(TEXT("BodyManny")));
	UAnimSequenceBase* Idle = nullptr;
	for (const TCHAR* Key : { TEXT("Idle"), TEXT("IdleUnarmed") })
	{
		UAnimSequenceBase* A = Cast<UAnimSequenceBase>(LyraAsset(Key));
		if (A && !A->IsA<UAnimMontage>() && !A->IsValidAdditive()) { Idle = A; break; }
	}
	if (!S || !Manny || !Idle) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags |= RF_Transient;
	ACharacter* B = GetWorld()->SpawnActor<ACharacter>(ACharacter::StaticClass(), RoomOrigin + FVector(S->X, S->Y, S->Z + 90.f), FRotator(0.f, S->Yaw, 0.f), SP);
	if (!B) return;
	B->Tags.Add(TEXT("SunsetClerk"));
	USkeletalMeshComponent* M = B->GetMesh();
	M->SetSkeletalMeshAsset(Manny);
	M->SetRelativeLocationAndRotation(FVector(0, 0, -90.f), FRotator(0.f, -90.f, 0.f));
	const FLinearColor Coat(0.16f, 0.025f, 0.03f, 1.f);
	for (int32 s = 0; s < M->GetNumMaterials(); ++s)
	{
		UMaterialInstanceDynamic* D = M->CreateDynamicMaterialInstance(s);
		if (!D) continue;
		for (const TCHAR* Name : SunsetRooms::ClothesNames) D->SetVectorParameterValue(Name, Coat);
	}
	M->SetAnimInstanceClass(USunsetArmedAnim::StaticClass());
	if (USunsetArmedAnim* Anim = Cast<USunsetArmedAnim>(M->GetAnimInstance()))
	{
		Anim->Anims.Idle = Idle;
		Anim->Keep.AddUnique(Idle);
	}
	if (UCharacterMovementComponent* CM = B->GetCharacterMovement()) CM->DisableMovement();
	Clerk = B;
	ClerkIdle = Idle;
}

// ------------------------------------------------------------------------------------------------------------------------ inside

int32 ASunsetCityDirector::SpotHere() const
{
	if (InRoom < 0) return -1;
	const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[InRoom];
	int32 Best = -1;
	double BestD = 1.0e9;
	for (int32 i = 0; i < R.NumSpots; ++i)
	{
		const SunsetInteriorData::FSpot& S = R.Spots[i];
		if (SunsetRooms::Is(S.Kind, "clerk")) continue;
		const double D = FVector::Dist2D(PlayerLoc, RoomOrigin + FVector(S.X, S.Y, 0.f));
		if (D < S.Radius + 25.0 && D < BestD) { BestD = D; Best = i; }
	}
	return Best;
}

FString ASunsetCityDirector::SpotPrompt(int32 Spot) const
{
	const SunsetInteriorData::FSpot& S = SunsetInteriorData::Rooms[InRoom].Spots[Spot];
	const FString K = Controls.Label(ESunsetAct::HoldUp) + TEXT("   ");
	if (SunsetRooms::Is(S.Kind, "exit")) return K + TEXT("go out");
	if (SunsetRooms::Is(S.Kind, "counter")) return Weapon == 0 ? K + TEXT("buy") : K + TEXT("hold up the till");
	if (SunsetRooms::Is(S.Kind, "fridge")) return K + TEXT("something from the fridge");
	if (SunsetRooms::Is(S.Kind, "bed")) return K + TEXT("sleep (full health, and the game is saved)");
	if (SunsetRooms::Is(S.Kind, "bag") || SunsetRooms::Is(S.Kind, "speedbag") || SunsetRooms::Is(S.Kind, "weights"))
	{
		if (GymStrength >= SunsetRooms::MaxStrength) return TEXT("You are as strong as you get");
		return K + FString::Printf(TEXT("train (strength %d of %d)"), GymStrength, SunsetRooms::MaxStrength);
	}
	if (SunsetRooms::Is(S.Kind, "park"))
		return IsValid(KeptCar) ? K + TEXT("take the car out") : FString(TEXT("Get out of a car by the door outside, then come in: it is kept here"));
	return FString();
}

void ASunsetCityDirector::UseSpot(APlayerController* PC, int32 Spot)
{
	const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[InRoom];
	const SunsetInteriorData::FSpot& S = R.Spots[Spot];
	const double Now = GetWorld()->GetTimeSeconds();
	if (SunsetRooms::Is(S.Kind, "exit")) { StartDoor(PC, InRoom, 2); return; }
	if (SunsetRooms::Is(S.Kind, "counter"))
	{
		if (Weapon == 0)
		{
			if (Wanted > 0) Note(TEXT("The clerk will not serve you while the police are after you."));
			else OpenMenu(PC, 1);
			return;
		}
		// a hold-up of the till: as one from the street (the same place, by the door's 40 m square, can be held up once every few minutes)
		const FIntPoint Cell(FMath::FloorToInt(float(DoorAt.X) / 4000.f), FMath::FloorToInt(float(DoorAt.Y) / 4000.f));
		if (const double* T = HeldUp.Find(Cell))
		{
			if (Now - *T < 300.0) { Note(TEXT("The till was emptied a moment ago: there is nothing left.")); return; }
		}
		HeldUp.Add(Cell, Now);
		HoldUp = 0.f;
		HoldUpAt = PlayerLoc;
		Say(TEXT("HOLD-UP"), TEXT("Keep the gun on the clerk until the money is in the bag"));
		return;
	}
	if (SunsetRooms::Is(S.Kind, "fridge"))
	{
		if (Now - LastFridge < 30.0) { Note(TEXT("You are not hungry yet.")); return; }
		LastFridge = Now;
		const float Was = Health;
		Health = FMath::Min(100.f, Health + 25.f);
		Note(FString::Printf(TEXT("Something to eat: +%d health"), FMath::RoundToInt(Health - Was)));
		return;
	}
	if (SunsetRooms::Is(S.Kind, "bed")) { StartDoor(PC, InRoom, 3); return; }
	if (SunsetRooms::Is(S.Kind, "park"))
	{
		if (IsValid(KeptCar)) StartDoor(PC, InRoom, 4);
		else Note(TEXT("Get out of a car by the door outside, then come in: it is kept here."));
		return;
	}
	if (SunsetRooms::Is(S.Kind, "bag") || SunsetRooms::Is(S.Kind, "speedbag") || SunsetRooms::Is(S.Kind, "weights"))
	{
		if (GymStrength >= SunsetRooms::MaxStrength) { Note(TEXT("You are as strong as you get.")); return; }
		const double Rest = 60.0 - (Now - LastTrained);
		if (Rest > 0.0) { Note(FString::Printf(TEXT("Get your breath back first: %d seconds"), FMath::CeilToInt(float(Rest)))); return; }
		Train = 0.f;
		TrainBeat = 0.2f;
		TrainSpot = Spot;
		const FRotator Face(0.f, S.Yaw, 0.f);
		if (PlayerPawn.Get()) PlayerPawn->SetActorRotation(Face);
		if (PC) { PC->SetControlRotation(Face); PC->SetIgnoreMoveInput(true); }
		return;
	}
}

// Training: punches at the bag (the speed bag faster), or a few seconds at the weights. Then the next level of strength.
void ASunsetCityDirector::UpdateTraining(APlayerController* PC, float Real)
{
	if (Train < 0.f || InRoom < 0) return;
	const SunsetInteriorData::FSpot& S = SunsetInteriorData::Rooms[InRoom].Spots[TrainSpot];
	const bool bWeights = SunsetRooms::Is(S.Kind, "weights");
	Train += Real;
	TrainBeat -= Real;
	if (TrainBeat <= 0.f)
	{
		TrainBeat = SunsetRooms::Is(S.Kind, "speedbag") ? 0.35f : bWeights ? 1.3f : 0.7f;
		if (!bWeights)
		{
			PlayAction(TEXT("Punch"));
			if (PlayerGun) PlayerGun->Bang(0.08f);
			Rumble(0.15f, 0.06f, false);
		}
		else Rumble(0.25f, 0.4f, true);
	}
	if (Train < SunsetRooms::TrainSeconds) return;
	Train = -1.f;
	GymStrength = FMath::Min(SunsetRooms::MaxStrength, GymStrength + 1);
	LastTrained = GetWorld()->GetTimeSeconds();
	SaveInteriors();
	if (PC) PC->ResetIgnoreMoveInput();
	Say(TEXT("STRONGER"), FString::Printf(TEXT("Strength %d of %d: your punches and kicks hurt more"), GymStrength, SunsetRooms::MaxStrength));
}

float ASunsetCityDirector::TrainProgress() const
{
	return Train < 0.f ? -1.f : FMath::Clamp(Train / SunsetRooms::TrainSeconds, 0.f, 1.f);
}

// ------------------------------------------------------------------------------------------------------------------------ the garage's car

void ASunsetCityDirector::SpawnKeptCar()
{
	if (StoredCar.IsEmpty() || InRoom < 0) return;
	const SunsetInteriorData::FSpot* S = SunsetRooms::FindSpot(SunsetInteriorData::Rooms[InRoom], "park");
	if (!S) return;
	UClass* C = LoadClass<APawn>(nullptr, *StoredCar);
	if (!C)
	{
		UE_LOG(LogTemp, Warning, TEXT("Sunset City interiors: the kept car %s could not be loaded"), *StoredCar);
		Note(TEXT("The car kept here is gone."));
		StoredCar.Empty();
		SaveInteriors();
		return;
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags |= RF_Transient;
	KeptCar = GetWorld()->SpawnActor<APawn>(C, RoomOrigin + FVector(S->X, S->Y, S->Z + 40.f), FRotator(0.f, S->Yaw, 0.f), SP);
}

// Out of the garage with the car: it waits in the street by the door, along the wall (City Sample's own key gets you in).
void ASunsetCityDirector::ParkOutside()
{
	if (StoredCar.IsEmpty()) return;
	UClass* C = LoadClass<APawn>(nullptr, *StoredCar);
	if (!C) return;
	const FVector Out = FRotator(0.f, DoorOutYaw, 0.f).Vector();
	const FRotator Along(0.f, DoorOutYaw + 90.f, 0.f);
	for (const float D : { 450.f, 650.f, 850.f })
	{
		FVector G;
		if (!GroundAt(DoorAt + Out * D, G) || !RoomForCar(G, Along)) continue;
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		APawn* Car = GetWorld()->SpawnActor<APawn>(C, G + FVector(0, 0, 60), Along, SP);
		if (!Car) continue;
		LastCar = Car;
		StoredCar.Empty();
		SaveInteriors();
		Note(TEXT("Your car is outside the door."));
		return;
	}
	Note(TEXT("No room for the car out here: it stays in the garage."));
}

// ------------------------------------------------------------------------------------------------------------------------ buying

// The menus at a door: an apartment or a garage for sale, a gym's membership (MenuKind 3, 4, 5; SunsetCityStreet.cpp shows them).
void ASunsetCityDirector::BuildInteriorMenu()
{
	auto Add = [this](const FString& Item, const FString& Price, bool bDim)
	{
		Hud.MenuItems.Add(Item);
		Hud.MenuPrices.Add(Price);
		Hud.MenuDim.Add(bDim);
	};
	const int64 Price = MenuKind == 3 ? SunsetRooms::HomePrice : MenuKind == 4 ? SunsetRooms::GaragePrice : SunsetRooms::GymPrice;
	FString Foot = FString::Printf(TEXT("You have %s"), *SunsetRooms::Cash(Money));
	if (MenuKind == 3)
	{
		Hud.MenuTitle = TEXT("APARTMENT FOR SALE");
		Add(TEXT("Buy it: a home. Sleep there to save the game; after the cells or the hospital you are let out at its door"), SunsetRooms::Cash(Price), Money < Price);
		if (bOwnHome) Foot += TEXT(".  It takes the place of the home you have");
	}
	else if (MenuKind == 4)
	{
		Hud.MenuTitle = TEXT("GARAGE FOR SALE");
		Add(TEXT("Buy it: get out of a car by its door and go in, and the car is kept there"), SunsetRooms::Cash(Price), Money < Price);
		if (bOwnGarage) Foot += TEXT(".  It takes the place of the garage you have");
	}
	else
	{
		Hud.MenuTitle = TEXT("BOXING GYM");
		Add(TEXT("Membership, for every gym: train on the bags and the weights for harder punches and kicks"), SunsetRooms::Cash(Price), Money < Price);
	}
	Add(TEXT("Leave"), FString(), false);
	Hud.MenuFoot = Foot;
}

void ASunsetCityDirector::InteriorMenuChoose(int32 Index)
{
	if (Index != 0) return;
	const int32 Kind = MenuKind;
	const int64 Price = Kind == 3 ? SunsetRooms::HomePrice : Kind == 4 ? SunsetRooms::GaragePrice : SunsetRooms::GymPrice;
	if (Money < Price) { MenuMessage = TEXT("Not enough money."); return; }
	AddMoney(-Price);
	if (Kind == 3)
	{
		bOwnHome = true;
		HomeCell = PendingCell;
		HomeDoor = PendingOut;
		HomeDoorYaw = PendingYaw;
		HomeLoc = HomeDoor;
		HomeRot = FRotator(0.f, HomeDoorYaw, 0.f);
		bHaveHome = true;
	}
	else if (Kind == 4)
	{
		bOwnGarage = true;
		GarageCell = PendingCell;
		GarageDoor = PendingOut;
		GarageDoorYaw = PendingYaw;
	}
	else bGym = true;
	SaveInteriors();
	CloseMenu(nullptr);
	Say(Kind == 5 ? TEXT("MEMBER") : TEXT("YOURS"), Kind == 3 ? TEXT("Your home: H on the radar") : Kind == 4 ? TEXT("Your garage: G on the radar") : TEXT("Train at any boxing gym"));
	StartDoor(GetWorld()->GetFirstPlayerController(), PendingRoom, 1);
}
