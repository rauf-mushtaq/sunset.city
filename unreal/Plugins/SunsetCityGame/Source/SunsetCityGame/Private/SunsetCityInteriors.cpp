// Interiors: the rooms behind the city's doors. A corner shop, a liquor store, a diner, a jeweller's, a bank, an office, someone's house, an
// apartment, a boxing gym and a garage.
//
//   City Sample's buildings are shells with nothing inside. SunsetCityDoors.cpp puts a front with a door on them that says what each one is, and
//   walks you through it: this is the room behind it. (What the city's parts round a door are called goes into Saved\SunsetCityBuildings.txt, for
//   the checkup, to teach it more names.)
//   The rooms are built from Poly Haven's free (CC0) models and textures. The one-click script downloads them and the editor imports them
//   (Interiors/sunset_interiors.py), listing them in Saved\SunsetCityInteriors.txt. SunsetCityInteriorData.h says where everything goes; it is
//   made by unreal/tools/interiors/rooms.mjs. A room is built out of sight, deep under the street where you stand, as you come up to its door.
//   While you are in, the sun, the sky and the fog are switched off, the street's sound is turned down and the police wait outside: stars do
//   not go down, and no one comes in after you.
//
//   Inside, the bottom of the screen says what E does where you stand:
//     the counter of a shop or a liquor store: buy (the shop's menu); with a gun out, hold up the till (the clerk puts their hands up).
//     a diner's till: a hot meal ($15, +50 health); with a gun out, hold it up.
//     a jeweller's cases, a safe, and what is worth taking in an office or someone's house: rob them (SunsetCityRobbery.cpp).
//     an apartment ($25,000, bought at its door): the fridge (+25 health) and the bed (full health, and the game is saved). After the cells
//       or the hospital you are let out at your door, and H on the radar is your home.
//     a boxing gym ($1,500 membership, for every gym): the heavy bags, the speed bag and the weights. A few seconds of training makes your
//       punches and kicks harder, up to ten times, a minute apart.
//     a garage ($15,000): get out of a car by its door, then go in, and the car is kept inside (one car). E by it takes it back out. G on
//       the radar is your garage.
//     a bank (walk in, with a gun out too): the teller's window; with a gun out, hold up the bank (longer than a shop, far more money, and
//       more police).
//   The first time a room is built Unreal has to get its materials and textures ready for the graphics card, and until then they are drawn as
//   a grey checkerboard: so the rooms' models start loading as the game starts, and the first time the door stays shut (up to half a minute)
//   until they are ready. A part that came in with no material at all is painted the colour of what it is made of instead.
//   Without the interiors (no Saved\SunsetCityInteriors.txt), E at a shop front opens the shop's menu, as before.
#include "SunsetCityDirector.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityCast.h"
#include "SunsetCityDoorPath.h"
#include "SunsetCityGraphics.h"
#include "SunsetCityPeople.h"
#include "SunsetCityRooms.h"
#include "SunsetCitySynth.h"

#include "Animation/AnimInstance.h"
#include "AudioDevice.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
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
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectIterator.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

static TAutoConsoleVariable<float> CVarScFaceLight(TEXT("sc.FaceLight"), 1.f, TEXT("How strong the soft light on people's faces in a room is (0: none, only the room's own lamps)."));
static TAutoConsoleVariable<int32> CVarScFolk(TEXT("sc.Folk"), 1, TEXT("People in the rooms besides the clerk: customers, more who work there (1), or not (0)."));

// (Names here are always written in full, SunsetRooms:: and SunsetInteriorData::, as the build may put this file together with the others.)
namespace SunsetRooms
{
	const TCHAR* const Section = TEXT("SunsetCity");
	const float DarkIn = 0.35f, DarkHold = 0.8f, DarkOut = 0.6f, SleepHold = 2.5f;
	const float CellSize = 5000.f;                 // (one place to each 50 m of street)
	const int64 HomePrice = 25000, GaragePrice = 15000, GymPrice = 1500, MealPrice = 15;
	const float RoomWaitMax = 30.f;                // (the longest the screen stays dark for a room to get ready)
	const float TrainSeconds = 5.f;
	const int32 MaxStrength = 10;
	const int32 NumRooms = UE_ARRAY_COUNT(SunsetInteriorData::Rooms);
	const char* const PlaceKinds[NumPlaces] = { "shop", "home", "gym", "garage", "bank", "liquor", "diner", "jeweller", "office", "house" };

	FString Str(const char* S) { return FString(ANSI_TO_TCHAR(S)); }
	bool Is(const char* A, const char* B) { return A && B && FCStringAnsi::Strcmp(A, B) == 0; }
	FString Cash(int64 N) { return TEXT("$") + FText::AsNumber(N).ToString(); }

	int32 RoomOf(int32 Place)
	{
		if (Place < 0 || Place >= NumPlaces) return -1;
		for (int32 i = 0; i < NumRooms; ++i) if (Is(SunsetInteriorData::Rooms[i].Kind, PlaceKinds[Place])) return i;
		return -1;
	}

	const char* KindOf(int32 Place) { return Place >= 0 && Place < NumPlaces ? PlaceKinds[Place] : ""; }

	FIntPoint CellOf(const FVector& P) { return FIntPoint(FMath::FloorToInt(float(P.X) / CellSize), FMath::FloorToInt(float(P.Y) / CellSize)); }

	// A guess at which place a stretch of street is, when nothing better says: the same every game (a mix of its square's numbers, not a
	// random roll).
	int32 PlaceOf(const FIntPoint& C)
	{
		uint32 H = uint32(C.X) * 73856093u ^ uint32(C.Y) * 19349663u;
		H ^= H >> 13;
		H *= 0x5bd1e995u;
		H ^= H >> 15;
		const uint32 N = H % 100u;
		return N < 50u ? Shop : N < 70u ? Home : N < 83u ? Gym : N < 93u ? Garage : Bank;
	}

