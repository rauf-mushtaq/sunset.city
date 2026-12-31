// Doors on the city's buildings, and walking through them.
//
//   City Sample's buildings are shells with no doors that open. As you go about on foot or by car, the walls round you are looked over a few rays at
//   a time, and wherever there is a flat enough stretch at street level a front is put on it: a shop's window and awning, a bank's columns, a
//   diner, a jeweller's, an office, an apartment house's steps, a house's porch... (unreal/tools/interiors/rooms2.mjs makes them, imported with the
//   rooms). What each one is comes from what the building's own parts are called, when they say; else from a mix that makes sense along a street
//   (SunsetCityDoorPath.h). A bank's front has a bank behind it. They are kept in Saved\SunsetCityDoors.txt, so a street stays as it is. E at a
//   wall with no front puts a door there, so any building can be gone into.
//
//   Going in: the room is built out of sight under the street while you walk up to its door. E, and you step up to the door, push it, it swings
//   open, and you and the camera walk through: no fade. Behind the leaf stands a pane showing the room beyond as the camera would see it from there
//   (a scene capture, from the camera's twin in the room's own door space), so the doorway looks through into the room; you go over to the room as
//   you step through it, and the camera follows half a second later. Coming out is the same the other way round.
//   sc.DoorView 0 turns the pane's live picture off (a plain glow stands in): lighter on the graphics card. Without the fronts (rooms set up by an
//   older version) the screen fades instead, as before.
#include "SunsetCityDirector.h"
#include "SunsetCityDoorPath.h"
#include "SunsetCityGraphics.h"
#include "SunsetCityRooms.h"
#include "SunsetCitySynth.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/OverlapResult.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ShowFlags.h"

static TAutoConsoleVariable<int32> CVarScDoorView(TEXT("sc.DoorView"), 1,
	TEXT("1: an opening door shows the room (or the street) beyond it, drawn live. 0: a plain glow stands in, which is lighter on the graphics card."));
static TAutoConsoleVariable<int32> CVarScStreet(TEXT("sc.Street"), 12,
	TEXT("The street outside in a room's windows: how many frames its picture is taken over as you walk up (1: one, without the light that bounces about; 0: plain daylight instead)."));
static TAutoConsoleVariable<float> CVarScStreetGain(TEXT("sc.StreetGain"), 0.6f, TEXT("How bright the street is by day through a room's windows, against what is white in the room (1)."));
static TAutoConsoleVariable<int32> CVarScFronts(TEXT("sc.Fronts"), 32, TEXT("How many shop fronts and doors are up at once round you (0: none)."));

namespace SunsetDoors
{
	const int32 NumFronts = UE_ARRAY_COUNT(SunsetInteriorData::Fronts);
	const float LookEvery = 0.1f, LookReach = 4500.f;          // (seconds; how far off a wall is looked at)
	const float Apart = 1450.f;                                // (between two doors)
	const float ShowWithin = 7500.f, HideBeyond = 9500.f;
	const float NearEnough = 300.f;                            // (how far from a door E works)

	int32 FrontOf(const char* Kind)
	{
		for (int32 i = 0; i < NumFronts; ++i) if (SunsetRooms::Is(SunsetInteriorData::Fronts[i].Kind, Kind)) return i;
		return -1;
	}

	// One of a front's (or a room's) pieces by its end: "_leaf_X".
	const char* PieceOf(const SunsetInteriorData::FRoom& R, const TCHAR* End)
	{
		for (int32 i = 0; i < R.NumPieces; ++i) if (SunsetRooms::Str(R.Pieces[i]).EndsWith(End)) return R.Pieces[i];
		return nullptr;
	}

	FString BookFile() { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCityDoors.txt")); }

	FCollisionObjectQueryParams Solid()
	{
		FCollisionObjectQueryParams O;
		O.AddObjectTypesToQuery(ECC_WorldStatic);
		O.AddObjectTypesToQuery(ECC_WorldDynamic);
		return O;
	}

	bool IsCarOrPerson(const AActor* A)
	{
		return A && (Cast<APawn>(A) || A->FindComponentByClass<UChaosVehicleMovementComponent>());
	}

	// Traffic, parked cars and everyone on foot: people, cars near by, and what City Sample draws of the thousands farther off (Mass).
	bool GoesAbout(const UClass* C)
	{
		if (!C) return false;
		if (C->IsChildOf(APawn::StaticClass())) return true;
		for (const UClass* K = C; K && K != AActor::StaticClass(); K = K->GetSuperClass())
		{
			const FString Name = K->GetName();
			for (const TCHAR* Word : { TEXT("MassVisual"), TEXT("Traffic"), TEXT("_veh"), TEXT("Vehicle"), TEXT("Crowd") }) if (Name.Contains(Word)) return true;
		}
		return false;
	}

	void ShowFlag(FEngineShowFlags& Flags, const TCHAR* Name, bool bOn)
	{
		const int32 At = FEngineShowFlags::FindIndexByName(Name);
		if (At != INDEX_NONE) Flags.SetSingleFlag(uint32(At), bOn);
	}
}

// ------------------------------------------------------------------------------------------------------------------------ the doors there are

// Which fronts came in, and the doors found in this city before.
void ASunsetCityDirector::LoadDoors()
{
	FrontReady.Reset();
	Doors.Reset();
	int32 Ready = 0;
	for (int32 i = 0; i < SunsetDoors::NumFronts; ++i)
	{
		const SunsetInteriorData::FRoom& F = SunsetInteriorData::Fronts[i];
		const char* Leaf = SunsetDoors::PieceOf(F, TEXT("_leaf_X"));
		const char* Face = SunsetDoors::PieceOf(F, TEXT("_front_X"));
		const bool bOk = Leaf && Face && InteriorPaths.Contains(SunsetRooms::Str(Leaf)) && InteriorPaths.Contains(SunsetRooms::Str(Face));
		FrontReady.Add(bOk);
		if (bOk) ++Ready;
	}
	const int32 Narrow = SunsetDoors::FrontOf("narrow");
	bFronts = bInteriors && Narrow >= 0 && FrontReady[Narrow];
	ViewPaint = nullptr;
	if (const FString* Path = InteriorPaths.Find(TEXT("SCX_portal_X"))) ViewPaint = LoadObject<UMaterialInterface>(nullptr, **Path);
	StreetPaint = nullptr;
	if (const FString* Path = InteriorPaths.Find(TEXT("SCX_view_X"))) StreetPaint = LoadObject<UMaterialInterface>(nullptr, **Path);
	if (!bFronts)
	{
		if (bInteriors) UE_LOG(LogTemp, Warning, TEXT("Sunset City doors: %d of %d fronts came in, so buildings have no doors of their own (the screen fades instead)"), Ready, SunsetDoors::NumFronts);
		return;
	}

	TArray<FString> Lines;
	FFileHelper::LoadFileToStringArray(Lines, *SunsetDoors::BookFile());
	const FString Here = GetWorld() ? GetWorld()->GetMapName() : FString();
	for (const FString& Line : Lines)
	{
		TArray<FString> P;
		Line.ParseIntoArray(P, TEXT("|"), true);
		if (P.Num() < 7 || P[0] != Here) continue;
		FSunsetFront D;
		D.At = FVector(FCString::Atod(*P[1]), FCString::Atod(*P[2]), FCString::Atod(*P[3]));
		D.Yaw = FCString::Atof(*P[4]);
		D.Front = SunsetDoors::FrontOf(TCHAR_TO_ANSI(*P[5]));
		D.Place = -1;
		for (int32 k = 0; k < SunsetRooms::NumPlaces; ++k) if (P[6] == SunsetRooms::Str(SunsetRooms::KindOf(k))) D.Place = k;
		D.Seed = SunsetDoorPath::SeedOf(D.At.X, D.At.Y);
		if (D.Place < 0 || !FrontReady.IsValidIndex(D.Front) || !FrontReady[D.Front]) continue;
		// (found before a door had to have a whole wall behind it: looked for again, but for your own)
		if (P.Num() == 7 && !(bOwnHome && FVector::Dist2D(HomeDoor, D.StandAt()) < 450.0) && !(bOwnGarage && FVector::Dist2D(GarageDoor, D.StandAt()) < 450.0)) continue;
		Doors.Add(D);
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City doors: %d of %d fronts ready, %d doors known in %s, the view through a door %s"), Ready, SunsetDoors::NumFronts, Doors.Num(), *Here,
		ViewPaint ? TEXT("drawn live") : TEXT("a plain glow (its material is not there)"));
}

void ASunsetCityDirector::SaveDoors() const
{
	if (InArea >= 0) return;          // (a town's doors are its own, always there: SunsetCityAreas.cpp)
	const FString Here = GetWorld() ? GetWorld()->GetMapName() : FString();
	TArray<FString> Old, New;
	FFileHelper::LoadFileToStringArray(Old, *SunsetDoors::BookFile());
	for (const FString& Line : Old) if (!Line.IsEmpty() && !Line.StartsWith(Here + TEXT("|"))) New.Add(Line);          // (another city's)
	for (const FSunsetFront& D : Doors)
		New.Add(FString::Printf(TEXT("%s|%.0f|%.0f|%.1f|%.2f|%s|%s|2"), *Here, D.At.X, D.At.Y, D.At.Z, D.Yaw,
			*SunsetRooms::Str(SunsetInteriorData::Fronts[D.Front].Kind), *SunsetRooms::Str(SunsetRooms::KindOf(D.Place))));
	FFileHelper::SaveStringArrayToFile(New, *SunsetDoors::BookFile());
}

// Yours: the home or the garage you bought.
bool ASunsetCityDirector::DoorIsMine(int32 Door) const
{
	if (!Doors.IsValidIndex(Door)) return false;
	const FSunsetFront& D = Doors[Door];
	if (D.Place == SunsetRooms::Home) return bOwnHome && FVector::Dist2D(HomeDoor, D.StandAt()) < 450.0;
	if (D.Place == SunsetRooms::Garage) return bOwnGarage && FVector::Dist2D(GarageDoor, D.StandAt()) < 450.0;
	return false;
}

// Whether a front this wide fits on a wall, about here: flat enough, going on up above it, level ground in front with room to stand. Where it
// goes (on what sticks out most, so nothing comes through it), and which way is in. bForce: only what a door itself needs.
bool ASunsetCityDirector::FitDoor(const FVector& Wall, const FVector& Normal, float Width, bool bForce, FVector& OutAt, float& OutYaw) const
{
	UWorld* W = GetWorld();
	FVector Out(Normal.X, Normal.Y, 0.0);
	if (!W || !Out.Normalize()) return false;
	const FRotator Into = (-Out).Rotation();
	const FVector Side = FRotationMatrix(Into).GetUnitAxis(EAxis::Y);
	const FCollisionObjectQueryParams Solid = SunsetDoors::Solid();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetFitDoor), false, this);
	if (PlayerPawn.Get()) Q.AddIgnoredActor(PlayerPawn.Get());
	if (IsValid(RoomActor)) Q.AddIgnoredActor(RoomActor.Get());

	// the ground in front
	auto Ground = [&](float Along, float Off, FHitResult& H)
	{
		const FVector From = Wall + Side * Along + Out * Off + FVector(0, 0, 60);
		return W->LineTraceSingleByObjectType(H, From, From - FVector(0, 0, 480), Solid, Q) && !SunsetDoors::IsCarOrPerson(H.GetActor()) && H.ImpactNormal.Z > 0.94f;
	};
	FHitResult G;
	if (!Ground(0.f, 90.f, G)) return false;
	const double Floor = G.ImpactPoint.Z;
	const float Level = bForce ? 26.f : 13.f;
	for (const float Off : { 60.f, 170.f }) for (const float Along : { -0.42f * Width, 0.42f * Width })
	{
		FHitResult H;
		if (!Ground(bForce ? FMath::Clamp(Along, -45.f, 45.f) : Along, Off, H) || FMath::Abs(H.ImpactPoint.Z - Floor) > Level) return false;
	}

	// the wall: how far each part of it stands out from where it was hit
	const FVector Foot(Wall.X, Wall.Y, Floor);
	float Most = -1000.f, Least = 1000.f;
	int32 Rays = 0, Missed = 0;
	const float Half = bForce ? 44.f : Width * 0.5f - 6.f;
	const int32 Across = FMath::Max(3, FMath::CeilToInt(2.f * Half / 62.f) + 1);
	for (const float Up : { 45.f, 125.f, 205.f, 300.f })
	{
		if (bForce && Up > 250.f) continue;
		for (int32 i = 0; i < Across; ++i)
		{
			const float Along = -Half + 2.f * Half * float(i) / float(Across - 1);
			const FVector From = Foot + Side * Along + Out * 150.0 + FVector(0, 0, Up);
			FHitResult H;
			++Rays;
			if (!W->LineTraceSingleByObjectType(H, From, From - Out * 230.0, Solid, Q)) { ++Missed; continue; }
			if (H.bStartPenetrating || SunsetDoors::IsCarOrPerson(H.GetActor())) return false;
			const float Stands = float(FVector::DotProduct(H.ImpactPoint - Foot, Out));
			Most = FMath::Max(Most, Stands);
			Least = FMath::Min(Least, Stands);
		}
	}
	if (Rays - Missed < 3) return false;
	if (bForce) { if (Most > 110.f) return false; }
	else if (Missed > 0 || Most - Least > 46.f || Most > 60.f) return false;

	// a building goes straight on up (a kiosk, a bus, a hoarding or a flower bed with trees in it does not)
	if (!bForce)
	{
		int32 High = 0;
		for (const float Up : { 440.f, 640.f }) for (const float Along : { -0.3f * Width, 0.3f * Width })
		{
			FHitResult H;
			const FVector From = Foot + Side * Along + Out * 320.0 + FVector(0, 0, Up);
			if (W->LineTraceSingleByObjectType(H, From, From - Out * 620.0, Solid, Q) && FMath::Abs(FVector::DotProduct(H.ImpactPoint - Foot, Out) - Most) < 130.0) ++High;
		}
		if (High < 3) return false;
	}

	// room to stand at the door
	const FVector At = Foot + Out * Most;
	if (W->OverlapAnyTestByObjectType(At + Out * 105.0 + FVector(0, 0, 112), Into.Quaternion(), Solid, FCollisionShape::MakeBox(FVector(48.0, 42.0, 78.0)), Q)) return false;
	OutAt = At;
	OutYaw = float(Into.Yaw);
	return true;
}

// A door on a wall that was hit, if one fits: what the building is from its parts' names, else what makes sense beside the doors already there.
// bForce: E at a wall without one, so a plain door will do. The door's number, or -1.
int32 ASunsetCityDirector::MakeDoor(const FHitResult& Wall, bool bForce)
{
	if (!bFronts) return -1;
	const FVector At = Wall.ImpactPoint;
	std::vector<SunsetDoorPath::FNear> Others;
	for (int32 i = 0; i < Doors.Num(); ++i)
	{
		const FSunsetFront& Known = Doors[i];
		const double Away = FVector::Dist2D(Known.At, At);
		const double Keep = bForce ? 0.5 * SunsetInteriorData::Fronts[Known.Front].SizeY + 95.0 : double(SunsetDoors::Apart);
		if (FMath::Abs(Known.At.Z - At.Z) < 700.0 && Away < Keep) return bForce && IsValid(Known.Actor) ? i : -1;
		if (Away < 25000.0) Others.push_back({ Known.Place, float(Away) });
	}

	// how wide a front there is room for
	const int32 Narrow = SunsetDoors::FrontOf("narrow");
	FVector Spot = FVector::ZeroVector;
	float SpotYaw = 0.f, Room = 0.f;
	for (const float Width : { 580.f, 500.f, 300.f, 260.f, 156.f })
	{
		if (!FitDoor(At, Wall.ImpactNormal, Width, false, Spot, SpotYaw)) continue;
		Room = Width;
		break;
	}
	if (Room <= 0.f && (!bForce || !FitDoor(At, Wall.ImpactNormal, 156.f, true, Spot, SpotYaw))) return -1;

	auto Ready = [this](int32 Place) { const int32 R = SunsetRooms::RoomOf(Place); return R >= 0 && RoomReady.IsValidIndex(R) && RoomReady[R]; };
	auto FrontFor = [&](int32 Place)
	{
		// (a clapboard house front belongs in the small towns: in the city people live behind plain doors)
		const int32 F = Place == SunsetRooms::House && InArea < 0 ? Narrow : SunsetDoors::FrontOf(SunsetRooms::KindOf(Place));
		return F >= 0 && FrontReady[F] && SunsetInteriorData::Fronts[F].SizeY <= Room + 1.f ? F : Narrow;
	};
	FSunsetFront D;
	D.At = Spot;
	D.Yaw = SpotYaw;
	D.Seed = SunsetDoorPath::SeedOf(Spot.X, Spot.Y);
	D.Place = -1;
	const FIntPoint Cell = SunsetRooms::CellOf(At);
	if (bOwnHome && FVector::Dist2D(HomeDoor, D.StandAt()) < 450.0) D.Place = SunsetRooms::Home;
	else if (bOwnGarage && FVector::Dist2D(GarageDoor, D.StandAt()) < 450.0) D.Place = SunsetRooms::Garage;
	else if (const int32* Said = PlaceChosen.Find(Cell))
	{
		// (what you said this stretch of street is, in an older version: its first door is that)
		bool bTaken = false;
		for (const FSunsetFront& O : Doors) bTaken = bTaken || (SunsetRooms::CellOf(O.At) == Cell && O.Place == *Said);
		if (!bTaken) D.Place = *Said;
	}
	if (D.Place < 0)
	{
		const int32 Seen = PlaceByLooks(Cell, Wall);
		bool bTwice = false;
		for (const SunsetDoorPath::FNear& N : Others) bTwice = bTwice || (N.Place == Seen && N.Away < 5000.f);          // (one bank to a building)
		if (Seen >= 0 && !bTwice) D.Place = Seen;
	}
	if (D.Place < 0 || !Ready(D.Place))
	{
		// what fits here: a place whose own front does, or, on a narrow bit of wall, one that a plain door will do for
		uint32 Can = 0, Plain = 0;
		for (int32 k = 0; k < SunsetRooms::NumPlaces; ++k)
		{
			if (!Ready(k)) continue;
			if (FrontFor(k) != Narrow) Can |= 1u << k;
			else if (k != SunsetRooms::Bank && k != SunsetRooms::Garage && k != SunsetRooms::Jeweller) Plain |= 1u << k;
		}
		D.Place = SunsetDoorPath::PickPlace(D.Seed, Others, Can ? Can : Plain, !Can);
	}
	if (D.Place < 0) return -1;
	D.Front = FrontFor(D.Place);
	const int32 Index = Doors.Add(D);
	bDoorsChanged = true;
	return Index;
}