	// A wall's or floor's own colour (SunsetInteriorData::Surfaces), from a material slot's name: "SCS_marble_X", as the glTF named it.
	const SunsetInteriorData::FSurface* SurfaceOf(const FString& SlotName)
	{
		const int32 At = SlotName.Find(TEXT("SCS_"));
		if (At == INDEX_NONE) return nullptr;
		const int32 End = SlotName.Find(TEXT("_X"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At + 4);
		if (End == INDEX_NONE) return nullptr;
		const FString Tok = SlotName.Mid(At, End + 2 - At);
		for (const SunsetInteriorData::FSurface& Sf : SunsetInteriorData::Surfaces) if (Tok == Str(Sf.Name)) return &Sf;
		return nullptr;
	}

	const SunsetInteriorData::FSpot* FindSpot(const SunsetInteriorData::FRoom& R, const char* Kind)
	{
		for (int32 i = 0; i < R.NumSpots; ++i) if (Is(R.Spots[i].Kind, Kind)) return &R.Spots[i];
		return nullptr;
	}

	bool HasClerk(const SunsetInteriorData::FRoom& R) { return FindSpot(R, "clerk") != nullptr; }

	// (the camera's exposure for a room: a lit room is far darker than a sunny street)
	void RoomExposure(FPostProcessSettings& S, float Ev, float Speed)
	{
		const IConsoleVariable* Ext = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"));
		const bool bEv = !Ext || Ext->GetInt() != 0;          // (the min and max are in EV100; else in luminance)
		auto Level = [bEv](float E) { return bEv ? E : FMath::Pow(2.f, E - 3.f); };
		S.bOverride_AutoExposureMethod = true;
		S.AutoExposureMethod = AEM_Histogram;
		S.bOverride_AutoExposureMinBrightness = true;
		S.AutoExposureMinBrightness = Level(Ev - 1.f);
		S.bOverride_AutoExposureMaxBrightness = true;
		S.AutoExposureMaxBrightness = Level(Ev + 1.5f);
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = 0.f;
		S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		S.AutoExposureApplyPhysicalCameraExposure = 0;
		S.bOverride_AutoExposureBiasCurve = true;
		S.AutoExposureBiasCurve = nullptr;
		S.bOverride_AutoExposureSpeedUp = true;
		S.AutoExposureSpeedUp = Speed;
		S.bOverride_AutoExposureSpeedDown = true;
		S.AutoExposureSpeedDown = 0.5f * Speed;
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
		case Bank: return TEXT("bank");
		case Liquor: return TEXT("liquor store");
		case Diner: return TEXT("diner");
		case Jeweller: return TEXT("jeweller's");
		case Office: return TEXT("office");
		case House: return TEXT("someone's house");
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
		// what you said the buildings are: "x,y,place;x,y,place..."
		PlaceChosen.Reset();
		FString Places;
		GConfig->GetString(SunsetRooms::Section, TEXT("Places"), Places, GGameUserSettingsIni);
		TArray<FString> Each;
		Places.ParseIntoArray(Each, TEXT(";"), true);
		for (const FString& One : Each)
		{
			TArray<FString> P;
			One.ParseIntoArray(P, TEXT(","), true);
			const int32 Place = P.Num() == 3 ? FCString::Atoi(*P[2]) : -1;
			if (Place >= 0 && Place < SunsetRooms::NumPlaces) PlaceChosen.Add(FIntPoint(FCString::Atoi(*P[0]), FCString::Atoi(*P[1])), Place);
		}
	}
	if (bOwnHome)
	{
		// (your door is where you are let out after the cells or the hospital)
		HomeLoc = HomeDoor;
		HomeRot = FRotator(0.f, HomeDoorYaw, 0.f);
		bHaveHome = true;
	}
	LoadDoors();
	LoadAreas();
	if (bInteriors) WarmInteriors();
}

// The rooms' models loaded in the background from the start, so Unreal gets their materials and textures ready for the graphics card while
// you are out in the street (the first time, that takes a while: until it is done they are drawn as a grey checkerboard).
void ASunsetCityDirector::WarmInteriors()
{
	TSet<FString> Want;
	for (int32 i = 0; i < SunsetRooms::NumRooms; ++i)
	{
		if (!RoomReady.IsValidIndex(i) || !RoomReady[i]) continue;
		const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[i];
		for (int32 p = 0; p < R.NumPieces; ++p) Want.Add(SunsetRooms::Str(R.Pieces[p]));
		for (int32 p = 0; p < R.NumProps; ++p) Want.Add(SunsetRooms::Str(R.Props[p].Model));
	}
	for (const SunsetInteriorData::FRoom& F : SunsetInteriorData::Fronts)
	{
		if (!bFronts) break;
		for (int32 p = 0; p < F.NumPieces; ++p) Want.Add(SunsetRooms::Str(F.Pieces[p]));
		for (int32 p = 0; p < F.NumProps; ++p) Want.Add(SunsetRooms::Str(F.Props[p].Model));
	}
	int32 Asked = 0;
	for (const FString& Key : Want)
	{
		const FString* Path = InteriorPaths.Find(Key);
		if (!Path || InteriorMeshes.Contains(Key)) continue;
		const FString Obj = *Path;
		++Asked;
		LoadPackageAsync(FPackageName::ObjectPathToPackageName(Obj), FLoadPackageAsyncDelegate::CreateWeakLambda(this,
			[this, Key, Obj](const FName&, UPackage*, EAsyncLoadingResult::Type Result)
			{
				if (Result != EAsyncLoadingResult::Succeeded || InteriorMeshes.Contains(Key)) return;
				if (UStaticMesh* M = Cast<UStaticMesh>(FSoftObjectPath(Obj).ResolveObject())) InteriorMeshes.Add(Key, M);
			}));
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: loading the rooms' %d models in the background"), Asked);
}

// What is still being got ready for the graphics card (shaders, textures, meshes): the screen stays dark on the way into a room until it is 0.
int32 ASunsetCityDirector::RoomStillBuilding() const
{
	int32 Left = GShaderCompilingManager ? GShaderCompilingManager->GetNumRemainingJobs() : 0;
#if WITH_EDITOR
	Left = FMath::Max(Left, FAssetCompilingManager::Get().GetNumRemainingAssets());
#endif
	return Left;
}

void ASunsetCityDirector::SaveInteriors()
{
	if (!Keeps()) return;
	const TCHAR* S = SunsetRooms::Section;
	if (bOwnHome) GConfig->SetString(S, TEXT("Home"), *SunsetRooms::DoorText(HomeCell, HomeDoor, HomeDoorYaw), GGameUserSettingsIni);
	else GConfig->RemoveKey(S, TEXT("Home"), GGameUserSettingsIni);
	if (bOwnGarage) GConfig->SetString(S, TEXT("Garage"), *SunsetRooms::DoorText(GarageCell, GarageDoor, GarageDoorYaw), GGameUserSettingsIni);
	else GConfig->RemoveKey(S, TEXT("Garage"), GGameUserSettingsIni);
	GConfig->SetInt(S, TEXT("Gym"), bGym ? 1 : 0, GGameUserSettingsIni);
	GConfig->SetInt(S, TEXT("Strength"), GymStrength, GGameUserSettingsIni);
	GConfig->SetString(S, TEXT("GarageCar"), *StoredCar, GGameUserSettingsIni);
	FString Places;
	for (const TPair<FIntPoint, int32>& P : PlaceChosen) Places += FString::Printf(TEXT("%d,%d,%d;"), P.Key.X, P.Key.Y, P.Value);
	GConfig->SetString(S, TEXT("Places"), *Places, GGameUserSettingsIni);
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
	bool WallLike(const FHitResult& Got, bool bTall, FString& Not)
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

	FVector LookWay = CamRot.Vector(), Faces = Me->GetActorForwardVector();
	LookWay.Z = 0.0;
	Faces.Z = 0.0;
	LookWay = LookWay.GetSafeNormal();
	Faces = Faces.GetSafeNormal();
	if (LookWay.IsNearlyZero()) LookWay = Faces;
	if (Faces.IsNearlyZero()) Faces = LookWay;
	if (LookWay.IsNearlyZero()) { if (Why) *Why = TEXT("no way to look"); return false; }
	const float HalfHeight = Cap ? Cap->GetScaledCapsuleHalfHeight() : 90.f;
	const float Heights[3] = { HalfHeight * 0.7f, HalfHeight * 0.3f, HalfHeight * -0.2f };          // (from the middle of the body: head, chest, waist)

	bool bFound = false;
	float BestScore = TNumericLimits<float>::Max(), NearestOther = TNumericLimits<float>::Max();
	FString Other;
	for (int32 Turn = 0; Turn < 16; ++Turn)
	{
		const FVector Dir = LookWay.RotateAngleAxis(22.5 * Turn, FVector::UpVector);
		const float Ahead = float(FMath::Max(FVector::DotProduct(Dir, LookWay), FVector::DotProduct(Dir, Faces)));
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

// ------------------------------------------------------------------------------------------------------------------------ what a building is

// What a door's building is (SunsetRooms::EPlace), and whether that is known (bKnown: yours, what you said it is, or what its parts are
// called) or only a guess (then the first E asks).
int32 ASunsetCityDirector::PlaceAt(const FIntPoint& Cell, const FHitResult& Door, bool& bKnown)
{
	bKnown = true;
	if (bOwnHome && Cell == HomeCell) return SunsetRooms::Home;
	if (bOwnGarage && Cell == GarageCell) return SunsetRooms::Garage;
	if (const int32* Said = PlaceChosen.Find(Cell)) return *Said;
	const int32 Seen = PlaceByLooks(Cell, Door);
	if (Seen >= 0) return Seen;
	bKnown = false;
	return SunsetRooms::PlaceOf(Cell);
}

// What the city's parts round a door are called (the actors 6 m round, their parts, their meshes and tags), and what those names say the
// building is (-1: nothing to go by). Looked at once for each 50 m square, and written to Saved\SunsetCityBuildings.txt.
int32 ASunsetCityDirector::PlaceByLooks(const FIntPoint& Cell, const FHitResult& Door)
{
	if (const int32* Was = PlaceSeen.Find(Cell)) return *Was;
	TSet<FString> Names;
	auto NamesOf = [&Names](const AActor* Thing, const UPrimitiveComponent* Part)
	{
		if (Thing)
		{
			Names.Add(Thing->GetActorNameOrLabel());
			Names.Add(Thing->GetClass()->GetName());
			for (const FName& Tag : Thing->Tags) Names.Add(Tag.ToString());
		}
		if (Part)
		{
			Names.Add(Part->GetName());
			if (const UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(Part)) { if (const UStaticMesh* M = Sm->GetStaticMesh()) Names.Add(M->GetName()); }
			for (const FName& Tag : Part->ComponentTags) Names.Add(Tag.ToString());
		}
	};
	NamesOf(Door.GetActor(), Door.GetComponent());
	if (UWorld* W = GetWorld())
	{
		TArray<FOverlapResult> Near;
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_WorldStatic);
		Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetLooks), false, this);
		if (PlayerPawn.Get()) Q.AddIgnoredActor(PlayerPawn.Get());
		if (RoomActor) Q.AddIgnoredActor(RoomActor.Get());
		W->OverlapMultiByObjectType(Near, Door.ImpactPoint, FQuat::Identity, Obj, FCollisionShape::MakeSphere(600.f), Q);
		for (const FOverlapResult& O : Near)
		{
			if (Names.Num() > 150) break;
			if (Cast<APawn>(O.GetActor())) continue;
			NamesOf(O.GetActor(), O.GetComponent());
		}
	}
	// the names' words: the kind said most (a bank's own word counts for more than one of a shop's many), if it was said clearly
	// (SunsetCityPlaces.h)
	SunsetPlaces::FLooks Votes;
	for (const FString& One : Names) Votes.Add(std::string(TCHAR_TO_UTF8(*One)));
	const int32 Best = Votes.Best();
	FString Heard;
	for (const std::string& Wd : Votes.Heard)
	{
		if (!Heard.IsEmpty()) Heard += TEXT(" ");
		Heard += UTF8_TO_TCHAR(Wd.c_str());
	}
	PlaceSeen.Add(Cell, Best);
	// (written down for the checkup: the names round each door, so the game can be taught more of them)
	static int32 Written = 0;
	if (Written < 300)
	{
		const FString File = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCityBuildings.txt"));
		if (Written == 0) FFileHelper::SaveStringToFile(FString(TEXT("# The names of the city's parts round each door, and what Sunset City took the building to be\n")), *File);
		++Written;
		TArray<FString> List = Names.Array();
		List.Sort();
		const FString Line = FString::Printf(TEXT("%d,%d: %s (%s): %s\n"), Cell.X, Cell.Y, Best >= 0 ? SunsetRooms::PlaceName(Best) : TEXT("nothing to go by"),
			*Heard, *FString::Join(List, TEXT(" | ")).Left(2000));
		FFileHelper::SaveStringToFile(Line, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	}
	return Best;
}

// Through a door whose building is known: in (a shop, a bank, your own place, a gym you are a member of), or its menu (for sale, membership).
// False when its room did not come in when the game was set up (E then does what it did before: the shop's menu).
bool ASunsetCityDirector::GoToPlace(APlayerController* PC, int32 Place)
{
	const int32 Room = SunsetRooms::RoomOf(Place);
	if (Room < 0 || !RoomReady.IsValidIndex(Room) || !RoomReady[Room])
	{
		UE_LOG(LogTemp, Log, TEXT("Sunset City: door check: a %s, but its room (%d) is not ready"), SunsetRooms::PlaceName(Place), Room);
		Note(FString::Printf(TEXT("The %s's room did not come in when the game was set up (close the game and double-click Sunset City to bring it in)."), SunsetRooms::PlaceName(Place)));
		return false;
	}
	PendingRoom = Room;
	const bool bMine = PendingDoor >= 0 ? DoorIsMine(PendingDoor)
		: (Place == SunsetRooms::Home && bOwnHome && PendingCell == HomeCell) || (Place == SunsetRooms::Garage && bOwnGarage && PendingCell == GarageCell);
	const bool bToBuy = Place == SunsetRooms::Home || Place == SunsetRooms::Garage;
	if (bToBuy ? bMine : (Place != SunsetRooms::Gym || bGym)) StartDoor(PC, Room, SunsetRooms::FadeIn);
	else OpenMenu(PC, Place == SunsetRooms::Home ? 3 : Place == SunsetRooms::Garage ? 4 : 5);
	return true;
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
		if (Train >= 0.f || HoldUp >= 0.f || Robbing >= 0) return true;
		if (!bOnFoot) { Note(FString::Printf(TEXT("Get out of the car first: %s by its space takes it out to the street."), *Controls.Label(ESunsetAct::HoldUp))); return true; }
		const int32 Spot = SpotHere();
		if (Spot >= 0) UseSpot(PC, Spot);
		else Note(TEXT("Nothing to do just here. The way out is the door you came in by."));
		return true;
	}
	if (!bOnFoot) return false;
	FHitResult H;
	PendingDoor = -1;
	if (bFronts)
	{
		// the door in front of you; at a wall with none, one is put there (with your fists out: with a gun it is a hold-up from the street, as before)
		int32 Door = DoorNear(300.f);
		if (Door < 0 && InArea >= 0) { Note(TEXT("Every building here has a door: go up to one.")); return true; }
		if (Door < 0)
		{
			if (Weapon != 0 || !DoorAhead(H)) return false;
			Door = MakeDoor(H, true);
			if (Door < 0) { Note(TEXT("There is no room for a door just here: try a little further along the wall.")); return true; }
			if (!IsValid(Doors[Door].Actor)) PutUpFront(Door);
		}
		if (Wanted > 0) { Note(TEXT("Not with the police after you: lose them first.")); return true; }
		if (Hostage.IsValid()) { Note(TEXT("Let your hostage go first.")); return true; }
		const FSunsetFront& D = Doors[Door];
		PendingDoor = Door;
		PendingCell = SunsetRooms::CellOf(D.At);
		PendingAt = D.At;
		PendingOut = D.StandAt();
		PendingYaw = D.Yaw + 180.f;
		return GoToPlace(PC, D.Place);
	}
	if (!DoorAhead(H)) return false;
	const FIntPoint Cell = SunsetRooms::CellOf(H.ImpactPoint);
	bool bKnown = false;
	const int32 Place = PlaceAt(Cell, H, bKnown);
	if (Weapon != 0 && !(bKnown && Place == SunsetRooms::Bank)) return false;          // (a gun out: the hold-up, as before; a bank is held up inside)
	if (Wanted > 0) { Note(TEXT("Not with the police after you: lose them first.")); return true; }
	if (Hostage.IsValid()) { Note(TEXT("Let your hostage go first.")); return true; }
	PendingCell = Cell;
	PendingAt = H.ImpactPoint;
	PendingOut = PlayerLoc;
	PendingYaw = float(H.ImpactNormal.Rotation().Yaw);
	if (!bKnown)
	{
		// the first time at this building: WHAT IS THIS PLACE? (the guess on top: E again goes in)
		PendingGuess = Place;
		OpenMenu(PC, 6);
		return true;
	}
	return GoToPlace(PC, Place);
}

// Through a door (SunsetRooms::EDoorPhase). Where the building has a front you walk through it (SunsetCityDoors.cpp); else, and for sleeping and
// going out with the car, the screen fades.
void ASunsetCityDirector::StartDoor(APlayerController* PC, int32 Room, int32 Phase)
{
	if (Phase == SunsetRooms::FadeIn)
	{
		DoorCell = PendingCell;
		DoorAt = PendingAt;
		DoorOut = PendingOut;
		DoorOutYaw = PendingYaw;
		DoorIndex = PendingDoor;
		bLeafShuts = false;
		if (DoorIndex >= 0)
		{
			if (!ReadyRoom(Room, DoorIndex)) { Note(TEXT("This door is locked: try another building.")); return; }
			RoomWait = 0.f;
			const bool bSeen = RoomsSeen.IsValidIndex(Room) && RoomsSeen[Room];
			if (bSeen || RoomStillBuilding() == 0) StartWalk(PC, true);
			else DoorPhase = SunsetRooms::WalkWait;
			return;
		}
	}
	if (Phase == SunsetRooms::FadeOut && Doors.IsValidIndex(DoorIndex) && IsValid(Doors[DoorIndex].Actor)) { StartWalk(PC, false); return; }
	DoorPhase = Phase;
	DoorRoom = Room;
	DoorTime = 0.f;
	DoorSkip = 0;
	bDoorDone = false;
	RoomWait = 0.f;
	Hud.Prompt.Empty();
	if (PC) PC->SetIgnoreMoveInput(true);
}

void ASunsetCityDirector::UpdateInterior(APlayerController* PC, float Real)
{
	if (bInCar && PlayerPawn.Get()) LastCar = PlayerPawn.Get();          // (for the garage: the car you got out of)
	if (!bInteriors) { Hud.Prompt.Empty(); Hud.Fade = 0.f; return; }
	UpdateLeaf(Real);
	UpdateStreet();
	if (IsValid(RoomLook) && RoomPreset != FSunsetCityGraphics::Now())
	{
		// (another graphics setting chosen while a room is there: its camera follows at once, its lamps when it is next built)
		RoomPreset = FSunsetCityGraphics::Now();
		FSunsetCityGraphics::Indoors(RoomLook->Settings, BuiltRoom >= 0 ? SunsetInteriorData::Rooms[BuiltRoom].WB : 0.f);
	}
	if (DoorPhase >= SunsetRooms::WalkIn) { Hud.Fade = 0.f; UpdateWalk(PC, Real); return; }
	UpdateDoors(Real);

	// the screen going dark, what happens behind it, and the room (or the street) coming up
	if (DoorPhase != 0)
	{
		if (DoorSkip > 0) --DoorSkip;
		else DoorTime += Real;
		const float Hold = DoorPhase == 3 ? SunsetRooms::SleepHold : SunsetRooms::DarkHold;
		if (!bDoorDone && DoorTime >= SunsetRooms::DarkIn)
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
			DoorTime = SunsetRooms::DarkIn;
			DoorSkip = 2;
			if (!bOk) DoorTime = SunsetRooms::DarkIn + Hold;
		}
		// Going in, the first time a room is built: the screen stays dark (up to half a minute) while Unreal gets its materials, textures and
		// meshes ready for the graphics card, else the room comes up as a grey checkerboard until they are.
		if (DoorPhase == 1 && bDoorDone && InRoom >= 0 && DoorTime >= SunsetRooms::DarkIn + Hold && RoomWait <= SunsetRooms::RoomWaitMax)
		{
			const int32 Left = RoomStillBuilding();
			if (Left > 0 && RoomWait < SunsetRooms::RoomWaitMax)
			{
				if (RoomWait == 0.f) UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: waiting for %d shaders, textures or meshes to be ready"), Left);
				RoomWait += Real;
				DoorTime = SunsetRooms::DarkIn + Hold;
				Hud.Small = FString::Printf(TEXT("Getting the room ready (only the first time): %d to go"), Left);
				Hud.SmallTime = 0.5f;
			}
			else
			{
				if (RoomWait > 0.f) UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: %s after %.1f s (%d left)"), Left > 0 ? TEXT("gave up waiting") : TEXT("ready"), RoomWait, Left);
				RoomWait = SunsetRooms::RoomWaitMax + 1.f;
				Hud.SmallTime = 0.f;
			}
		}
		const float T = DoorTime;
		Hud.Fade = T < SunsetRooms::DarkIn ? T / SunsetRooms::DarkIn : T < SunsetRooms::DarkIn + Hold ? 1.f
			: FMath::Clamp(1.f - (T - SunsetRooms::DarkIn - Hold) / SunsetRooms::DarkOut, 0.f, 1.f);
		if (T >= SunsetRooms::DarkIn + Hold + SunsetRooms::DarkOut)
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
		UpdateRobbing(PC, Real);
		UpdateFolk(Real);
		const int32 Spot = (Train < 0.f && HoldUp < 0.f && Robbing < 0 && bOnFoot) ? SpotHere() : -1;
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
		if (bFronts) DoorPrompt = LookAtDoor();
		else if (bOnFoot && MenuKind == 0 && HoldUp < 0.f && CustodyKind == 0 && PlayerVel.Size2D() < 250.f && DoorAhead(H))
		{
			const FIntPoint Cell = SunsetRooms::CellOf(H.ImpactPoint);
			bool bKnown = false;
			const int32 Place = PlaceAt(Cell, H, bKnown);
			const int32 Room = SunsetRooms::RoomOf(Place);
			const FString Key = Controls.Label(ESunsetAct::HoldUp) + TEXT("   ");
			if (!bKnown)
			{
				// (not known yet: E asks what it is)
				if (Weapon != 0) DoorPrompt = Key + TEXT("hold up the place");
				else if (Wanted > 0) DoorPrompt = TEXT("Not while the police are after you");
				else DoorPrompt = Key + TEXT("go in (say what this place is)");
			}
			else if (Room >= 0 && RoomReady.IsValidIndex(Room) && RoomReady[Room])
			{
				FString Name = SunsetRooms::PlaceName(Place);
				if (Weapon != 0 && Place != SunsetRooms::Bank) DoorPrompt = Key + (Place == SunsetRooms::Shop ? TEXT("hold up the shop") : TEXT("hold up the place"));
				else if (Wanted > 0) { Name[0] = FChar::ToUpper(Name[0]); DoorPrompt = Name + TEXT(": not while the police are after you"); }
				else if (Place == SunsetRooms::Bank) DoorPrompt = Key + (Weapon != 0 ? TEXT("go in: bank (hold it up at the counter)") : TEXT("go in: bank"));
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

// What E does at the door in front of you, for the bottom of the screen; and the room behind it built while you walk up, so that the door opens at once.
FString ASunsetCityDirector::LookAtDoor()
{
	const bool bLooking = bOnFoot && MenuKind == 0 && HoldUp < 0.f && CustodyKind == 0;
	const int32 Door = bLooking ? DoorNear(420.f) : -1;
	if (Door < 0)
	{
		NearDoorFor = 0.f;
		// (far from the one built last: its room is not needed any more)
		if (BuiltFor >= 0 && (!Doors.IsValidIndex(BuiltFor) || FVector::Dist2D(Doors[BuiltFor].At, PlayerLoc) > 3000.0)) ClearRoom();
		return FString();          // (nothing said at a wall, a lamp post or a tree: only where there is a door to be seen)
	}
	const FSunsetFront& D = Doors[Door];
	const int32 Room = SunsetRooms::RoomOf(D.Place);
	NearDoorFor += 0.2f;
	if (Wanted == 0 && NearDoorFor > 0.5f && PlayerVel.Size2D() < 450.f && !ReadyRoom(Room, Door)) NearDoorFor = -5.f;          // (not at once again)
	const FVector P = D.Frame().InverseTransformPosition(PlayerLoc);
	if (P.X < -300.0) return FString();

	FString Name = SunsetRooms::PlaceName(D.Place);
	if (Wanted > 0) { Name[0] = FChar::ToUpper(Name[0]); return Name + TEXT(": not while the police are after you"); }
	const FString Key = Controls.Label(ESunsetAct::HoldUp) + TEXT("   ");
	switch (D.Place)
	{
	case SunsetRooms::Home: return DoorIsMine(Door) ? Key + TEXT("go in: home") : Key + TEXT("apartment for sale, ") + SunsetRooms::Cash(SunsetRooms::HomePrice);
	case SunsetRooms::Garage: return DoorIsMine(Door) ? Key + TEXT("go in: your garage") : Key + TEXT("garage for sale, ") + SunsetRooms::Cash(SunsetRooms::GaragePrice);
	case SunsetRooms::Gym: return bGym ? Key + TEXT("go in: boxing gym") : Key + TEXT("boxing gym, membership ") + SunsetRooms::Cash(SunsetRooms::GymPrice);
	case SunsetRooms::House: return Key + TEXT("break in: someone's house");
	default: return Key + TEXT("go in: ") + Name + (Weapon != 0 ? TEXT(" (hold it up inside)") : TEXT(""));
	}
}

// Behind the dark screen, where the building has no front of its own.
bool ASunsetCityDirector::GoIn(APlayerController* PC, int32 Room)
{
	if (!ReadyRoom(Room, -1))
	{
		Note(TEXT("This door is locked: try another building."));
		return false;
	}
	HideOutside(true);
	if (IsValid(RoomLook)) RoomLook->bEnabled = true;
	if (IsValid(RoomSky)) RoomSky->SetVisibility(true);
	const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[Room];
	float Half = 92.f;
	if (const ACharacter* Ch = Cast<ACharacter>(PlayerPawn.Get())) if (Ch->GetCapsuleComponent()) Half = Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	MovePlayer(PC, RoomOrigin + FVector(R.SpawnX, R.SpawnY, Half + 3.f), R.SpawnYaw);
	ArriveIn();
	return true;
}

// You are in the room (over its doorstep, or out of the dark): its title, and what there is to do.
void ASunsetCityDirector::ArriveIn()
{
	if (BuiltRoom < 0) return;
	InRoom = BuiltRoom;
	Train = -1.f;
	Robbing = -1;
	bRobbedHere = false;
	const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[InRoom];

	// a garage: the car you got out of by its door goes in with you (one car)
	bool bCarIn = false;
	const bool bGarage = SunsetRooms::Is(R.Kind, "garage");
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
			SpawnKeptCar();
		}
	}
	SetStreetSound(0.3f);
	SunsetPeople::FaceLit(PlayerPawn.Get());

	FString Sub;
	const FString Key = Controls.Label(ESunsetAct::HoldUp);
	if (SunsetRooms::Is(R.Kind, "shop") || SunsetRooms::Is(R.Kind, "liquor")) Sub = Key + TEXT(" at the counter: buy, or with a gun out, hold up the till");
	else if (SunsetRooms::Is(R.Kind, "diner")) Sub = Key + TEXT(" at the till: a hot meal, or with a gun out, hold it up");
	else if (SunsetRooms::Is(R.Kind, "jeweller")) Sub = Key + TEXT(" at a case: smash it and take what is in it");
	else if (SunsetRooms::Is(R.Kind, "office")) Sub = Key + TEXT(" at the desks: see what is worth taking. The safe is in the back office");
	else if (SunsetRooms::Is(R.Kind, "house")) Sub = TEXT("Nobody is in. See what is worth taking, and get out before someone calls it in");
	else if (SunsetRooms::Is(R.Kind, "bank")) Sub = Key + TEXT(" at the open window: the teller; with a gun out, hold up the bank");
	else if (SunsetRooms::Is(R.Kind, "home")) Sub = TEXT("Home. ") + Key + TEXT(" at the bed: sleep and save; at the fridge: eat");
	else if (SunsetRooms::Is(R.Kind, "gym")) Sub = Key + FString::Printf(TEXT(" at a bag or the weights: train (strength %d of %d)"), GymStrength, SunsetRooms::MaxStrength);
	else if (bCarIn) Sub = TEXT("Your car is kept here");
	else if (!StoredCar.IsEmpty()) Sub = TEXT("Your car is here. ") + Key + TEXT(" by it: take it out");
	else Sub = TEXT("Get out of a car by the door outside, then come in: it is kept here");
	const bool bSigned = Doors.IsValidIndex(DoorIndex) && !SunsetRooms::Is(R.Kind, "house") && !SunsetRooms::Is(R.Kind, "home") && !SunsetRooms::Is(R.Kind, "garage");
	Say(bSigned ? SunsetRooms::Str(SunsetDoorPath::NameOf(Doors[DoorIndex].Place, Doors[DoorIndex].Seed)) : SunsetRooms::Str(R.Title), Sub);
}

// Out of the room: what was going on in it is over (the room itself stays a while, in case you go back in).
void ASunsetCityDirector::LeaveRoom()
{
	SetStreetSound(1.f);
	if (IsValid(FolkLight)) FolkLight->SetVisibility(false);
	FolkLit = 0.f;
	InRoom = -1;
	Train = -1.f;
	Robbing = -1;
	bRobbedHere = false;
}

void ASunsetCityDirector::GoOut(APlayerController* PC)
{
	ClearRoom();
	HideOutside(false);
	LeaveRoom();
	MovePlayer(PC, DoorOut, DoorOutYaw);
}

// Out at once, with no fade (busted or wasted inside, or the game ending): everything outside as it was.
void ASunsetCityDirector::EndInteriorNow()
{
	if (DoorPhase >= SunsetRooms::WalkIn) EndWalk(GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr, false, true);
	CloseView();
	if (IsValid(DoorLight)) DoorLight->bEnabled = false;
	DoorLightFor = 0.f;
	if (bLeafShuts) { bLeafShuts = false; LeafOpen = 0.f; SetLeaf(DoorIndex, 0.f); }
	DoorPhase = 0;
	Hud.Fade = 0.f;
	Hud.Prompt.Empty();
	Train = -1.f;
	if (InRoom < 0 && !RoomActor && HiddenOutside.Num() == 0) return;
	ClearRoom();
	HideOutside(false);
	LeaveRoom();
}

void ASunsetCityDirector::MovePlayer(APlayerController* PC, const FVector& Loc, float Yaw)
{
	const FRotator Rot(0.f, Yaw, 0.f);
	if (ACharacter* Ch = Cast<ACharacter>(PlayerPawn.Get()))
	{
		StandUpNow(Ch);
		if (!Ch->TeleportTo(Loc, Rot)) Ch->TeleportTo(Loc, Rot, false, true);
		if (UCharacterMovementComponent* CM = Ch->GetCharacterMovement()) CM->StopMovementImmediately();
	}
	if (PC) PC->SetControlRotation(Rot);
	PlayerLoc = Loc;
}

namespace SunsetRooms
{
	// A light or a piece of the sky of the world being played (not a class's own or another world's), and on.
	static bool OnOutside(const USceneComponent* C, const UWorld* W)
	{
		return C && !C->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && C->GetWorld() == W && C->IsRegistered() && C->IsVisible();
	}
}

// How high the sun is: how bright the daylight in the rooms' windows is. (Read while the sun is on: in the street.)
void ASunsetCityDirector::MeasureDaylight()
{
	if (HiddenOutside.Num() > 0) return;
	float SunUp = -2.f;
	for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
		if (SunsetRooms::OnOutside(*It, GetWorld())) SunUp = FMath::Max(SunUp, float(-It->GetForwardVector().Z));
	Daylight = SunUp > -2.f ? FMath::Clamp(SunUp * 4.f, 0.04f, 1.f) : 1.f;
}

// The sun, the sky, the clouds and the fog are off while you are in a room (deep under the street they would light and fog it), and back on
// when you come out.
void ASunsetCityDirector::HideOutside(bool bHide)
{
	if (!bHide)
	{
		for (const TWeakObjectPtr<USceneComponent>& C : HiddenOutside) if (C.IsValid()) C->SetVisibility(true);
		HiddenOutside.Reset();
		return;
	}
	EndStreet();
	UWorld* W = GetWorld();
	auto Hide = [&](USceneComponent* C) { if (SunsetRooms::OnOutside(C, W) && C != static_cast<USceneComponent*>(FolkLight.Get())) { C->SetVisibility(false); HiddenOutside.AddUnique(C); } };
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

// A mesh of the rooms or the fronts by its name in SunsetCityInteriorData.h (looked for once).
UStaticMesh* ASunsetCityDirector::RoomMesh(const char* Token)
{
	const FString Key = SunsetRooms::Str(Token);
	if (const TObjectPtr<UStaticMesh>* Have = InteriorMeshes.Find(Key)) return Have->Get();
	UStaticMesh* M = nullptr;
	if (const FString* Path = InteriorPaths.Find(Key)) M = LoadObject<UStaticMesh>(nullptr, **Path);
	if (!M) UE_LOG(LogTemp, Warning, TEXT("Sunset City interiors: %s is not there (left out)"), *Key);
	InteriorMeshes.Add(Key, M);
	return M;
}

// A part that came in with no material (Unreal draws it as its grey checkerboard): painted the colour of what it is made of instead (a wall's or
// floor's own colour, from SunsetCityInteriorData.h, by its material slot's name), or a plain warm grey (a model).
void ASunsetCityDirector::PaintPlain(const TArray<UStaticMeshComponent*>& Parts, const char* Whose)
{
	const UMaterialInterface* Grid = UMaterial::GetDefaultMaterial(MD_Surface);
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	int32 Painted = 0, Coloured = 0;
	for (UStaticMeshComponent* C : Parts)
	{
		const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr;
		if (!M || !Plain) continue;
		const TArray<FStaticMaterial>& Slots = M->GetStaticMaterials();
		for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
		{
			const UMaterialInterface* Have = Slots[Slot].MaterialInterface;
			if (Have && Have != Grid) continue;
			const SunsetInteriorData::FSurface* Sf = SunsetRooms::SurfaceOf(Slots[Slot].MaterialSlotName.ToString());
			const FLinearColor Colour = Sf ? FLinearColor(Sf->R, Sf->G, Sf->B, 1.f) : FLinearColor(0.32f, 0.27f, 0.22f, 1.f);
			if (UMaterialInstanceDynamic* Dm = SunsetRooms::Tint(Plain, C, Colour)) { C->SetMaterial(Slot, Dm); ++Painted; Coloured += Sf ? 1 : 0; }
		}
	}
	static int32 Told = 0;
	if (Painted > 0 && Told++ < 30)
		UE_LOG(LogTemp, Warning, TEXT("Sunset City interiors: %s: %d parts came in with no material, painted plain instead (%d in their own colour)"),
			*SunsetRooms::Str(Whose), Painted, Coloured);
}

void ASunsetCityDirector::BuildRoom(int32 Room)
{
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
		UStaticMesh* M = RoomMesh(R.Pieces[i]);
		if (!M) continue;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		Put(C, EComponentMobility::Movable);
		Shell.Add(C);
		KeepTake(SunsetRooms::Str(R.Pieces[i]), C);
		const FBox B = M->GetBoundingBox();
		Span += B;
		++Pieces;
		if (bTell)
		{
			const UMaterialInterface* Mat = M->GetMaterial(0);
			const TArray<FStaticMaterial>& Slots = M->GetStaticMaterials();
			UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: piece %s: %s to %s, drawable %s, material %s (slot %s, %d slots)"), *SunsetRooms::Str(R.Pieces[i]),
				*B.Min.ToCompactString(), *B.Max.ToCompactString(), M->HasValidRenderData() ? TEXT("yes") : TEXT("NO"), *GetNameSafe(Mat),
				Slots.Num() > 0 ? *Slots[0].MaterialSlotName.ToString() : TEXT("-"), Slots.Num());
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
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!bShell)
	{
		for (UStaticMeshComponent* C : Shell) C->SetVisibility(false);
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
		const FLinearColor WallColour(0.62f, 0.58f, 0.52f), FloorColour(0.3f, 0.19f, 0.1f), CeilingColour(0.8f, 0.8f, 0.78f);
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
		UStaticMesh* M = RoomMesh(P.Model);
		if (!M) continue;
		if (P.Take >= 0)
		{
			// (something that can be taken: on its own, to be gone when it is. From 100: it goes with the glass of number 0, 1...; from 200: it is
			// what is left of that glass, there once it is broken)
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
			C->SetStaticMesh(M);
			C->SetRelativeLocationAndRotation(FVector(P.X, P.Y, P.Z), FRotator(0.f, P.Yaw, 0.f));
			C->SetRelativeScale3D(FVector(P.SX, P.SY, P.SZ));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCanEverAffectNavigation(false);
			Put(C, EComponentMobility::Movable);
			Shell.Add(C);
			KeepTake(FString::Printf(TEXT("_%s%d_X"), P.Take >= 200 ? TEXT("shards") : P.Take >= 100 ? TEXT("glass") : TEXT("take"), P.Take % 100), C);
			++Things;
			continue;
		}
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

	{
		TArray<UStaticMeshComponent*> Parts(Shell);
		for (const TPair<FString, UInstancedStaticMeshComponent*>& Set : Sets) Parts.Add(Set.Value);
		PaintPlain(Parts, R.Name);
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
		if (B.X1 < 5.f && B.Z0 < 5.f && B.Y0 > R.DoorY - 65.f && B.Y1 < R.DoorY + 65.f) RoomBlock = C;          // (across the doorway)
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
		UMaterialInstanceDynamic* Street = nullptr;
		if (G.bWindow)
		{
			// (the real street outside: seen from the door for a window beside it, from its own foot for one in another wall)
			const FVector Mid = (Lo + Hi) * 0.5;
			const bool bAcross = Hi.X - Lo.X < Hi.Y - Lo.Y, bFrontWall = bAcross && Mid.X < R.SizeX * 0.5;
			const FVector Out = bAcross ? FVector(bFrontWall ? -1.0 : 1.0, 0.0, 0.0) : FVector(0.0, Mid.Y < 0.0 ? -1.0 : 1.0, 0.0);
			const FVector Foot = bFrontWall ? FVector(0.0, R.DoorY, 0.0) : bAcross ? FVector(R.SizeX, Mid.Y, 0.0) : FVector(Mid.X, 0.5 * R.SizeY * Out.Y, 0.0);
			Street = StreetPane(C, Out, RoomOrigin + Foot, 1.f);
		}
		C->SetMaterial(0, Street ? Street : SunsetRooms::Tint(Glow, C, FLinearColor(G.R * Nits, G.G * Nits, G.B * Nits, 1.f)));
		C->SetCastShadow(false);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		Put(C, EComponentMobility::Movable);
	}

	// what is painted, spilt and scuffed on the walls and the floor: each laid over whatever is there
	int32 Marks = 0;
	for (int32 i = 0; i < R.NumMarks; ++i)
	{
		const SunsetInteriorData::FMark& Mk = R.Marks[i];
		const FString* Path = InteriorPaths.Find(SunsetRooms::Str(Mk.Name));
		UMaterialInterface* Paint = Path ? LoadObject<UMaterialInterface>(nullptr, **Path) : nullptr;
		if (!Paint) continue;
		// (Unreal lays a decal along its own x, the picture's right along its z and the picture's down along its y)
		const FRotationMatrix Faces(FRotator(Mk.Pitch, Mk.Yaw, 0.f));
		UDecalComponent* D = NewObject<UDecalComponent>(A);
		D->SetDecalMaterial(Paint);
		D->DecalSize = FVector(Mk.Deep, 0.5f * Mk.H, 0.5f * Mk.W);
		D->SetFadeScreenSize(0.f);
		D->SetSortOrder(i);
		D->SetRelativeLocationAndRotation(FVector(Mk.X, Mk.Y, Mk.Z), FRotationMatrix::MakeFromXY(-Faces.GetUnitAxis(EAxis::X), -Faces.GetUnitAxis(EAxis::Z)).Rotator());
		Put(D, EComponentMobility::Movable);
		++Marks;
	}

	// the lights, in lumens and kelvin, as a real lamp of that kind gives, and as big as one (the bigger what shines, the softer its shadows).
	// With MegaLights every one of them casts its shadows; without, those that matter most.
	const bool bSoft = FSunsetCityGraphics::SoftLamps();
	for (int32 i = 0; i < R.NumLamps; ++i)
	{
		const SunsetInteriorData::FLamp& L = R.Lamps[i];
		ULocalLightComponent* C = nullptr;
		if (L.Type == 1 || L.Type == 3)
		{
			USpotLightComponent* S = NewObject<USpotLightComponent>(A);
			S->SetOuterConeAngle(L.Cone);
			S->SetInnerConeAngle(L.Cone * (L.Type == 3 ? 0.97f : 0.55f));
			S->SetSourceRadius(bSoft ? L.Soft : FMath::Min(L.Soft, 3.f));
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
			P->SetSourceRadius(bSoft ? L.Soft : FMath::Min(L.Soft, 4.f));
			C = P;
		}
		C->SetRelativeLocationAndRotation(FVector(L.X, L.Y, L.Z), FRotator(L.Pitch, L.Yaw, 0.f));
		C->SetIntensityUnits(ELightUnits::Lumens);
		C->SetIntensity(L.Lumens * (L.bWindow ? Daylight : 1.f));
		C->SetAttenuationRadius(L.Reach);
		C->SetUseTemperature(true);
		C->SetTemperature(L.Kelvin);
		C->SetCastShadows(L.bShadow || bSoft);
		Put(C, EComponentMobility::Movable);
	}

	// A soft light that reaches people only, as a film has one beside its camera: under lamps in the ceiling a face is otherwise mostly shadow. No
	// shadows of its own, and nothing else in the room shows it. (LightFolk keeps it by the camera while you are in.)
	{
		UDirectionalLightComponent* D = NewObject<UDirectionalLightComponent>(A);
		D->SetUsingAbsoluteRotation(true);
		D->SetAtmosphereSunLight(false);
		D->bAllowMegaLights = false;
		D->SetForwardShadingPriority(-10);
		D->SetIntensity(0.f);
		D->SetUseTemperature(true);
		D->SetTemperature((R.WB > 0.f ? R.WB : 4800.f) + 700.f);
		D->SetLightSourceAngle(50.f);
		D->SetSpecularScale(0.4f);
		D->SetCastShadows(false);
		D->SetAffectReflection(false);
		D->SetAffectGlobalIllumination(false);
		D->SetAffectTranslucentLighting(false);
		D->SetVolumetricScatteringIntensity(0.f);
		D->SetLightingChannels(false, true, false);
		D->SetVisibility(false);
		Put(D, EComponentMobility::Movable);
		FolkLight = D;
		FolkLit = 0.f;
	}

	// the camera's exposure for a room, held near what the room was made for (on once the camera is in: the room is built while you are in the street)
	{
		UPostProcessComponent* PP = NewObject<UPostProcessComponent>(A);
		PP->bUnbound = true;
		PP->Priority = SunsetCityLook::Room;
		PP->BlendWeight = 1.f;
		PP->bEnabled = false;
		FPostProcessSettings& S = PP->Settings;
		SunsetRooms::RoomExposure(S, R.EV, 3.f);
		FSunsetCityGraphics::Indoors(S, R.WB);
		RoomPreset = FSunsetCityGraphics::Now();
		Put(PP, EComponentMobility::Movable);
		RoomLook = PP;
	}

	A->PrestreamTextures(5.f, true);
	UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: %s at %s: %d of %d pieces, %d of %d things, %d lights%s, %d of %d marks, %s in its windows"), *SunsetRooms::Str(R.Name), *RoomOrigin.ToString(),
		Pieces, R.NumPieces, Things, R.NumProps, R.NumLamps, bSoft ? TEXT(" (soft shadows from each)") : TEXT(""), Marks, R.NumMarks, StreetPaint && StreetPicture ? TEXT("the street") : TEXT("plain daylight"));
}

void ASunsetCityDirector::ClearRoom()
{
	if (IsValid(Clerk)) Clerk->Destroy();
	Clerk = nullptr;
	for (ACharacter* C : Folk) if (IsValid(C)) C->Destroy();
	Folk.Reset();
	FolkGlance.Reset();
	RoomLooks.Reset();
	FolkCame.Reset();
	FolkScare = 0.f;
	bClerkCame = false;
	FolkLooks = -1;
	FolkWaited = 0.f;
	FolkSeed = uint32(FMath::Rand());          // (other customers next time)
	if (IsValid(KeptCar)) KeptCar->Destroy();
	KeptCar = nullptr;
	if (IsValid(RoomActor)) RoomActor->Destroy();
	RoomActor = nullptr;
	RoomLook = nullptr;
	FolkLight = nullptr;
	RoomLeaf = nullptr;
	RoomSky = nullptr;
	RoomBlock = nullptr;
	Takes.Reset();
	BuiltRoom = -1;
	BuiltFor = -1;
}

// Someone standing (or sitting) in the room in Look, going round Move (one of the plugin's), their feet on Feet, at their best: you walk right
// up to them. They stay where they are.
ACharacter* ASunsetCityDirector::PutInRoom(const FVector& Feet, float Yaw, USunsetLook* Look, const TCHAR* Move, float StartAt)
{
	ACharacter* B = SpawnPerson(Feet, Yaw, Look, TEXT("SunsetClerk"), true);
	if (!B) return nullptr;
	if (USunsetPersonAnim* Anim = PersonAnim(B))
	{
		if (TSharedPtr<const SunsetMoves::FMove> Found = MoveBook->Find(Move)) { Anim->Moves.Idle = Found; Anim->bAtPlace = FCString::Strcmp(Move, TEXT("Idle_Stand")) != 0; }
		Anim->StartAt = StartAt;
	}
	if (UCharacterMovementComponent* CM = B->GetCharacterMovement()) CM->DisableMovement();
	// (nothing moves them down onto the floor: the body's own feet put on it)
	B->SetActorLocation(FVector(Feet.X, Feet.Y, Feet.Z - Look->MeshPlace.GetLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
	SunsetPeople::BestDetail(B);
	SunsetPeople::FaceLit(B);
	if (USkeletalMeshComponent* M = B->GetMesh()) M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	RoomLooks.Add(Look);
	return B;
}

// The clerk (or the bank's teller) behind the counter: one of the game's own people, the same one in the same place every time (SunsetCityCast.cpp);
// without them, someone seen in the street, in their own clothes (at the bank and the jeweller's the best dressed there is). They stand at the till with
// Sunset City's own animation. No one the moves fit: no clerk; the counter works the same.
void ASunsetCityDirector::SpawnClerk()
{
	if (BuiltRoom < 0 || bClerkCame) return;
	const SunsetInteriorData::FRoom& Here = SunsetInteriorData::Rooms[BuiltRoom];
	const SunsetInteriorData::FSpot* S = SunsetRooms::FindSpot(Here, "clerk");
	if (!S) return;
	const bool bSmart = SunsetRooms::Is(Here.Kind, "bank") || SunsetRooms::Is(Here.Kind, "jeweller");
	bool bComing = false;
	TArray<USunsetLook*> Worn;
	for (USunsetLook* L : RoomLooks) Worn.Add(L);
	USunsetLook* Look = PickMade(SunsetCast::JobIn(Here.Kind), Doors.IsValidIndex(BuiltFor) ? Doors[BuiltFor].Seed : 7u, Worn, bComing);
	if (!Look && bComing && FolkWaited < SunsetRooms::WaitsFor) return;          // (in a moment)
	if (!Look) Look = PickLookFor(bSmart, Worn);
	Clerk = PutInRoom(RoomOrigin + FVector(S->X, S->Y, S->Z), S->Yaw, Look, TEXT("Idle_Counter"), 0.f);
	if (!Clerk) return;
	bClerkCame = true;
	SunsetPeople::EmptyHands(Clerk, true);
	static bool bTold = false;
	if (!bTold) { bTold = true; SunsetPeople::Tell(Clerk, TEXT("clerk")); }
}

// The others in the room: more who work there, and customers, each someone else (when there is no one left who is not in there already, no
// more for now: never the same person twice). Asked again as more people become known, it fills the places that are still empty.
void ASunsetCityDirector::SpawnFolk()
{
	if (BuiltRoom < 0 || CVarScFolk.GetValueOnGameThread() == 0) return;
	const SunsetInteriorData::FRoom& Here = SunsetInteriorData::Rooms[BuiltRoom];
	const bool bSmart = SunsetRooms::Is(Here.Kind, "bank") || SunsetRooms::Is(Here.Kind, "jeweller") || SunsetRooms::Is(Here.Kind, "office");
	FolkLooks = LooksKnown();
	const int32 Before = Folk.Num();
	Folk.SetNum(Here.NumFolk);
	FolkCame.SetNumZeroed(Here.NumFolk);
	for (int32 i = Before; i < Here.NumFolk; ++i) FolkGlance.Add(FMath::FRandRange(-6.f, -1.f));
	int32 In = 0, New = 0;
	for (int32 i = 0; i < Here.NumFolk; ++i)
	{
		if (FolkCame[i]) { ++In; continue; }
		const SunsetInteriorData::FFolk& F = Here.Folk[i];
		TArray<USunsetLook*> Worn;
		for (USunsetLook* L : RoomLooks) Worn.Add(L);
		bool bComing = false;
		const bool bDesk = F.bStaff && F.Move[0] == 'S';          // (who sits at a desk in the bank runs it)
		const SunsetCast::EJob What = !F.bStaff ? SunsetCast::Folk : bDesk && SunsetRooms::Is(Here.Kind, "bank") ? SunsetCast::Manager : SunsetCast::JobIn(Here.Kind);
		USunsetLook* Look = PickMade(What, (F.bStaff && Doors.IsValidIndex(BuiltFor) ? Doors[BuiltFor].Seed : FolkSeed) + uint32(i) * 77u, Worn, bComing);
		if (!Look && bComing && FolkWaited < SunsetRooms::WaitsFor) continue;          // (in a moment)
		if (!Look) Look = PickLookFor(F.bStaff && bSmart, Worn);
		if (!Look) break;
		ACharacter* B = PutInRoom(RoomOrigin + FVector(F.X, F.Y, F.Z), F.Yaw, Look, *SunsetRooms::Str(F.Move), FMath::Frac(0.37f * float(i + 1)));
		if (!B) continue;
		if (USunsetPersonAnim* Anim = PersonAnim(B)) if (F.Move[0] == 'S') Anim->EyeUp = 34.f;          // (Sit_Wait, Sit_Type: their eyes are lower)
		SunsetPeople::EmptyHands(B, F.bStaff);
		Folk[i] = B;
		FolkCame[i] = true;
		++In;
		++New;
	}
	if (New > 0 || Before == 0) UE_LOG(LogTemp, Log, TEXT("Sunset City interiors: %d of %d people in %s (%d looks to choose from)"), In, Here.NumFolk, *SunsetRooms::Str(Here.Name), LooksKnown());
}

// The soft light on the people in the room, kept by the camera's shoulder: on a moment after you are in, as strong as the room's own light asks.
void ASunsetCityDirector::LightFolk(float Real)
{
	if (!IsValid(FolkLight) || BuiltRoom < 0) return;
	const float Much = FMath::Clamp(CVarScFaceLight.GetValueOnGameThread(), 0.f, 4.f);
	const FRotator Want(-24.f, float(CamRot.Yaw) + 36.f, 0.f);          // (it shines the way the camera looks: from its left shoulder, a little down)
	FolkLight->SetWorldRotation(FolkLit <= 0.f ? Want : FMath::RInterpTo(FolkLight->GetComponentRotation(), Want, Real, 4.f));
	FolkLit = FMath::Min(1.f, FolkLit + Real / 0.8f);
	// (a mid grey at the room's exposure is 280 lux at EV 7: a share of that)
	FolkLight->SetIntensity(Much * FolkLit * 0.4f * 280.f * FMath::Pow(2.f, SunsetInteriorData::Rooms[BuiltRoom].EV - 7.f));
	FolkLight->SetVisibility(Much > 0.f);
}

// They look at you now and then as you come near (someone who works there, as long as you are there, with a smile), and put their hands up when a
// gun is pointed, whoever at: the one behind the counter as well. The hands stay up while the place is being robbed, and for some seconds after the
// gun has gone down.
void ASunsetCityDirector::UpdateFolk(float Real)
{
	LightFolk(Real);
	const bool bLate = FolkWaited < SunsetRooms::WaitsFor && FolkWaited + Real >= SunsetRooms::WaitsFor;          // (waited long enough for whoever is on their way)
	FolkWaited += Real;
	if (BuiltRoom >= 0 && (FolkLooks != LooksKnown() || bLate))
	{
		// (someone new is known: whoever is still missing here)
		if (SunsetRooms::HasClerk(SunsetInteriorData::Rooms[BuiltRoom])) SpawnClerk();
		SpawnFolk();
	}
	const bool bRobbery = HoldUp >= 0.f || Robbing >= 0 || bRobbedHere;
	FolkScare = bRobbery || (Weapon != 0 && bAiming) ? 6.f : FMath::Max(0.f, FolkScare - Real);
	const bool bScared = FolkScare > 0.f;
	auto Look = [&](USunsetPersonAnim* Anim, bool bAtYou, bool bStaff)
	{
		Anim->bLooks = bAtYou || bScared;
		Anim->LooksAt = PlayerEye;
		Anim->Mood = bStaff && bAtYou && !bScared ? SunsetFace::Pleased : SunsetFace::AsIs;
		// (each a moment after the last, not all at once)
		if (bScared != Anim->bHandsUp && (!bScared || FMath::FRand() < Real * 3.5f)) Anim->bHandsUp = bScared;
	};
	if (USunsetPersonAnim* Anim = IsValid(Clerk) ? PersonAnim(Clerk) : nullptr)
	{
		Look(Anim, FVector::Dist2D(Clerk->GetActorLocation(), PlayerLoc) < 420.0, true);
		if (bRobbery) Anim->bHandsUp = true;
	}
	const SunsetInteriorData::FRoom* Here = BuiltRoom >= 0 ? &SunsetInteriorData::Rooms[BuiltRoom] : nullptr;
	for (int32 i = 0; i < Folk.Num(); ++i)
	{
		ACharacter* C = Folk[i];
		USunsetPersonAnim* Anim = IsValid(C) ? PersonAnim(C) : nullptr;
		if (!Anim || !FolkGlance.IsValidIndex(i)) continue;
		float& Glance = FolkGlance[i];
		const bool bNear = FVector::Dist2D(C->GetActorLocation(), PlayerLoc) < 380.0;
		if (Glance > 0.f) { Glance -= Real; if (Glance <= 0.f) Glance = FMath::FRandRange(-9.f, -4.f); }
		else if (bNear) { Glance += Real; if (Glance >= 0.f) Glance = FMath::FRandRange(1.6f, 3.6f); }
		Look(Anim, bNear && Glance > 0.f, Here && i < Here->NumFolk && Here->Folk[i].bStaff);
	}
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
	if (SunsetRooms::Is(S.Kind, "till")) return Weapon == 0 ? K + TEXT("a hot meal, ") + SunsetRooms::Cash(SunsetRooms::MealPrice) : K + TEXT("hold up the till");
	if (SunsetRooms::Is(S.Kind, "case") || SunsetRooms::Is(S.Kind, "loot") || SunsetRooms::Is(S.Kind, "safe"))
	{
		if (IsTaken(TakeOf(Spot))) return TEXT("Nothing left here");
		return K + (SunsetRooms::Is(S.Kind, "case") ? TEXT("smash the case") : SunsetRooms::Is(S.Kind, "safe") ? TEXT("crack the safe") : TEXT("take what is worth taking"));
	}
	if (SunsetRooms::Is(S.Kind, "teller")) return Weapon == 0 ? K + TEXT("talk to the teller") : K + TEXT("hold up the bank");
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
	if (SunsetRooms::Is(S.Kind, "exit")) { StartDoor(PC, InRoom, SunsetRooms::FadeOut); return; }
	if (SunsetRooms::Is(S.Kind, "case") || SunsetRooms::Is(S.Kind, "loot") || SunsetRooms::Is(S.Kind, "safe")) { StartRobbing(PC, Spot); return; }
	const bool bTill = SunsetRooms::Is(S.Kind, "till");
	if (bTill && Weapon == 0)
	{
		if (Wanted > 0) { Note(TEXT("They will not serve you while the police are after you.")); return; }
		if (Money < SunsetRooms::MealPrice) { Note(TEXT("You have not got the money for a meal.")); return; }
		if (Health >= 99.f) { Note(TEXT("You could not eat another thing.")); return; }
		AddMoney(-SunsetRooms::MealPrice);
		const float Before = Health;
		Health = FMath::Min(100.f, Health + 50.f);
		Note(FString::Printf(TEXT("Eggs, hash browns and a coffee: +%d health"), FMath::RoundToInt(Health - Before)));
		return;
	}
	if (bTill || SunsetRooms::Is(S.Kind, "counter"))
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
		bBankJob = false;
		Say(TEXT("HOLD-UP"), TEXT("Keep the gun on the clerk until the money is in the bag"));
		return;
	}
	if (SunsetRooms::Is(S.Kind, "teller"))
	{
		if (Weapon == 0)
		{
			Note(TEXT("\"Good afternoon. Do you have an account with us?\"  (With a gun out here: hold up the bank.)"));
			return;
		}
		// a bank job: longer than a shop's till, far more money, and the alarm brings more police (once every ten minutes, each bank)
		const FIntPoint Cell(FMath::FloorToInt(float(DoorAt.X) / 4000.f), FMath::FloorToInt(float(DoorAt.Y) / 4000.f));
		if (const double* T = HeldUp.Find(Cell))
		{
			if (Now - *T < 600.0) { Note(TEXT("The vault was emptied a few minutes ago: there is nothing left. Try another bank.")); return; }
		}
		HeldUp.Add(Cell, Now);
		HoldUp = 0.f;
		HoldUpAt = PlayerLoc;
		bBankJob = true;
		Say(TEXT("BANK JOB"), TEXT("Keep the gun on the teller until the vault's money is in the bag"));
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
	if (SunsetRooms::Is(S.Kind, "bed")) { StartDoor(PC, InRoom, SunsetRooms::FadeSleep); return; }
	if (SunsetRooms::Is(S.Kind, "park"))
	{
		if (IsValid(KeptCar)) StartDoor(PC, InRoom, SunsetRooms::FadeCar);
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
	if (StoredCar.IsEmpty() || BuiltRoom < 0 || IsValid(KeptCar)) return;
	const SunsetInteriorData::FSpot* S = SunsetRooms::FindSpot(SunsetInteriorData::Rooms[BuiltRoom], "park");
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

// The menus at a door: an apartment or a garage for sale, a gym's membership, and what a building is (MenuKind 3, 4, 5 and 6;
// SunsetCityStreet.cpp shows them).
void ASunsetCityDirector::BuildInteriorMenu()
{
	auto Add = [this](const FString& Item, const FString& Price, bool bDim)
	{
		Hud.MenuItems.Add(Item);
		Hud.MenuPrices.Add(Price);
		Hud.MenuDim.Add(bDim);
	};
	if (MenuKind == 6)
	{
		Hud.MenuTitle = TEXT("WHAT IS THIS PLACE?");
		for (int32 i = 0; i < SunsetRooms::NumPlaces; ++i)
		{
			const int32 Place = SunsetPlaces::ChoiceAt(PendingGuess, i);
			const int32 Room = SunsetRooms::RoomOf(Place);
			const bool bReady = Room >= 0 && RoomReady.IsValidIndex(Room) && RoomReady[Room];
			FString Label, Cost;
			switch (Place)
			{
			case SunsetRooms::Shop: Label = TEXT("A corner shop"); Cost = TEXT("walk in"); break;
			case SunsetRooms::Bank: Label = TEXT("A bank"); Cost = TEXT("walk in"); break;
			case SunsetRooms::Liquor: Label = TEXT("A liquor store"); Cost = TEXT("walk in"); break;
			case SunsetRooms::Diner: Label = TEXT("A diner"); Cost = TEXT("walk in"); break;
			case SunsetRooms::Jeweller: Label = TEXT("A jeweller's"); Cost = TEXT("walk in"); break;
			case SunsetRooms::Office: Label = TEXT("An office"); Cost = TEXT("walk in"); break;
			case SunsetRooms::House: Label = TEXT("Someone's house"); Cost = TEXT("break in"); break;
			case SunsetRooms::Home: Label = TEXT("Apartments"); Cost = TEXT("for sale, ") + SunsetRooms::Cash(SunsetRooms::HomePrice); break;
			case SunsetRooms::Garage: Label = TEXT("A garage"); Cost = TEXT("for sale, ") + SunsetRooms::Cash(SunsetRooms::GaragePrice); break;
			default: Label = TEXT("A boxing gym"); Cost = bGym ? FString(TEXT("member")) : TEXT("membership ") + SunsetRooms::Cash(SunsetRooms::GymPrice); break;
			}
			Add(Label + (i == 0 ? TEXT("  (a guess)") : TEXT("")), Cost, !bReady);
		}
		Add(TEXT("Leave"), FString(), false);
		Hud.MenuFoot = TEXT("Pick what the building looks like: it stays that. E or Enter: go in");
		return;
	}
	const int64 Price = MenuKind == 3 ? SunsetRooms::HomePrice : MenuKind == 4 ? SunsetRooms::GaragePrice : SunsetRooms::GymPrice;
	FString Foot = FString::Printf(TEXT("You have %s"), *SunsetRooms::Cash(Money));
	if (MenuKind == 3)
	{
		Hud.MenuTitle = TEXT("APARTMENT FOR SALE");
		Add(TEXT("Buy it: a home. Sleep there to save the game; after the cells or the hospital you are let out at its door"), SunsetRooms::Cash(Price), Money < Price);
		Add(TEXT("It is not apartments: say what this place is"), FString(), false);
		if (bOwnHome) Foot += TEXT(".  It takes the place of the home you have");
	}
	else if (MenuKind == 4)
	{
		Hud.MenuTitle = TEXT("GARAGE FOR SALE");
		Add(TEXT("Buy it: get out of a car by its door and go in, and the car is kept there"), SunsetRooms::Cash(Price), Money < Price);
		Add(TEXT("It is not a garage: say what this place is"), FString(), false);
		if (bOwnGarage) Foot += TEXT(".  It takes the place of the garage you have");
	}
	else
	{
		Hud.MenuTitle = TEXT("BOXING GYM");
		Add(TEXT("Membership, for every gym: train on the bags and the weights for harder punches and kicks"), SunsetRooms::Cash(Price), Money < Price);
		Add(TEXT("It is not a gym: say what this place is"), FString(), false);
	}
	Add(TEXT("Leave"), FString(), false);
	Hud.MenuFoot = Foot;
}

void ASunsetCityDirector::InteriorMenuChoose(int32 Index)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (MenuKind == 6)
	{
		// what the building is, kept: then in, or its menu
		const int32 Place = SunsetPlaces::ChoiceAt(PendingGuess, Index);
		if (Place < 0) return;
		if (PendingDoor >= 0) ChangeDoor(PendingDoor, Place);
		else PlaceChosen.Add(PendingCell, Place);
		SaveInteriors();
		CloseMenu(PC);
		GoToPlace(PC, Place);
		return;
	}
	if (Index == 1)
	{
		// not what it was taken for: say what it is
		PendingGuess = MenuKind == 3 ? SunsetRooms::Home : MenuKind == 4 ? SunsetRooms::Garage : SunsetRooms::Gym;
		OpenMenu(PC, 6);
		return;
	}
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
	if (PendingDoor < 0) PlaceChosen.Add(PendingCell, Kind == 3 ? SunsetRooms::Home : Kind == 4 ? SunsetRooms::Garage : SunsetRooms::Gym);
	SaveInteriors();
	StartDoor(PC, PendingRoom, SunsetRooms::FadeIn);
}