// Round you, in the street: a few looks at the walls each time, and the fronts near you put up (one at a time), those far off taken down.
void ASunsetCityDirector::UpdateDoors(float Real)
{
	if (!bFronts || !PlayerPawn.Get() || InRoom >= 0 || DoorPhase != 0) return;
	DoorsIn -= Real;
	if (DoorsIn > 0.f) return;
	DoorsIn = SunsetDoors::LookEvery;
	DoorsAge += SunsetDoors::LookEvery;
	UWorld* W = GetWorld();
	const int32 Most = FMath::Clamp(CVarScFronts.GetValueOnGameThread(), 0, 80);

	if (Most > 0 && InArea < 0 && PlayerVel.Size2D() < 1800.0 && Doors.Num() < 4000)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetFindDoor), false, this);
		Q.AddIgnoredActor(PlayerPawn.Get());
		const double Eye = (bHaveGround ? PlayerGround.Z : PlayerLoc.Z - 90.0) + 130.0;
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector From(PlayerLoc.X, PlayerLoc.Y, Eye);
			const FVector Way = FRotator(0.0, 137.508 * double(++DoorLooks), 0.0).Vector();
			FHitResult H;
			if (!W->LineTraceSingleByObjectType(H, From, From + Way * SunsetDoors::LookReach, SunsetDoors::Solid(), Q)) continue;
			FString Not;
			if (H.Distance < 250.f || FMath::Abs(FVector::DotProduct(H.ImpactNormal, Way)) < 0.25 || !SunsetRooms::WallLike(H, true, Not)) continue;
			if (MakeDoor(H, false) >= 0) break;          // (one new door at a time)
		}
	}

	// up and down
	int32 Up = 0, Nearest = -1, Farthest = -1;
	double NearD = 1.0e12, FarD = -1.0;
	for (int32 i = 0; i < Doors.Num(); ++i)
	{
		FSunsetFront& D = Doors[i];
		const double Away = FVector::Dist(D.At, PlayerLoc);
		if (IsValid(D.Actor))
		{
			if (Away > SunsetDoors::HideBeyond && i != BuiltFor) { TakeDownFront(i); continue; }
			++Up;
			if (Away > FarD && i != BuiltFor) { FarD = Away; Farthest = i; }
		}
		else if (Away < SunsetDoors::ShowWithin && Away < NearD) { NearD = Away; Nearest = i; }
	}
	if (Nearest >= 0 && (Up < Most || NearD + 800.0 < FarD) && DoorsAge > 3.f)
	{
		if (Up >= Most && Farthest >= 0) TakeDownFront(Farthest);
		if (Most > 0) PutUpFront(Nearest);
	}
	if (bDoorsChanged && DoorsAge - DoorsSaved > 10.f) { bDoorsChanged = false; DoorsSaved = DoorsAge; SaveDoors(); }
}

void ASunsetCityDirector::TakeDownFront(int32 Door)
{
	if (!Doors.IsValidIndex(Door)) return;
	FSunsetFront& D = Doors[Door];
	if (IsValid(D.Actor)) D.Actor->Destroy();
	D.Actor = nullptr;
	D.Leaf = nullptr;
	D.Block = nullptr;
}

// A front on its wall: its pieces, what is in its windows, what glows, its sign, and what you cannot walk through.
void ASunsetCityDirector::PutUpFront(int32 Door)
{
	if (!Doors.IsValidIndex(Door)) return;
	TakeDownFront(Door);
	FSunsetFront& D = Doors[Door];
	const SunsetInteriorData::FRoom& F = SunsetInteriorData::Fronts[D.Front];
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags |= RF_Transient;
	AActor* A = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), D.Frame(), SP);
	if (!A) return;
	D.Actor = A;
	USceneComponent* Root = NewObject<USceneComponent>(A, TEXT("Front"));
	Root->SetMobility(EComponentMobility::Movable);
	Root->SetWorldTransform(D.Frame());
	A->SetRootComponent(Root);
	Root->RegisterComponent();
	auto Put = [Root](USceneComponent* C)
	{
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(Root);
		C->RegisterComponent();
	};
	auto Plainly = [](UPrimitiveComponent* C, float Cull)
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetCullDistance(Cull);
	};

	TArray<UStaticMeshComponent*> Parts;
	for (int32 i = 0; i < F.NumPieces; ++i)
	{
		UStaticMesh* M = RoomMesh(F.Pieces[i]);
		if (!M) continue;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetStaticMesh(M);
		Plainly(C, SunsetDoors::HideBeyond);
		Put(C);
		Parts.Add(C);
		if (SunsetRooms::Str(F.Pieces[i]).EndsWith(TEXT("_leaf_X"))) D.Leaf = C;
	}
	TMap<FString, UInstancedStaticMeshComponent*> Sets;
	for (int32 i = 0; i < F.NumProps; ++i)
	{
		const SunsetInteriorData::FProp& P = F.Props[i];
		UStaticMesh* M = RoomMesh(P.Model);
		if (!M) continue;
		UInstancedStaticMeshComponent*& I = Sets.FindOrAdd(SunsetRooms::Str(P.Model));
		if (!I)
		{
			I = NewObject<UInstancedStaticMeshComponent>(A);
			I->SetStaticMesh(M);
			I->SetCastShadow(false);
			Plainly(I, 4000.f);
			Parts.Add(I);
		}
		I->AddInstance(FTransform(FRotator(0.f, P.Yaw, 0.f), FVector(P.X, P.Y, P.Z), FVector(P.SX, P.SY, P.SZ)));
	}
	for (const TPair<FString, UInstancedStaticMeshComponent*>& Set : Sets) Put(Set.Value);
	PaintPlain(Parts, F.Name);

	for (int32 i = 0; i < F.NumGlows; ++i)
	{
		const SunsetInteriorData::FGlow& G = F.Glows[i];
		const FVector Lo(G.X0, G.Y0, G.Z0), Hi(G.X1, G.Y1, G.Z1);
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetStaticMesh(Cube);
		C->SetRelativeLocation((Lo + Hi) * 0.5);
		C->SetRelativeScale3D((Hi - Lo).ComponentMax(FVector(0.3)) / 100.0);
		C->SetMaterial(0, SunsetRooms::Tint(Glow, C, FLinearColor(G.R * G.Nits, G.G * G.Nits, G.B * G.Nits, 1.f)));
		C->SetCastShadow(false);
		Plainly(C, 7000.f);
		Put(C);
	}
	for (int32 i = 0; i < F.NumBlocks; ++i)
	{
		const SunsetInteriorData::FBlock& B = F.Blocks[i];
		const FVector Lo(B.X0, B.Y0, B.Z0), Hi(B.X1, B.Y1, B.Z1);
		UBoxComponent* C = NewObject<UBoxComponent>(A);
		C->SetBoxExtent(((Hi - Lo) * 0.5).ComponentMax(FVector(1.0)), false);
		C->SetRelativeLocation((Lo + Hi) * 0.5);
		C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		C->SetCanEverAffectNavigation(false);
		C->SetHiddenInGame(true);
		Put(C);
		if (B.Z0 < 100.f && B.Y0 > -60.f && B.Y1 < 60.f) D.Block = C;          // (across the doorway: out of the way while you walk through)
	}

	// the sign: the place's name
	const SunsetInteriorData::FSpot* S = SunsetRooms::FindSpot(F, "sign");
	const FString Name = SunsetRooms::Str(SunsetDoorPath::NameOf(D.Place, D.Seed));
	if (S && !Name.IsEmpty())
	{
		UTextRenderComponent* T = NewObject<UTextRenderComponent>(A);
		T->SetText(FText::FromString(Name));
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		const float Fits = (F.SizeY - 40.f) / (0.62f * float(FMath::Max(1, Name.Len())));          // (as tall as the board, and no wider than it)
		T->SetWorldSize(FMath::Min(S->Radius, Fits));
		const bool bGold = D.Place == SunsetRooms::Jeweller || D.Place == SunsetRooms::Bank;
		T->SetTextRenderColor(bGold ? FColor(236, 190, 96) : FColor(246, 238, 220));
		T->SetRelativeLocationAndRotation(FVector(S->X, S->Y, S->Z), FRotator(0.f, S->Yaw, 0.f));
		T->SetCastShadow(false);
		Plainly(T, 6000.f);
		Put(T);
	}
	SetLeaf(Door, 0.f);
}

// The door E is for: the nearest one you stand in front of, or -1.
int32 ASunsetCityDirector::DoorNear(float Reach) const
{
	int32 Best = -1;
	double BestD = 1.0e9;
	for (int32 i = 0; i < Doors.Num(); ++i)
	{
		const FSunsetFront& D = Doors[i];
		if (!IsValid(D.Actor) || FVector::DistSquared2D(D.At, PlayerLoc) > 640000.0) continue;
		const FVector P = D.Frame().InverseTransformPosition(PlayerLoc);
		if (P.X > 10.0 || P.X < -double(Reach) || FMath::Abs(P.Z) > 260.0) continue;
		const double Off = FMath::Abs(P.Y);
		if (Off > FMath::Max(150.0, 0.5 * SunsetInteriorData::Fronts[D.Front].SizeY + 20.0) || Off - 0.2 * P.X >= BestD) continue;
		BestD = Off - 0.2 * P.X;
		Best = i;
	}
	return Best;
}

// Said to be something else: its front changed to fit, and kept.
void ASunsetCityDirector::ChangeDoor(int32 Door, int32 Place)
{
	if (!Doors.IsValidIndex(Door) || Place < 0 || Place >= SunsetRooms::NumPlaces) return;
	FSunsetFront& D = Doors[Door];
	if (D.Place == Place) return;
	const int32 Want = SunsetDoors::FrontOf(SunsetRooms::KindOf(Place));
	int32 Front = SunsetDoors::FrontOf("narrow");
	if (Want >= 0 && FrontReady[Want])
	{
		const float Has = SunsetInteriorData::Fronts[D.Front].SizeY, Wide = SunsetInteriorData::Fronts[Want].SizeY;
		FVector At;
		float WallYaw = 0.f;
		if (Wide <= Has) Front = Want;
		else
		{
			// (its own front down first, so that the wall behind it can be measured)
			TakeDownFront(Door);
			if (FitDoor(D.At, -D.Frame().GetUnitAxis(EAxis::X), Wide, false, At, WallYaw)) Front = Want;
		}
	}
	D.Place = Place;
	D.Front = Front;
	if (BuiltFor == Door) ClearRoom();
	PutUpFront(Door);
	SaveDoors();
}

// ------------------------------------------------------------------------------------------------------------------------ the room behind a door

FTransform ASunsetCityDirector::RoomFrame() const
{
	const float Along = BuiltRoom >= 0 ? SunsetInteriorData::Rooms[BuiltRoom].DoorY : 0.f;
	return FTransform(FRotator::ZeroRotator, RoomOrigin + FVector(0.f, Along, 0.f));
}

// The room behind a door built, if it is not yet: out of sight, with its clerk, what was taken from it gone, and the same door in its doorway.
// Door -1: a building with no front (the screen fades on the way in).
bool ASunsetCityDirector::ReadyRoom(int32 Room, int32 Door)
{
	if (Room < 0 || !RoomReady.IsValidIndex(Room) || !RoomReady[Room]) return false;
	if (BuiltRoom == Room && BuiltFor == Door && Door >= 0 && IsValid(RoomActor)) return true;
	ClearRoom();
	FVector Spot;
	if (!FindRoomSpot(Room, Spot))
	{
		UE_LOG(LogTemp, Warning, TEXT("Sunset City interiors: no room out of sight under or above %s"), *PlayerLoc.ToString());
		return false;
	}
	RoomOrigin = Spot;
	BuiltRoom = Room;
	BuiltFor = Door;
	MeasureDaylight();
	TakeStreet(Door);
	BuildRoom(Room);
	if (!IsValid(RoomActor)) { ClearRoom(); return false; }

	// the door: the front's own, the doorstep outside it (you are on it for a moment), and the daylight behind its glass while it is shut
	const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[Room];
	const int32 Front = Doors.IsValidIndex(Door) ? Doors[Door].Front : SunsetDoors::FrontOf("narrow");
	const char* Token = Front >= 0 ? SunsetDoors::PieceOf(SunsetInteriorData::Fronts[Front], TEXT("_leaf_X")) : nullptr;
	AActor* A = RoomActor.Get();
	auto Put = [A](USceneComponent* C)
	{
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(A->GetRootComponent());
		C->RegisterComponent();
	};
	if (UStaticMesh* M = Token ? RoomMesh(Token) : nullptr)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		Put(C);
		TArray<UStaticMeshComponent*> One;
		One.Add(C);
		PaintPlain(One, R.Name);
		RoomLeaf = C;
	}
	{
		UBoxComponent* C = NewObject<UBoxComponent>(A);
		C->SetBoxExtent(FVector(130.0, 130.0, 10.0), false);
		C->SetRelativeLocation(FVector(-129.0, R.DoorY, -10.0));
		C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		C->SetCanEverAffectNavigation(false);
		C->SetHiddenInGame(true);
		Put(C);
	}
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetStaticMesh(Cube);
		C->SetRelativeLocation(FVector(-34.0, R.DoorY, 106.0));
		C->SetRelativeScale3D(FVector(0.01, 1.3, 2.4));
		const float Nits = 900.f * Daylight;
		UMaterialInstanceDynamic* Street = StreetPane(C, FVector(-1.0, 0.0, 0.0), RoomOrigin + FVector(0.0, R.DoorY, 0.0), 0.f);
		C->SetMaterial(0, Street ? Street : SunsetRooms::Tint(Glow, C, FLinearColor(0.82f * Nits, 0.92f * Nits, Nits, 1.f)));
		C->SetCastShadow(false);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetVisibility(false);
		Put(C);
		RoomSky = C;
	}
	SetLeaf(Door, 0.f);
	if (SunsetRooms::HasClerk(R)) SpawnClerk();
	SpawnFolk();
	if (SunsetRooms::Is(R.Kind, "garage")) SpawnKeptCar();
	ShowTaken();
	return true;
}

// The leaf open this much (0 to 1): the front's in the street, and the same one in the room.
void ASunsetCityDirector::SetLeaf(int32 Door, float Open)
{
	float X = 0.f, Y = 0.f, Turn = 0.f;
	SunsetDoorPath::LeafAt(Open, X, Y, Turn);
	if (Doors.IsValidIndex(Door) && IsValid(Doors[Door].Leaf)) Doors[Door].Leaf->SetRelativeLocationAndRotation(FVector(X, Y, 0.f), FRotator(0.f, Turn, 0.f));
	if (Door == BuiltFor && BuiltRoom >= 0 && IsValid(RoomLeaf))
		RoomLeaf->SetRelativeLocationAndRotation(FVector(X, SunsetInteriorData::Rooms[BuiltRoom].DoorY + Y, 0.f), FRotator(0.f, Turn, 0.f));
}

// ------------------------------------------------------------------------------------------------------------------------ the street in the windows

namespace SunsetDoors
{
	// where the picture is taken from (out from the wall and up, in cm) and what it takes in (116 degrees across), and how far off the buildings
	// over the road are taken to be
	const float StreetOut = 110.f, StreetUp = 165.f, StreetAcross = 1.6f, StreetRing = 2200.f;
	// what the camera it is taken with is set to (EV) by night and by day, and every how many frames it takes one (each costs as much as two of
	// the game's own)
	const float StreetEvNight = 1.f, StreetEvDay = 8.f;
	const int32 StreetEvery = 3;
}

// The street in front of a door as its room's windows are to show it: a wide picture from the doorstep, through all the camera's steps but the
// film's own curve and over a dozen frames, so that the light in it settles and each smooths the last (without that, leaves and lamps are
// grain). Nobody in it (they would stand still in it for as long as you are in). Without a door of its own, from where you stood.
void ASunsetCityDirector::TakeStreet(int32 Door)
{
	bStreetTaken = true;
	EndStreet();
	const int32 Preset = FSunsetCityGraphics::Now();
	const int32 Frames = Preset == FSunsetCityGraphics::Fast ? FMath::Min(1, CVarScStreet.GetValueOnGameThread()) : CVarScStreet.GetValueOnGameThread();
	if (!StreetPaint || Frames <= 0) { StreetPicture = nullptr; return; }
	const FTransform Street = Doors.IsValidIndex(Door) ? Doors[Door].Frame() : FTransform(FRotator(0.f, DoorOutYaw + 180.f, 0.f), DoorOut - FVector(0.0, 0.0, 92.0));
	const int32 Wide = Preset == FSunsetCityGraphics::Fast ? 1536 : Preset == FSunsetCityGraphics::PS5 ? 2304 : Preset == FSunsetCityGraphics::Ultra ? 2816 : 3840;
	const int32 Tall = Wide * 2 / 3;
	if (!StreetPicture || StreetPicture->SizeX != Wide)
	{
		StreetPicture = NewObject<UTextureRenderTarget2D>(this);
		StreetPicture->RenderTargetFormat = RTF_RGBA16f;
		StreetPicture->ClearColor = FLinearColor::Black;
		StreetPicture->bAutoGenerateMips = true;
		StreetPicture->AddressX = TA_Clamp;
		StreetPicture->AddressY = TA_Clamp;
		StreetPicture->InitAutoFormat(Wide, Tall);
		StreetPicture->UpdateResourceImmediate(true);
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags |= RF_Transient;
	AActor* A = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SP);
	if (!A) return;
	StreetEye = A;
	USceneCaptureComponent2D* E = NewObject<USceneCaptureComponent2D>(A);
	A->SetRootComponent(E);
	E->SetMobility(EComponentMobility::Movable);
	E->TextureTarget = StreetPicture;
	E->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
	E->FOVAngle = FMath::RadiansToDegrees(2.f * FMath::Atan(SunsetDoors::StreetAcross));
	E->bCaptureEveryFrame = false;
	E->bCaptureOnMovement = false;
	E->bAlwaysPersistRenderingState = true;
	E->bUseRayTracingIfEnabled = Frames > 1;          // (City Sample's Lumen is ray traced: without it the street has only its sun and its lamps)
	for (const TCHAR* Flag : { TEXT("SkeletalMeshes"), TEXT("MotionBlur"), TEXT("Bloom"), TEXT("Particles"), TEXT("TextRender"), TEXT("DepthOfField"), TEXT("LensFlares"), TEXT("Vignette"), TEXT("Grain") })
		SunsetDoors::ShowFlag(E->ShowFlags, Flag, false);
	for (const TCHAR* Flag : { TEXT("LumenGlobalIllumination"), TEXT("LumenReflections") }) SunsetDoors::ShowFlag(E->ShowFlags, Flag, Frames > 1);
	FPostProcessSettings& S = E->PostProcessSettings;
	S.bOverride_DynamicGlobalIlluminationMethod = true;
	S.DynamicGlobalIlluminationMethod = Frames > 1 ? EDynamicGlobalIlluminationMethod::Lumen : EDynamicGlobalIlluminationMethod::None;
	S.bOverride_ReflectionMethod = true;
	S.ReflectionMethod = Frames > 1 ? EReflectionMethod::Lumen : EReflectionMethod::None;
	const float Ev = FMath::Lerp(SunsetDoors::StreetEvNight, SunsetDoors::StreetEvDay, FMath::Clamp(Daylight, 0.f, 1.f));
	SunsetRooms::RoomExposure(S, Ev, 20.f);
	S.AutoExposureMinBrightness = S.AutoExposureMaxBrightness = 0.5f * (S.AutoExposureMinBrightness + S.AutoExposureMaxBrightness);          // (always the same)
	const IConsoleVariable* Ext = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"));
	StreetWhite = !Ext || Ext->GetInt() != 0 ? 1.2f * FMath::Pow(2.f, S.AutoExposureMinBrightness) : S.AutoExposureMinBrightness / 0.18f;
	for (const TCHAR* Name : { TEXT("VignetteIntensity"), TEXT("BloomIntensity"), TEXT("LensFlareIntensity"), TEXT("FilmGrainIntensity"), TEXT("SceneFringeIntensity"), TEXT("Sharpen") })
		FSunsetCityGraphics::Grade(S, Name, 0.0);
	for (const TCHAR* Name : { TEXT("LocalExposureHighlightContrastScale"), TEXT("LocalExposureShadowContrastScale") }) FSunsetCityGraphics::Grade(S, Name, 1.0);
	E->PostProcessBlendWeight = 1.f;
	// (what moves would be smeared over the picture, and stand still in it afterwards: the street without it)
	TMap<const UClass*, bool> Known;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UClass* C = It->GetClass();
		const bool* Was = Known.Find(C);
		if (Was ? *Was : Known.Add(C, SunsetDoors::GoesAbout(C))) E->HiddenActors.Add(*It);
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City doors: the street's picture leaves out %d that go about"), E->HiddenActors.Num());
	E->RegisterComponent();
	E->SetWorldLocationAndRotation(Street.TransformPosition(FVector(-SunsetDoors::StreetOut, 0.0, SunsetDoors::StreetUp)), FRotator(0.f, float(Street.Rotator().Yaw) + 180.f, 0.f));
	StreetFrames = Frames;
	StreetDrawn = 0;
	StreetStep = 0;
	bStreetTaken = false;
}

void ASunsetCityDirector::UpdateStreet()
{
	if (!IsValid(StreetEye)) return;
	if (StreetFrames > 0)
	{
		if (StreetStep++ % SunsetDoors::StreetEvery != 0) return;
		if (USceneCaptureComponent2D* E = StreetEye->FindComponentByClass<USceneCaptureComponent2D>()) E->CaptureSceneDeferred();
		--StreetFrames;
		++StreetDrawn;
		StreetStep = 1;
		return;
	}
	if (++StreetStep < 5) return;          // (a frame or two over: the last picture is drawn after this)
	bStreetTaken = true;
	EndStreet();
}

// The street's picture is what it is now: you are going in, and its sun goes out. (Straight in, with hardly a frame of it drawn: a few are, here.)
void ASunsetCityDirector::EndStreet()
{
	if (!IsValid(StreetEye)) return;
	if (!bStreetTaken) if (USceneCaptureComponent2D* E = StreetEye->FindComponentByClass<USceneCaptureComponent2D>())
	{
		const int32 AtLeast = FMath::Min(4, StreetDrawn + StreetFrames);
		for (; StreetDrawn < AtLeast; ++StreetDrawn) E->CaptureScene();
	}
	bStreetTaken = true;
	StreetEye->Destroy();
	StreetEye = nullptr;
}

// A pane of glass with that street behind it. Out: which way it faces (out of the room); From: the foot of the door, or of the wall under the
// window, where the picture's own doorstep is taken to be; Shine: 1 it mirrors the room, 0 it does not (it is behind another glass).
UMaterialInstanceDynamic* ASunsetCityDirector::StreetPane(UObject* Outer, const FVector& Out, const FVector& From, float Shine)
{
	if (!StreetPaint || !StreetPicture) return nullptr;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(StreetPaint, Outer);
	if (!D) return nullptr;
	D->SetTextureParameterValue(TEXT("Tex"), StreetPicture);
	D->SetVectorParameterValue(TEXT("Out"), FLinearColor(float(Out.X), float(Out.Y), 0.f, 0.f));
	D->SetVectorParameterValue(TEXT("From"), FLinearColor(float(From.X), float(From.Y), float(From.Z), 0.f));
	D->SetVectorParameterValue(TEXT("Eye"), FLinearColor(SunsetDoors::StreetOut, 0.f, SunsetDoors::StreetUp, 0.f));
	D->SetVectorParameterValue(TEXT("Lens"), FLinearColor(SunsetDoors::StreetAcross, SunsetDoors::StreetAcross * float(StreetPicture->SizeY) / float(FMath::Max(1, StreetPicture->SizeX)), SunsetDoors::StreetRing, 0.f));
	D->SetScalarParameterValue(TEXT("Shine"), Shine);
	D->SetScalarParameterValue(TEXT("Marks"), Shine > 0.f ? 0.35f : 0.f);
	// by night as bright as it was, by day as bright as a street is in a photograph taken for the room (its white: 1.2 x 2^EV nits)
	const float Ev = BuiltRoom >= 0 ? SunsetInteriorData::Rooms[BuiltRoom].EV : 7.f;
	D->SetScalarParameterValue(TEXT("Night"), 1.2f * StreetWhite);
	D->SetScalarParameterValue(TEXT("Want"), CVarScStreetGain.GetValueOnGameThread() * 1.2f * FMath::Pow(2.f, Ev));
	D->SetScalarParameterValue(TEXT("Day"), FMath::Clamp(Daylight, 0.f, 1.f));
	return D;
}

// ------------------------------------------------------------------------------------------------------------------------ the view through the doorway

// The camera's exposure in the street, as the city's own settings have it, reached this fast.
void ASunsetCityDirector::StreetExposure(FPostProcessSettings& S, float Speed) const
{
	const APostProcessVolume* City = FSunsetCityGraphics::CityVolume(GetWorld());
	const IConsoleVariable* Ext = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"));
	const bool bEv = !Ext || Ext->GetInt() != 0;
	S.bOverride_AutoExposureMinBrightness = true;
	S.AutoExposureMinBrightness = City && City->Settings.bOverride_AutoExposureMinBrightness ? City->Settings.AutoExposureMinBrightness : bEv ? -10.f : 0.03f;
	S.bOverride_AutoExposureMaxBrightness = true;
	S.AutoExposureMaxBrightness = FSunsetCityGraphics::StreetMost(GetWorld());
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = FSunsetCityGraphics::StreetBias(GetWorld());
	S.bOverride_AutoExposureSpeedUp = true;
	S.AutoExposureSpeedUp = Speed;
	S.bOverride_AutoExposureSpeedDown = true;
	S.AutoExposureSpeedDown = Speed;
}

// The pane in the doorway on the side the camera starts from, and the eye on the other side that draws its picture.
void ASunsetCityDirector::OpenView(APlayerController* PC, bool bIn)
{
	CloseView();
	if (!Doors.IsValidIndex(DoorIndex) || BuiltRoom < 0) return;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags |= RF_Transient;
	AActor* A = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SP);
	if (!A) return;
	ViewActor = A;
	USceneComponent* Root = NewObject<USceneComponent>(A, TEXT("DoorView"));
	Root->SetMobility(EComponentMobility::Movable);
	A->SetRootComponent(Root);
	Root->RegisterComponent();
	const float Ev = SunsetInteriorData::Rooms[BuiltRoom].EV;

	const bool bLive = ViewPaint && CVarScDoorView.GetValueOnGameThread() != 0;
	if (bLive)
	{
		int32 Vx = 0, Vy = 0;
		PC->GetViewportSize(Vx, Vy);
		if (Vx < 64 || Vy < 64) { Vx = 1920; Vy = 1080; }
		const float Share = FMath::Min(0.75f, 1600.f / float(Vx));          // (it is only up for three seconds, and mostly small on the screen)
		ViewPicture = UKismetRenderingLibrary::CreateRenderTarget2D(this, FMath::Max(64, FMath::RoundToInt(Share * float(Vx))), FMath::Max(64, FMath::RoundToInt(Share * float(Vy))), RTF_RGBA16f);
		USceneCaptureComponent2D* E = NewObject<USceneCaptureComponent2D>(A);
		E->SetupAttachment(Root);
		E->TextureTarget = ViewPicture;
		E->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
		E->bCaptureEveryFrame = true;
		E->bCaptureOnMovement = false;
		E->bAlwaysPersistRenderingState = true;
		E->bUseCustomProjectionMatrix = true;
		FPostProcessSettings& S = E->PostProcessSettings;
		if (bIn) { FSunsetCityGraphics::Indoors(S, SunsetInteriorData::Rooms[BuiltRoom].WB); SunsetRooms::RoomExposure(S, Ev, 20.f); } else StreetExposure(S, 20.f);
		S.bOverride_DynamicGlobalIlluminationMethod = true;
		S.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
		S.bOverride_ReflectionMethod = true;
		S.ReflectionMethod = EReflectionMethod::Lumen;
		E->PostProcessBlendWeight = 1.f;
		E->RegisterComponent();
		if (bIn)
		{
			// (the room is under the street: no sun, sky or fog in it)
			for (const TCHAR* Flag : { TEXT("Fog"), TEXT("VolumetricFog"), TEXT("Cloud"), TEXT("Atmosphere"), TEXT("SkyLighting"), TEXT("DirectionalLights") })
				SunsetDoors::ShowFlag(E->ShowFlags, Flag, false);
		}
		SunsetDoors::ShowFlag(E->ShowFlags, TEXT("LumenGlobalIllumination"), true);
		SunsetDoors::ShowFlag(E->ShowFlags, TEXT("LumenReflections"), true);
		ViewEye = E;
	}

	const FTransform Here = bIn ? Doors[DoorIndex].Frame() : RoomFrame();
	UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(A);
	P->SetStaticMesh(Cube);
	P->SetCastShadow(false);
	P->bAffectDynamicIndirectLighting = false;
	P->bVisibleInRayTracing = false;
	P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetCanEverAffectNavigation(false);
	P->SetMobility(EComponentMobility::Movable);
	P->SetupAttachment(Root);
	P->SetWorldTransform(FTransform(Here.GetRotation(), Here.TransformPosition(FVector(bIn ? SunsetDoorPath::ViewIn : SunsetDoorPath::ViewOut, 0.f, 0.5f * SunsetDoorPath::DoorHigh)),
		FVector(0.003, 0.0199 * SunsetDoorPath::HalfDoor, 0.01 * SunsetDoorPath::DoorHigh - 0.006)));
	UMaterialInstanceDynamic* D = nullptr;
	if (bLive)
	{
		D = UMaterialInstanceDynamic::Create(ViewPaint.Get(), P);
		if (D) D->SetTextureParameterValue(TEXT("Tex"), ViewPicture);
	}
	else
	{
		// (a lamplit glow going in, daylight coming out)
		const float Nits = bIn ? 0.3f * FMath::Pow(2.f, Ev - 3.f) * 3.14f : 1800.f * Daylight;
		D = SunsetRooms::Tint(Glow, P, bIn ? FLinearColor(Nits, 0.78f * Nits, 0.52f * Nits, 1.f) : FLinearColor(0.82f * Nits, 0.92f * Nits, Nits, 1.f));
	}
	if (D) P->SetMaterial(0, D);
	P->RegisterComponent();
	ViewPane = P;
}

// The eye where the camera's twin is, on the other side of the door, seeing nothing on this side of the doorway.
void ASunsetCityDirector::AimView(APlayerController* PC, const FTransform& Camera, bool bIn)
{
	if (!IsValid(ViewEye) || !Doors.IsValidIndex(DoorIndex)) return;
	const FTransform Street = Doors[DoorIndex].Frame(), Inside = RoomFrame();
	const FTransform& From = bIn ? Street : Inside;
	const FTransform& To = bIn ? Inside : Street;
	const FVector Local = From.InverseTransformPosition(Camera.GetLocation());
	const FQuat Turn = To.GetRotation() * From.GetRotation().Inverse() * Camera.GetRotation();
	const FVector Eye = To.TransformPosition(Local);
	ViewEye->SetWorldLocationAndRotation(Eye, Turn);

	// what the camera takes in, across and up, as it really is on the screen
	double Tx = FMath::Tan(FMath::DegreesToRadians(0.5 * double(PC->PlayerCameraManager ? PC->PlayerCameraManager->GetFOVAngle() : 90.f)));
	int32 Vx = 0, Vy = 0;
	PC->GetViewportSize(Vx, Vy);
	double Ty = Vx > 0 ? Tx * double(Vy) / double(Vx) : Tx * 0.5625;
	FVector P0, D0, Dx, Dy;
	if (Vx > 0 && Vy > 0 && PC->DeprojectScreenPositionToWorld(0.5f * Vx, 0.5f * Vy, P0, D0) && PC->DeprojectScreenPositionToWorld(float(Vx), 0.5f * Vy, P0, Dx)
		&& PC->DeprojectScreenPositionToWorld(0.5f * Vx, 0.f, P0, Dy))
	{
		const double Cx = FVector::DotProduct(D0, Dx), Cy = FVector::DotProduct(D0, Dy);
		if (Cx > 0.1 && Cx < 0.9999 && Cy > 0.1 && Cy < 0.9999) { Tx = FMath::Sqrt(1.0 - Cx * Cx) / Cx; Ty = FMath::Sqrt(1.0 - Cy * Cy) / Cy; }
	}
	const FVector Ahead = Turn.GetForwardVector();
	double Near = 1.0e6;
	for (const float Y : { -SunsetDoorPath::HalfDoor, SunsetDoorPath::HalfDoor }) for (const float Z : { 0.f, SunsetDoorPath::DoorHigh })
		Near = FMath::Min(Near, FVector::DotProduct(To.TransformPosition(FVector(SunsetDoorPath::ViewOut, Y, Z)) - Eye, Ahead));
	// (coming out, the building's wall and the back of its front are between the eye and the street; going in there is nothing before the room but you)
	Near = bIn ? 10.0 : FMath::Clamp(Near - 1.0, 3.0, 2000.0);
	// (Unreal's own: depth 1 at the near plane, 0 at infinity)
	ViewEye->CustomProjectionMatrix = FMatrix(FPlane(1.0 / Tx, 0.0, 0.0, 0.0), FPlane(0.0, 1.0 / Ty, 0.0, 0.0), FPlane(0.0, 0.0, 0.0, 1.0), FPlane(0.0, 0.0, Near, 0.0));
}

void ASunsetCityDirector::CloseView()
{
	if (IsValid(ViewActor)) ViewActor->Destroy();
	ViewActor = nullptr;
	ViewPane = nullptr;
	ViewEye = nullptr;
	ViewPicture = nullptr;
}

// ------------------------------------------------------------------------------------------------------------------------ walking through

// E at a door: the room gets ready (it nearly always is by then), then in you walk. bIn false: the way out.
void ASunsetCityDirector::StartWalk(APlayerController* PC, bool bIn)
{
	ACharacter* Me = Cast<ACharacter>(PlayerPawn.Get());
	APlayerCameraManager* Eyes = PC ? PC->PlayerCameraManager.Get() : nullptr;
	if (!Me || !Eyes || !Doors.IsValidIndex(DoorIndex) || !IsValid(Doors[DoorIndex].Actor) || !IsValid(RoomActor)) { DoorPhase = SunsetRooms::NoDoor; return; }
	DoorPhase = bIn ? SunsetRooms::WalkIn : SunsetRooms::WalkOut;
	WalkStage = 0;
	WalkTime = 0.f;
	StageTime = 0.f;
	StuckFor = 0.f;
	LeafOpen = 0.f;
	bLeafShuts = false;
	bBodyOver = false;
	bCameraOver = false;
	bDoorCamWorks = true;
	bAiming = false;
	Hud.Prompt.Empty();
	Hud.SmallTime = 0.f;
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	if (DefaultFov > 0.f) { Eyes->UnlockFOV(); DefaultFov = 0.f; Zoom = 0.f; }

	// our own camera, from exactly where the game's is
	const FTransform Here = bIn ? Doors[DoorIndex].Frame() : RoomFrame();
	const FVector From = Eyes->GetCameraLocation();
	const FRotator Facing = Eyes->GetCameraRotation();
	WalkCamFrom = FTransform(Facing, From).GetRelativeTransform(Here);
	WalkCamLast = From;
	if (!IsValid(DoorCam))
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SP.ObjectFlags |= RF_Transient;
		DoorCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(Facing, From), SP);
	}
	if (IsValid(DoorCam))
	{
		DoorCam->SetActorLocationAndRotation(From, Facing);
		if (UCameraComponent* Lens = DoorCam->GetCameraComponent())
		{
			Lens->SetConstraintAspectRatio(false);
			Lens->SetFieldOfView(Eyes->GetFOVAngle());
		}
		PC->SetViewTarget(DoorCam.Get());
	}
	else bDoorCamWorks = false;

	// nothing across the doorway while you go through it: the front's block, the room's, and the building's own wall
	if (IsValid(Doors[DoorIndex].Block)) Doors[DoorIndex].Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (IsValid(RoomBlock)) RoomBlock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PassWall(true);
	if (IsValid(RoomSky)) RoomSky->SetVisibility(false);
	SetLeaf(DoorIndex, 0.f);
	OpenView(PC, bIn);
	if (!bIn)
	{
		// (the sun and the sky back on for the street beyond; its fog only once you are out, as it would fill the room)
		for (const TWeakObjectPtr<USceneComponent>& C : HiddenOutside)
			if (C.IsValid() && !C->IsA(UExponentialHeightFogComponent::StaticClass())) C->SetVisibility(true);
	}
}

// The parts of the building's wall across a door, not stopping you for now (never the ground you stand on).
void ASunsetCityDirector::PassWall(bool bPass)
{
	ACharacter* Me = Cast<ACharacter>(PlayerPawn.Get());
	UCapsuleComponent* Cap = Me ? Me->GetCapsuleComponent() : nullptr;
	if (!bPass)
	{
		for (const TWeakObjectPtr<UPrimitiveComponent>& C : WallsPassed) if (Cap && C.IsValid()) Cap->IgnoreComponentWhenMoving(C.Get(), false);
		WallsPassed.Reset();
		return;
	}
	if (!Cap || !Doors.IsValidIndex(DoorIndex)) return;
	const FTransform Street = Doors[DoorIndex].Frame();
	const FCollisionObjectQueryParams Solid = SunsetDoors::Solid();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetPassWall), false, this);
	Q.AddIgnoredActor(Me);
	if (IsValid(Doors[DoorIndex].Actor)) Q.AddIgnoredActor(Doors[DoorIndex].Actor.Get());
	FHitResult H;
	const UPrimitiveComponent* Floor = nullptr;
	if (GetWorld()->LineTraceSingleByObjectType(H, Street.TransformPosition(FVector(-90, 0, 60)), Street.TransformPosition(FVector(-90, 0, -80)), Solid, Q)) Floor = H.GetComponent();
	for (const float Z : { 30.f, 100.f, 170.f }) for (const float Y : { -30.f, 0.f, 30.f })
	{
		for (int32 i = 0; i < 4; ++i)
		{
			if (!GetWorld()->LineTraceSingleByObjectType(H, Street.TransformPosition(FVector(-70, Y, Z)), Street.TransformPosition(FVector(60, Y, Z)), Solid, Q)) break;
			UPrimitiveComponent* C = H.GetComponent();
			if (!C || C == Floor) break;
			Q.AddIgnoredComponent(C);
			Cap->IgnoreComponentWhenMoving(C, true);
			WallsPassed.Add(C);
		}
	}
}

// Over from the street to the room, or back: the same place, way and speed in the other's door space.
void ASunsetCityDirector::BodyOver(APlayerController* PC, bool bIn)
{
	ACharacter* Me = Cast<ACharacter>(PlayerPawn.Get());
	if (!Me || bBodyOver || !Doors.IsValidIndex(DoorIndex)) return;
	bBodyOver = true;
	const FTransform Street = Doors[DoorIndex].Frame(), Inside = RoomFrame();
	const FTransform& From = bIn ? Street : Inside;
	const FTransform& To = bIn ? Inside : Street;
	const float Turn = float((To.Rotator() - From.Rotator()).Yaw);
	const FVector Loc = To.TransformPosition(From.InverseTransformPosition(Me->GetActorLocation())) + FVector(0, 0, 1.5);
	UCharacterMovementComponent* CM = Me->GetCharacterMovement();
	const FVector Going = CM ? FRotator(0.f, Turn, 0.f).RotateVector(CM->Velocity) : FVector::ZeroVector;
	Me->TeleportTo(Loc, FRotator(0.f, Me->GetActorRotation().Yaw + Turn, 0.f), false, true);
	if (CM) CM->Velocity = Going;
	PlayerLoc = Loc;
	PC->SetControlRotation(FRotator(0.f, float(To.Rotator().Yaw) + (bIn ? 0.f : 180.f), 0.f));
	if (bIn) ArriveIn(); else LeaveRoom();
	if (!bDoorCamWorks) CameraOver(PC, bIn);
}

void ASunsetCityDirector::CameraOver(APlayerController* PC, bool bIn)
{
	if (bCameraOver) return;
	bCameraOver = true;
	CloseView();
	HideOutside(bIn);
	if (IsValid(RoomLook)) RoomLook->bEnabled = bIn;
	if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
}

// The exposure on its way from the street's to the room's (or back) as the camera nears the doorway, so that it is there when the camera is.
void ASunsetCityDirector::EaseLight(bool bIn)
{
	if (!IsValid(DoorLight))
	{
		UPostProcessComponent* P = NewObject<UPostProcessComponent>(this);
		P->bUnbound = true;
		P->Priority = SunsetCityLook::Door;
		P->BlendWeight = 1.f;
		P->SetupAttachment(GetRootComponent());
		P->RegisterComponent();
		DoorLight = P;
	}
	DoorLight->Settings = FPostProcessSettings();
	if (bIn && BuiltRoom >= 0)
	{
		const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[BuiltRoom];
		SunsetRooms::RoomExposure(DoorLight->Settings, R.EV, 14.f);
		FSunsetCityGraphics::WhiteBalance(DoorLight->Settings, R.WB);
	}
	else StreetExposure(DoorLight->Settings, 14.f);
	DoorLight->bEnabled = true;
	DoorLightFor = 1.2f;
}

void ASunsetCityDirector::UpdateWalk(APlayerController* PC, float Real)
{
	ACharacter* Me = Cast<ACharacter>(PlayerPawn.Get());

	// the first time a room is built Unreal gets its materials ready for the graphics card: you wait at the door, not in front of a dark screen
	if (DoorPhase == SunsetRooms::WalkWait)
	{
		const bool bThere = Me && Doors.IsValidIndex(DoorIndex) && IsValid(Doors[DoorIndex].Actor) && FVector::Dist2D(PlayerLoc, Doors[DoorIndex].At) < 500.0;
		if (!bThere || Wanted > 0 || !bOnFoot) { DoorPhase = SunsetRooms::NoDoor; Hud.SmallTime = 0.f; return; }
		RoomWait += Real;
		const int32 Left = RoomStillBuilding();
		Hud.Prompt = FString::Printf(TEXT("Unlocking the door (only the first time): %d to go"), Left);
		if (Left > 0 && RoomWait < 30.f) return;
		if (RoomsSeen.Num() < RoomReady.Num()) RoomsSeen.SetNumZeroed(RoomReady.Num());
		if (RoomsSeen.IsValidIndex(BuiltRoom)) RoomsSeen[BuiltRoom] = true;
		StartWalk(PC, true);
		return;
	}

	const bool bIn = DoorPhase == SunsetRooms::WalkIn;
	UCharacterMovementComponent* CM = Me ? Me->GetCharacterMovement() : nullptr;
	if (!Me || !CM || !IsValid(RoomActor) || !Doors.IsValidIndex(DoorIndex) || !IsValid(Doors[DoorIndex].Actor)) { EndWalk(PC, bIn, true); return; }
	WalkTime += Real;
	StageTime += Real;
	Hud.Prompt.Empty();
	const FTransform Street = Doors[DoorIndex].Frame(), Inside = RoomFrame();
	auto Side = [&](bool bOver) -> const FTransform& { return bOver == bIn ? Inside : Street; };          // (which side something is on, once over or not)
	const float Tall = Me->GetCapsuleComponent() ? Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	FVector Body = Side(bBodyOver).InverseTransformPosition(Me->GetActorLocation());

	auto WalkTo = [&](float X, float Y, float Speed)
	{
		FVector Way = Side(bBodyOver).TransformVectorNoScale(FVector(X, Y, 0.0) - FVector(Body.X, Body.Y, 0.0));
		Way.Z = 0.0;
		const double Off = Way.Size();
		if (Off < 1.0) return;
		const float Slow = FMath::Clamp(float(Off) / 25.f, 0.35f, 1.f);
		Me->AddMovementInput(Way / Off, FMath::Clamp(Slow * Speed / FMath::Max(60.f, CM->GetMaxSpeed()), 0.05f, 1.f), true);
	};
	const float Mark = bIn ? SunsetDoorPath::MarkIn : SunsetDoorPath::MarkOut, End = bIn ? SunsetDoorPath::EndIn : SunsetDoorPath::EndOut;
	const float DoorWay = float(Side(bBodyOver).Rotator().Yaw) + (bIn ? 0.f : 180.f);
	if (WalkStage > 0) Me->SetActorRotation(FMath::RInterpTo(Me->GetActorRotation(), FRotator(0.f, DoorWay, 0.f), Real, 12.f));

	if (WalkStage == 0)
	{
		// up to the door
		WalkTo(Mark, 0.f, SunsetDoorPath::WalkSpeed + 25.f);
		const double Off = FVector::Dist2D(Body, FVector(Mark, 0.0, 0.0));
		if (Off < 12.0 || (WalkTime > 0.7f && Off < 45.0 && CM->Velocity.Size2D() < 15.0) || WalkTime > 2.6f)
		{
			WalkStage = 1;
			StageTime = 0.f;
			PlayMove(bIn || Weapon != 0 ? TEXT("Door") : TEXT("DoorPull"));          // (the handle is on the left going in, the right coming out)
		}
	}
	else if (WalkStage == 1)
	{
		// a hand on it
		if (StageTime > 0.55f * SunsetDoorPath::ReachSeconds && StuckFor == 0.f && PlayerGun) { PlayerGun->DoorSound(0); StuckFor = 0.001f; }
		if (StageTime > SunsetDoorPath::ReachSeconds)
		{
			WalkStage = 2;
			StageTime = 0.f;
			StuckFor = 0.f;
			WalkLastX = float(Body.X);
			Rumble(0.12f, 0.1f, false);
		}
	}
	else
	{
		// it swings, and you go through
		LeafOpen = FMath::Min(1.f, LeafOpen + Real / SunsetDoorPath::OpenSeconds);
		SetLeaf(DoorIndex, LeafOpen);
		if (LeafOpen > 0.5f)
		{
			WalkTo(End, 0.f, SunsetDoorPath::WalkSpeed);
			const float Gone = (float(Body.X) - WalkLastX) * (bIn ? 1.f : -1.f);
			WalkLastX = float(Body.X);
			StuckFor = StageTime > 0.8f && Gone < 25.f * Real ? StuckFor + Real : 0.f;
			// (stopped by something in the doorway, a wall that cannot be passed: over from there)
			if (!bBodyOver && (SunsetDoorPath::BodyOver(float(Body.X), bIn) || (StuckFor > 0.2f && FMath::Abs(Body.X - (bIn ? SunsetDoorPath::CrossIn : SunsetDoorPath::CrossOut)) < 85.0)))
			{
				BodyOver(PC, bIn);
				StuckFor = 0.f;
				Body = Side(bBodyOver).InverseTransformPosition(Me->GetActorLocation());
			}
		}
	}

	// the camera, behind you all the way
	if (WalkTime > 0.2f && bDoorCamWorks && PC->PlayerCameraManager && FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), WalkCamLast) > 90.0)
	{
		bDoorCamWorks = false;
		UE_LOG(LogTemp, Warning, TEXT("Sunset City doors: the game's camera does not follow the door's (%s, not %s): going through on its own camera"),
			*PC->PlayerCameraManager->GetCameraLocation().ToCompactString(), *WalkCamLast.ToCompactString());
		CloseView();
		if (bBodyOver) CameraOver(PC, bIn);
	}
	if (bDoorCamWorks && IsValid(DoorCam))
	{
		float Cx = SunsetDoorPath::CameraX(FMath::Clamp(float(Body.X), FMath::Min(Mark, End), FMath::Max(Mark, End)), bIn);
		float Cy = SunsetDoorPath::CameraY(Cx, bIn);
		if (WalkStage == 0)
		{
			// (nothing between you and it: a lamp post, a parked car, a shelf)
			FHitResult H;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetDoorCam), false, Me);
			Q.AddIgnoredActor(this);
			Q.AddIgnoredActor(Doors[DoorIndex].Actor.Get());
			const FVector A = Side(false).TransformPosition(FVector(Mark, 0.0, SunsetDoorPath::CameraHigh)), B = Side(false).TransformPosition(FVector(Cx, Cy, SunsetDoorPath::CameraHigh));
			WalkCamShare = GetWorld()->SweepSingleByChannel(H, A, B, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14.f), Q)
				? FMath::Clamp(H.Distance / FMath::Max(1.f, float(FVector::Dist(A, B))), 0.45f, 1.f) : 1.f;
		}
		const float From = float(Body.X);
		const float Pull = FMath::Lerp(WalkCamShare, 1.f, SunsetDoorPath::Ease(FMath::Abs(From - Mark) / 90.f));
		Cx = From + (Cx - From) * Pull;
		const float T = SunsetDoorPath::Ease(WalkTime / SunsetDoorPath::CameraSeconds);
		const FVector At = FMath::Lerp(WalkCamFrom.GetLocation(), FVector(Cx, Cy, SunsetDoorPath::CameraHigh), double(T));
		const FQuat Look = FQuat::Slerp(WalkCamFrom.GetRotation(), FRotator(0.f, bIn ? 0.f : 180.f, 0.f).Quaternion(), double(T));
		if (WalkStage == 2 && !bCameraOver && DoorLightFor <= 0.f && FMath::Abs(Cx - (bIn ? SunsetDoorPath::ViewIn : SunsetDoorPath::ViewOut)) < 80.f)
		{
			if (!bIn && IsValid(RoomLook)) RoomLook->bEnabled = false;
			EaseLight(bIn);
		}
		if (!bCameraOver && bBodyOver && SunsetDoorPath::CameraOver(Cx, bIn)) CameraOver(PC, bIn);
		const FTransform Cam = FTransform(Look, At) * Side(bCameraOver);
		DoorCam->SetActorLocationAndRotation(Cam.GetLocation(), Cam.Rotator());
		WalkCamLast = Cam.GetLocation();
		if (!bCameraOver) AimView(PC, Cam, bIn);
	}

	// there
	const bool bThere = bBodyOver && (FMath::Abs(Body.X - End) < 14.0 || StuckFor > 0.5f);
	if (!bThere && WalkTime < SunsetDoorPath::LongestWalk) return;
	if (!bThere)
	{
		UE_LOG(LogTemp, Warning, TEXT("Sunset City doors: the walk %s took too long (at %s): put at the end of it"), bIn ? TEXT("in") : TEXT("out"), *Body.ToCompactString());
		BodyOver(PC, bIn);
		MovePlayer(PC, Side(true).TransformPosition(FVector(End, 0.0, Tall + 3.0)), DoorWay);
	}
	CameraOver(PC, bIn);
	EndWalk(PC, bIn, false);
}

// The game's own camera again, and the keys yours. The leaf shuts behind you once you and the camera are out of its way.
void ASunsetCityDirector::EndWalk(APlayerController* PC, bool bIn, bool bAbort)
{
	DoorPhase = SunsetRooms::NoDoor;
	CloseView();
	PassWall(false);
	if (Doors.IsValidIndex(DoorIndex) && IsValid(Doors[DoorIndex].Block)) Doors[DoorIndex].Block->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	if (IsValid(RoomBlock)) RoomBlock->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	if (IsValid(RoomSky)) RoomSky->SetVisibility(InRoom >= 0);
	bLeafShuts = LeafOpen > 0.f;
	if (!PC) return;
	PC->ResetIgnoreMoveInput();
	PC->ResetIgnoreLookInput();
	if (IsValid(DoorCam) && PC->GetViewTarget() == DoorCam.Get() && PlayerPawn.Get())
	{
		if (bAbort) PC->SetViewTarget(PlayerPawn.Get());
		else PC->SetViewTargetWithBlend(PlayerPawn.Get(), 0.55f, VTBlend_EaseInOut, 2.f, false);
	}
	if (!bAbort && !bIn) SaveDoors();
}

// The leaf shutting behind you, and the exposure let go once it has got there.
void ASunsetCityDirector::UpdateLeaf(float Real)
{
	if (DoorLightFor > 0.f)
	{
		DoorLightFor -= Real;
		if (DoorLightFor <= 0.f && IsValid(DoorLight)) DoorLight->bEnabled = false;
	}
	if (!bLeafShuts || DoorPhase != 0 || !Doors.IsValidIndex(DoorIndex)) return;
	const FTransform Here = InRoom >= 0 ? RoomFrame() : Doors[DoorIndex].Frame();
	const FVector Me = Here.InverseTransformPosition(PlayerLoc), Eye = Here.InverseTransformPosition(CamLoc);
	if (LeafOpen >= 1.f && InRoom >= 0 && (!SunsetDoorPath::OffTheLeaf(float(Me.X), float(Me.Y), 45.f) || !SunsetDoorPath::OffTheLeaf(float(Eye.X), float(Eye.Y), 14.f))) return;
	LeafOpen = FMath::Max(0.f, LeafOpen - Real / SunsetDoorPath::ShutSeconds);
	SetLeaf(DoorIndex, LeafOpen);
	if (LeafOpen > 0.f) return;
	bLeafShuts = false;
	if (PlayerGun && FVector::Dist(PlayerLoc, InRoom >= 0 ? RoomFrame().GetLocation() : Doors[DoorIndex].At) < 900.0) PlayerGun->DoorSound(1);
}
