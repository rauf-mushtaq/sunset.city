// The towns outside the city, and the taxi that takes you there.
//
//   PALMERA KEY: an island with a beach. Pastel hotels and shops along a sea road, a promenade, parasols, lifeguards' huts, and a pier with a big
//     wheel turning at its end; behind them a back street and houses with gardens.
//   COYOTE WELLS: a desert town on a highway. A gas station, a diner, a motel with a pool, a wooden main street, a water tower, a wind pump, and
//     red rock all round.
//
//   Both are made up for this game (unreal/tools/interiors/areas.mjs makes them; SunsetCityAreaData.h says where everything goes). J, then a
//   taxi: on foot, with no police after you. The screen goes dark while the town is loaded and built (longest the first time), and the same way
//   back to where you got in. Every building has its door, with the room that belongs behind it, walked through as in the city; what you take there
//   stays taken for a while. People walk about (their looks are those seen in the city's streets), cars are parked, the wheel and the wind pump
//   turn, the boats move on the water, and the sea is heard. The police come if you give them cause; busted or wasted, you are let out in the city.
//   Wading out you get chest deep; off the pier, or out of your depth, you swim back to where you last stood dry.
//
//   A town stands far from the city (SunsetAreas::CentreOf) but inside the ten kilometres either way of the middle of the map that Unreal lets a
//   player be in, and only while you are there. Its ground is a grid of heights (what you see is laid on the same grid), its walls are boxes.
//   sc.TownPeople: how many people walk about in a town.
#include "SunsetCityDirector.h"
#include "SunsetCityAreaData.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityCast.h"
#include "SunsetCityDoorPath.h"
#include "SunsetCityHurt.h"
#include "SunsetCityPeople.h"
#include "SunsetCityRooms.h"
#include "SunsetCitySynth.h"

#include "ChaosVehicleMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "ProceduralMeshComponent.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

static TAutoConsoleVariable<int32> CVarScTownPeople(TEXT("sc.TownPeople"), 10, TEXT("How many people walk about in the towns outside the city (0 to 24)."));

namespace SunsetDoors { int32 FrontOf(const char* Kind); }          // (SunsetCityDoors.cpp)

namespace SunsetAreas
{
	const int32 NumAreas = UE_ARRAY_COUNT(SunsetAreaData::Areas);
	const float DarkIn = 0.6f, DarkOut = 0.9f;                  // (seconds: the screen going dark, and coming back)
	const float LoadLongest = 120.f, ReadyLongest = 90.f, CityLongest = 45.f;          // (how long it stays dark at most: loading, getting ready, the city's ground)
	const double FromCity = 800000.0;                           // (each way from the middle of the map; Unreal takes away what goes beyond 1,048,576)
	const double CityWithin = 450000.0;
	const float Wade = 125.f, Deep = 150.f;                     // (how far down the ground goes under the sea for your feet, and where it is out of your depth)

	enum EPhase : int32 { Still = 0, GoingDark = 1, Loading = 2, Settling = 3, ComingBack = 4 };

	inline bool HasSea(const SunsetAreaData::FArea& Town) { return Town.Sea > -99999.f; }
	inline int64 FareOf(int32 Area) { return Area == 0 ? 40 : 60; }

	// The ground's height at a place in the town (its own cm), as it is drawn: each square cut from its first corner to the one opposite.
	float GroundZ(const SunsetAreaData::FArea& Town, double X, double Y)
	{
		const SunsetAreaData::FGroundGrid& G = Town.Ground;
		const double U = FMath::Clamp((X - G.X0) / G.Step, 0.0, double(G.NX) - 1.001), V = FMath::Clamp((Y - G.Y0) / G.Step, 0.0, double(G.NY) - 1.001);
		const int32 I = FMath::FloorToInt(U), J = FMath::FloorToInt(V);
		const double Fu = U - I, Fv = V - J;
		auto At = [&](int32 A, int32 B) { return double(G.H[B * G.NX + A]); };
		const double H00 = At(I, J), H11 = At(I + 1, J + 1);
		return float(Fu > Fv ? H00 + Fu * (At(I + 1, J) - H00) + Fv * (H11 - At(I + 1, J)) : H00 + Fv * (At(I, J + 1) - H00) + Fu * (H11 - At(I, J + 1)));
	}

	// How far off the sea is (cm), looking round in rings; 1e9 where there is none.
	float SeaAway(const SunsetAreaData::FArea& Town, double X, double Y)
	{
		if (!HasSea(Town)) return 1.0e9f;
		if (GroundZ(Town, X, Y) < Town.Sea) return 0.f;
		for (const double R : { 800.0, 1600.0, 3000.0, 5000.0, 8000.0 }) for (int32 k = 0; k < 8; ++k)
		{
			const double A = double(k) * PI / 4.0;
			if (GroundZ(Town, X + R * FMath::Cos(A), Y + R * FMath::Sin(A)) < Town.Sea) return float(R);
		}
		return 1.0e9f;
	}

	// A light or a piece of the sky of the world being played, and on.
	bool IsOn(const USceneComponent* C, const UWorld* W)
	{
		return C && !C->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && C->GetWorld() == W && C->IsRegistered() && C->IsVisible();
	}

	void SetFlag(UObject* On, const TCHAR* Name, bool bValue)
	{
		if (FBoolProperty* P = FindFProperty<FBoolProperty>(On->GetClass(), Name)) P->SetPropertyValue_InContainer(On, bValue);
	}

	// Every model a town uses, once each.
	void ModelsOf(const SunsetAreaData::FArea& Town, TSet<FString>& Out)
	{
		for (int32 i = 0; i < Town.NumPieces; ++i) Out.Add(SunsetRooms::Str(Town.Pieces[i]));
		for (int32 i = 0; i < Town.NumProps; ++i) Out.Add(SunsetRooms::Str(Town.Props[i].Model));
		for (int32 i = 0; i < Town.NumBobs; ++i) Out.Add(SunsetRooms::Str(Town.Bobs[i].Model));
		for (int32 i = 0; i < Town.NumSpins; ++i)
		{
			for (int32 k = 0; k < Town.Spins[i].NumParts; ++k) Out.Add(SunsetRooms::Str(Town.Spins[i].Parts[k]));
			for (int32 k = 0; k < Town.Spins[i].NumHang; ++k) Out.Add(SunsetRooms::Str(Town.Spins[i].Hang[k]));
		}
	}
}

// ------------------------------------------------------------------------------------------------------------------------ which towns there are

// Which towns came in when the game was set up: nearly all of a town's pieces, its ground among them, and the doors.
void ASunsetCityDirector::LoadAreas()
{
	AreaReady.Reset();
	for (int32 i = 0; i < SunsetAreas::NumAreas; ++i)
	{
		const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[i];
		int32 Have = 0;
		bool bLand = false;
		for (int32 p = 0; p < Town.NumPieces; ++p)
		{
			const FString Tok = SunsetRooms::Str(Town.Pieces[p]);
			if (!InteriorPaths.Contains(Tok)) continue;
			++Have;
			bLand |= Tok.EndsWith(TEXT("_ground_X"));
		}
		const bool bOk = bFronts && bLand && Have * 10 >= Town.NumPieces * 8;
		AreaReady.Add(bOk);
		if (InteriorPaths.Num() > 0)
			UE_LOG(LogTemp, Log, TEXT("Sunset City towns: %s, %d of %d pieces%s"), *SunsetRooms::Str(Town.Title), Have, Town.NumPieces, bOk ? TEXT("") : TEXT(" (left out)"));
	}
}

// The middle of a town in the world: off to a corner of the map (the one opposite, should the city itself be there), its ground a little above the
// city's streets.
FVector ASunsetCityDirector::AreaCentre(int32 Area) const
{
	const double Way = Area == 0 ? 1.0 : -1.0;
	FVector C(Way * SunsetAreas::FromCity, Way * SunsetAreas::FromCity, bHaveCity ? FMath::RoundToDouble(CityLoc.Z - 90.0) + 200.0 : 200.0);
	if (bHaveCity && FVector::Dist2D(C, CityLoc) < SunsetAreas::CityWithin) C.Y = -C.Y;
	return C;
}

// The town a place in the world is in, or -1.
int32 ASunsetCityDirector::AreaAt(const FVector& Where) const
{
	for (int32 i = 0; i < SunsetAreas::NumAreas; ++i)
	{
		const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[i];
		const FVector P = Where - AreaCentre(i);
		if (P.X > Town.X0 - 3000.f && P.X < Town.X1 + 3000.f && P.Y > Town.Y0 - 3000.f && P.Y < Town.Y1 + 3000.f) return i;
	}
	return -1;
}

// Ground that is under the sea of the town you are in (no police car or delivery goes there).
bool ASunsetCityDirector::UnderSea(const FVector& Where) const
{
	if (InArea < 0) return false;
	const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[InArea];
	return SunsetAreas::HasSea(Town) && Where.Z < AreaOrigin.Z + Town.Sea - 20.f;
}

// ------------------------------------------------------------------------------------------------------------------------ the taxi

// Where a taxi goes from here (-1: the city).
TArray<int32> ASunsetCityDirector::TaxiStops() const
{
	TArray<int32> Stops;
	if (InArea >= 0) Stops.Add(-1);
	for (int32 i = 0; i < SunsetAreas::NumAreas; ++i) if (i != InArea) Stops.Add(i);
	return Stops;
}

void ASunsetCityDirector::BuildTaxiMenu()
{
	for (const int32 Stop : TaxiStops())
	{
		if (Stop < 0)
		{
			Hud.MenuItems.Add(TEXT("Taxi: back to the city, where you got in"));
			Hud.MenuPrices.Add(TEXT("paid for"));
			Hud.MenuDim.Add(false);
			continue;
		}
		const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[Stop];
		const bool bCan = AreaReady.IsValidIndex(Stop) && AreaReady[Stop];
		Hud.MenuItems.Add(TEXT("Taxi: ") + SunsetRooms::Str(Town.Title) + TEXT(", ") + SunsetRooms::Str(Town.Blurb));
		Hud.MenuPrices.Add(bCan ? SunsetRooms::Cash(SunsetAreas::FareOf(Stop)) : FString(TEXT("not set up yet")));
		Hud.MenuDim.Add(!bCan || Money < SunsetAreas::FareOf(Stop));
	}
}

void ASunsetCityDirector::TaxiMenuChoose(int32 Which)
{
	const TArray<int32> Stops = TaxiStops();
	if (!Stops.IsValidIndex(Which)) return;
	const int32 To = Stops[Which];
	if (To >= 0 && !(AreaReady.IsValidIndex(To) && AreaReady[To]))
	{
		MenuMessage = TEXT("This town has not come in yet: close the game and double-click Sunset City to set it up.");
		return;
	}
	if (Job >= 0) { MenuMessage = TEXT("Finish the job you have, or give it up, first."); return; }
	if (Wanted > 0) { MenuMessage = TEXT("No taxi stops with the police after you: lose them first."); return; }
	if (InRoom >= 0 || DoorPhase != 0) { MenuMessage = TEXT("Go out to the street first."); return; }
	if (!bOnFoot || !Cast<ACharacter>(PlayerPawn.Get())) { MenuMessage = TEXT("Get out of the car first."); return; }
	if (To >= 0 && Money < SunsetAreas::FareOf(To)) { MenuMessage = TEXT("Not enough money."); return; }
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	CloseMenu(PC);
	if (To >= 0) AddMoney(-SunsetAreas::FareOf(To));
	TravelTo = To;
	TravelPhase = SunsetAreas::GoingDark;
	TravelTime = 0.f;
	Hud.Prompt.Empty();
	if (PC) PC->SetIgnoreMoveInput(true);
}

// The town's models loaded in the background; AreaAsked and AreaGot say how far that is.
void ASunsetCityDirector::WarmArea(int32 Area)
{
	TSet<FString> Want;
	SunsetAreas::ModelsOf(SunsetAreaData::Areas[Area], Want);
	AreaAsked = 0;
	AreaGot = 0;
	const int32 Ask = ++AreaAsk;
	TArray<TPair<FString, FString>> List;
	for (const FString& Key : Want)
	{
		const FString* Path = InteriorPaths.Find(Key);
		if (Path && !InteriorMeshes.Contains(Key)) List.Add(TPair<FString, FString>(Key, *Path));
	}
	AreaAsked = List.Num();
	for (const TPair<FString, FString>& One : List)
	{
		const FString Key = One.Key, Obj = One.Value;
		LoadPackageAsync(FPackageName::ObjectPathToPackageName(Obj), FLoadPackageAsyncDelegate::CreateWeakLambda(this,
			[this, Key, Obj, Ask](const FName&, UPackage*, EAsyncLoadingResult::Type Result)
			{
				if (Ask == AreaAsk) ++AreaGot;
				if (Result != EAsyncLoadingResult::Succeeded || InteriorMeshes.Contains(Key)) return;
				if (UStaticMesh* M = Cast<UStaticMesh>(FSoftObjectPath(Obj).ResolveObject())) InteriorMeshes.Add(Key, M);
			}));
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City towns: loading %d models for %s"), AreaAsked, *SunsetRooms::Str(SunsetAreaData::Areas[Area].Title));
}

// Whether there is ground to stand on there yet (the city comes back in pieces as you return to it).
bool ASunsetCityDirector::GroundThere(const FVector& Where) const
{
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetTownGround), false, this);
	if (PlayerPawn.Get()) Q.AddIgnoredActor(PlayerPawn.Get());
	FHitResult H;
	return GetWorld()->LineTraceSingleByObjectType(H, Where + FVector(0.0, 0.0, 60.0), Where - FVector(0.0, 0.0, 500.0), Obj, Q);
}

// The player held still in the air or let go.
void ASunsetCityDirector::HoldPlayer(bool bHold)
{
	const ACharacter* Ch = Cast<ACharacter>(PlayerPawn.Get());
	UCharacterMovementComponent* CM = Ch ? Ch->GetCharacterMovement() : nullptr;
	if (!CM) return;
	if (bHold) { CM->StopMovementImmediately(); CM->DisableMovement(); }
	else CM->SetMovementMode(MOVE_Walking);
}

// A taxi ride, behind the dark screen. (Nothing else runs until it comes back up: see Tick.)
void ASunsetCityDirector::UpdateTravel(APlayerController* PC, float Real)
{
	TravelTime += Real;
	Hud.Prompt.Empty();
	if (TravelPhase != SunsetAreas::ComingBack) { Hud.BigTime = 0.f; Hud.SmallTime -= Real; }
	const FString Where = TravelTo >= 0 ? SunsetRooms::Str(SunsetAreaData::Areas[TravelTo].Title) : FString(TEXT("the city"));
	auto Tell = [this](const FString& Text) { Hud.Small = Text; Hud.SmallTime = 0.5f; };
	auto Next = [this](int32 Phase) { TravelPhase = Phase; TravelTime = 0.f; };
	auto Half = [this]() { const ACharacter* Ch = Cast<ACharacter>(PlayerPawn.Get()); return Ch && Ch->GetCapsuleComponent() ? Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 92.f; };

	if (TravelPhase == SunsetAreas::GoingDark)
	{
		Hud.Fade = FMath::Clamp(TravelTime / SunsetAreas::DarkIn, 0.f, 1.f);
		if (TravelTime < SunsetAreas::DarkIn) return;
		if (!Cast<ACharacter>(PlayerPawn.Get()) || !bOnFoot) { Next(SunsetAreas::ComingBack); TravelTo = InArea; return; }          // (into a car at the last moment)
		ReleaseHostage(true);
		if (InArea < 0)
		{
			BackLoc = PlayerLoc;
			BackYaw = float(PlayerPawn->GetActorRotation().Yaw);
			if (!bHaveCity) { bHaveCity = true; CityLoc = PlayerLoc; CityRot = FRotator(0.f, BackYaw, 0.f); }
			// (the sun as it is over the city, in case it does not shine this far out)
			for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
			{
				if (!SunsetAreas::IsOn(*It, GetWorld()) || It->Intensity <= SunKept.X) continue;
				SunKept = FVector(It->Intensity, It->GetComponentRotation().Pitch, It->GetComponentRotation().Yaw);
				SunColour = It->GetLightColor();
			}
		}
		HoldPlayer(true);
		if (TravelTo >= 0) { WarmArea(TravelTo); Next(SunsetAreas::Loading); return; }
		LeaveArea();
		MovePlayer(PC, BackLoc, BackYaw);
		Next(SunsetAreas::Settling);
		return;
	}
	if (TravelPhase == SunsetAreas::Loading)
	{
		Hud.Fade = 1.f;
		if (AreaGot < AreaAsked && TravelTime < SunsetAreas::LoadLongest)
		{
			Tell(FString::Printf(TEXT("A taxi to %s: %d%%"), *Where, FMath::RoundToInt(100.f * float(AreaGot) / float(FMath::Max(1, AreaAsked)))));
			return;
		}
		LeaveArea();
		if (!BuildArea(TravelTo))
		{
			Note(TEXT("The road to ") + Where + TEXT(" is closed today."));
			TravelTo = -1;
			MovePlayer(PC, BackLoc, BackYaw);
			Next(SunsetAreas::Settling);
			return;
		}
		const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[TravelTo];
		MovePlayer(PC, AreaOrigin + FVector(Town.SpawnX, Town.SpawnY, Town.SpawnZ + Half() + 3.f), Town.SpawnYaw);
		HoldPlayer(true);
		Next(SunsetAreas::Settling);
		return;
	}
	if (TravelPhase == SunsetAreas::Settling)
	{
		Hud.Fade = 1.f;
		if (TravelTime < 1.5f) return;
		if (TravelTo >= 0)
		{
			// (the first time, Unreal gets the town's materials and textures ready for the graphics card: grey checkerboards until then)
			const int32 Left = RoomStillBuilding();
			if (Left > 0 && TravelTime < SunsetAreas::ReadyLongest) { Tell(FString::Printf(TEXT("Getting %s ready (only the first time): %d to go"), *Where, Left)); return; }
			HideCityThere();
			EnsureSun();
			PutOutTown();
		}
		else if ((TravelTime < 3.f || !GroundThere(BackLoc)) && TravelTime < SunsetAreas::CityLongest) { Tell(TEXT("Back to the city")); return; }
		HoldPlayer(false);
		Trail.Reset();
		bHaveGround = false;
		Next(SunsetAreas::ComingBack);
		if (TravelTo >= 0)
		{
			FString Blurb = SunsetRooms::Str(SunsetAreaData::Areas[TravelTo].Blurb);
			if (Blurb.Len() > 0) Blurb[0] = FChar::ToUpper(Blurb[0]);
			Say(Where, Blurb + TEXT(".  ") + Controls.Label(ESunsetAct::Jobs) + TEXT(": the taxi back"));
		}
		else Say(TEXT("SUNSET CITY"), TEXT("Back where you got in"));
		return;
	}
	Hud.Fade = FMath::Clamp(1.f - TravelTime / SunsetAreas::DarkOut, 0.f, 1.f);
	if (TravelTime < SunsetAreas::DarkOut) return;
	TravelPhase = SunsetAreas::Still;
	Hud.Fade = 0.f;
	if (PC) PC->ResetIgnoreMoveInput();
}

// ------------------------------------------------------------------------------------------------------------------------ building a town

bool ASunsetCityDirector::BuildArea(int32 Area)
{
	const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[Area];
	AreaOrigin = AreaCentre(Area);
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags |= RF_Transient;
	AActor* A = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform(AreaOrigin), SP);
	if (!A) return false;
	AreaActor = A;
	USceneComponent* Root = NewObject<USceneComponent>(A, TEXT("Town"));
	Root->SetMobility(EComponentMobility::Static);
	Root->SetRelativeLocation(AreaOrigin);
	A->SetRootComponent(Root);
	Root->RegisterComponent();
	auto Put = [Root](USceneComponent* C, EComponentMobility::Type Mobility)
	{
		C->SetMobility(Mobility);
		C->SetupAttachment(Root);
		C->RegisterComponent();
	};
	auto Plainly = [](UPrimitiveComponent* C)
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
	};
	TArray<UStaticMeshComponent*> Parts;
	auto One = [&](const char* Token, const FVector& At, float Yaw, float Scale) -> UStaticMeshComponent*
	{
		UStaticMesh* M = RoomMesh(Token);
		if (!M) return nullptr;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetStaticMesh(M);
		C->SetRelativeLocationAndRotation(At, FRotator(0.f, Yaw, 0.f));
		C->SetRelativeScale3D(FVector(Scale));
		Plainly(C);
		Put(C, EComponentMobility::Movable);
		Parts.Add(C);
		return C;
	};

	// the ground, the streets and the buildings: one mesh each, in the town's own frame
	int32 Pieces = 0;
	for (int32 i = 0; i < Town.NumPieces; ++i)
	{
		UStaticMeshComponent* C = One(Town.Pieces[i], FVector::ZeroVector, 0.f, 1.f);
		if (!C) continue;
		++Pieces;
		const FString Tok = SunsetRooms::Str(Town.Pieces[i]);
		const bool bSea = Tok.EndsWith(TEXT("_sea_X"));
		if (bSea || Tok.EndsWith(TEXT("_far_X")) || Tok.EndsWith(TEXT("_wires_X")) || Tok.EndsWith(TEXT("_lines_X")) || Tok.EndsWith(TEXT("_wet_X"))) C->SetCastShadow(false);
		if (!bSea) continue;
		C->bAffectDistanceFieldLighting = false;
		C->bAffectDynamicIndirectLighting = false;
		const FString* Path = InteriorPaths.Find(FString::Printf(TEXT("SCX_sea_%s_X"), *SunsetRooms::Str(Town.Kind)));
		UMaterialInterface* Water = Path ? LoadObject<UMaterialInterface>(nullptr, **Path) : nullptr;
		if (!Water) { UE_LOG(LogTemp, Warning, TEXT("Sunset City towns: the sea's own material is not there")); continue; }
		for (int32 Slot = 0; Slot < C->GetNumMaterials(); ++Slot) C->SetMaterial(Slot, Water);
		C->MarkRenderStateDirty();
	}
	if (Pieces * 10 < Town.NumPieces * 7)
	{
		UE_LOG(LogTemp, Warning, TEXT("Sunset City towns: only %d of %d pieces of %s are there"), Pieces, Town.NumPieces, *SunsetRooms::Str(Town.Title));
		A->Destroy();
		AreaActor = nullptr;
		return false;
	}

	// what stands about: one set of copies for each model, small things drawn only near you
	TMap<FString, UInstancedStaticMeshComponent*> Sets;
	for (int32 i = 0; i < Town.NumProps; ++i)
	{
		const SunsetAreaData::FProp& P = Town.Props[i];
		UStaticMesh* M = RoomMesh(P.Model);
		if (!M) continue;
		UInstancedStaticMeshComponent*& I = Sets.FindOrAdd(SunsetRooms::Str(P.Model));
		if (!I)
		{
			I = NewObject<UInstancedStaticMeshComponent>(A);
			I->SetStaticMesh(M);
			Plainly(I);
			const float Size = float(M->GetBounds().SphereRadius);
			const int32 Far = FMath::RoundToInt(FMath::Clamp(Size * 130.f, 6000.f, 60000.f));
			if (Size < 1500.f) I->SetCullDistances(FMath::RoundToInt(0.85f * float(Far)), Far);
			if (Size < 45.f) I->SetCastShadow(false);
			Parts.Add(I);
		}
		I->AddInstance(FTransform(FRotator(0.f, P.Yaw, 0.f), FVector(P.X, P.Y, P.Z), FVector(P.SX, P.SY, P.SZ)));
	}
	for (const TPair<FString, UInstancedStaticMeshComponent*>& Set : Sets) Put(Set.Value, EComponentMobility::Movable);

	// what turns, and what floats
	Turning.Reset();
	for (int32 i = 0; i < Town.NumSpins; ++i)
	{
		const SunsetAreaData::FSpin& S = Town.Spins[i];
		FSunsetTurning& T = Turning.AddDefaulted_GetRef();
		T.At = FVector(S.X, S.Y, S.Z);
		T.Speed = S.Speed;
		T.Radius = S.Radius;
		for (int32 k = 0; k < S.NumParts; ++k) if (UStaticMeshComponent* C = One(S.Parts[k], T.At, 0.f, 1.f)) T.Parts.Add(C);
		for (int32 k = 0; k < S.Count && S.NumHang > 0; ++k) T.Hung.Add(One(S.Hang[k % S.NumHang], T.At, 0.f, 1.f));
	}
	Floating.Reset();
	for (int32 i = 0; i < Town.NumBobs; ++i)
	{
		const SunsetAreaData::FBob& B = Town.Bobs[i];
		FSunsetFloating F;
		F.At = FVector(B.X, B.Y, B.Z);
		F.Yaw = FMath::Fmod(B.Yaw, 360.f);
		F.Part = One(B.Model, F.At, F.Yaw, B.Scale);
		if (F.Part.IsValid()) Floating.Add(F);
	}
	PaintPlain(Parts, Town.Name);

	// the ground you walk and drive on: the same grid, and the slopes between levels. (Under the sea it goes no deeper than your chest.)
	{
		const SunsetAreaData::FGroundGrid& G = Town.Ground;
		const float Lowest = SunsetAreas::HasSea(Town) ? Town.Sea - SunsetAreas::Wade : -1.0e6f;
		TArray<FVector> Points;
		TArray<int32> Corners;
		Points.Reserve(G.NX * G.NY + 4 * Town.NumRamps);
		Corners.Reserve(6 * (G.NX - 1) * (G.NY - 1) + 12 * Town.NumRamps);
		for (int32 y = 0; y < G.NY; ++y) for (int32 x = 0; x < G.NX; ++x)
			Points.Add(FVector(G.X0 + G.Step * float(x), G.Y0 + G.Step * float(y), FMath::Max(float(G.H[y * G.NX + x]), Lowest)));
		for (int32 y = 0; y + 1 < G.NY; ++y) for (int32 x = 0; x + 1 < G.NX; ++x)
		{
			const int32 P00 = y * G.NX + x, P10 = P00 + 1, P01 = P00 + G.NX, P11 = P01 + 1;
			for (const int32 C : { P00, P11, P10, P00, P01, P11 }) Corners.Add(C);
		}
		for (int32 i = 0; i < Town.NumRamps; ++i)
		{
			const float* P = Town.Ramps[i].P;
			const int32 First = Points.Num();
			for (int32 k = 0; k < 4; ++k) Points.Add(FVector(P[3 * k], P[3 * k + 1], P[3 * k + 2]));
			for (const int32 C : { 0, 1, 2, 0, 2, 3, 0, 2, 1, 0, 3, 2 }) Corners.Add(First + C);          // (both sides)
		}
		UProceduralMeshComponent* Land = NewObject<UProceduralMeshComponent>(A);
		Land->bUseAsyncCooking = false;
		Land->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Land->SetCanEverAffectNavigation(false);
		Land->SetHiddenInGame(true);
		Land->SetCastShadow(false);
		Put(Land, EComponentMobility::Static);
		Land->CreateMeshSection_LinearColor(0, Points, Corners, TArray<FVector>(), TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), true);
	}

	// what stops you: walls (the camera too), what stands about (not the camera), and the town's edges (nothing but you, on foot or in a car)
	for (int32 i = 0; i < Town.NumBlocks; ++i)
	{
		const SunsetAreaData::FBlock& B = Town.Blocks[i];
		const FVector Lo(B.X0, B.Y0, B.Z0), Hi(B.X1, B.Y1, B.Z1);
		UBoxComponent* C = NewObject<UBoxComponent>(A);
		C->SetBoxExtent(((Hi - Lo) * 0.5).ComponentMax(FVector(1.0)), false);
		C->SetRelativeLocation((Lo + Hi) * 0.5);
		C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		if (B.Kind >= 1) C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		if (B.Kind == 2) C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		C->SetCanEverAffectNavigation(false);
		C->SetHiddenInGame(true);
		Put(C, EComponentMobility::Static);
	}

	for (int32 i = 0; i < Town.NumSigns; ++i)
	{
		const SunsetAreaData::FSign& S = Town.Signs[i];
		UTextRenderComponent* T = NewObject<UTextRenderComponent>(A);
		T->SetText(FText::FromString(SunsetRooms::Str(S.Text)));
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetWorldSize(S.Size);
		T->SetTextRenderColor(FColor(uint8(S.R), uint8(S.G), uint8(S.B)));
		T->SetRelativeLocationAndRotation(FVector(S.X, S.Y, S.Z), FRotator(0.f, S.Yaw, 0.f));
		T->SetCastShadow(false);
		Plainly(T);
		Put(T, EComponentMobility::Movable);
	}

	// the lamps: on when it is getting dark
	MeasureDaylight();
	TownLamps.Reset();
	for (int32 i = 0; i < Town.NumLamps; ++i)
	{
		const SunsetAreaData::FLamp& L = Town.Lamps[i];
		ULocalLightComponent* C = nullptr;
		if (L.Type == 2)
		{
			URectLightComponent* Rc = NewObject<URectLightComponent>(A);
			Rc->SetSourceWidth(FMath::Max(1.f, L.W));
			Rc->SetSourceHeight(FMath::Max(1.f, L.H));
			C = Rc;
		}
		else
		{
			UPointLightComponent* P = NewObject<UPointLightComponent>(A);
			P->SetSourceRadius(8.f);
			C = P;
		}
		C->SetRelativeLocationAndRotation(FVector(L.X, L.Y, L.Z), FRotator(L.Pitch, L.Yaw, 0.f));
		C->SetIntensityUnits(ELightUnits::Lumens);
		C->SetIntensity(L.Lumens);
		C->SetAttenuationRadius(L.Reach);
		C->SetUseTemperature(true);
		C->SetTemperature(L.Kelvin);
		C->SetCastShadows(false);
		C->SetVisibility(Daylight < 0.35f);
		Put(C, EComponentMobility::Movable);
		TownLamps.Add(C);
	}

	TownAir = NewObject<USunsetCitySynth>(A);
	TownAir->Setup(false, false, 0.f);
	TownAir->SetupAttachment(Root);
	TownAir->RegisterComponent();
	TownAir->Start();

	// its doors in place of the city's (which are kept for when you go back), and what was taken behind them before
	ClearRoom();
	for (int32 i = 0; i < Doors.Num(); ++i) TakeDownFront(i);
	if (bDoorsChanged) { bDoorsChanged = false; SaveDoors(); }
	CityDoors = MoveTemp(Doors);
	Doors.Reset();
	const int32 Narrow = SunsetDoors::FrontOf("narrow");
	for (int32 i = 0; i < Town.NumDoors; ++i)
	{
		const SunsetAreaData::FDoor& D = Town.Doors[i];
		FSunsetFront N;
		N.At = AreaOrigin + FVector(D.X, D.Y, D.Z);
		N.Yaw = D.Yaw;
		N.Seed = SunsetDoorPath::SeedOf(N.At.X, N.At.Y);
		N.Front = SunsetDoors::FrontOf(D.Front);
		if (!FrontReady.IsValidIndex(N.Front) || !FrontReady[N.Front]) N.Front = Narrow;
		N.Place = SunsetRooms::House;
		for (int32 k = 0; k < SunsetRooms::NumPlaces; ++k) if (SunsetRooms::Is(SunsetRooms::KindOf(k), D.Kind)) N.Place = k;
		if (const FSunsetFront* Was = TownDoors.Find(1000 * Area + i)) { N.Taken = Was->Taken; N.RobbedAt = Was->RobbedAt; }
		Doors.Add(N);
	}
	DoorIndex = -1;
	PendingDoor = -1;
	bLeafShuts = false;
	LeafOpen = 0.f;
	NearDoorFor = 0.f;

	InArea = Area;
	WashTime = -1.f;
	DryFor = 0.f;
	DryNow = DryBefore = AreaOrigin + FVector(Town.SpawnX, Town.SpawnY, Town.SpawnZ + 95.f);
	DryYaw = Town.SpawnYaw;
	TownIn = 0.f;
	A->PrestreamTextures(10.f, true);
	UE_LOG(LogTemp, Log, TEXT("Sunset City towns: %s at %s: %d of %d pieces, %d kinds of thing, %d doors"), *SunsetRooms::Str(Town.Title), *AreaOrigin.ToCompactString(),
		Pieces, Town.NumPieces, Sets.Num(), Doors.Num());
	return true;
}

// Out of a town: it goes, with everything in it, and the city's doors are back.
void ASunsetCityDirector::LeaveArea()
{
	if (InArea < 0) return;
	ClearRoom();
	for (int32 i = 0; i < Doors.Num(); ++i)
	{
		TakeDownFront(i);
		if (Doors[i].Taken != 0) TownDoors.Add(1000 * InArea + i, Doors[i]); else TownDoors.Remove(1000 * InArea + i);
	}
	Doors = MoveTemp(CityDoors);
	CityDoors.Reset();
	bDoorsChanged = false;
	DoorIndex = -1;
	PendingDoor = -1;
	bLeafShuts = false;
	LeafOpen = 0.f;
	for (const TWeakObjectPtr<AActor>& T : TownThings) if (T.IsValid() && T.Get() != PlayerPawn.Get()) T->Destroy();
	TownThings.Reset();
	Towners.Reset();
	Turning.Reset();
	Floating.Reset();
	TownLamps.Reset();
	for (const TWeakObjectPtr<USceneComponent>& C : TownHid) if (C.IsValid()) C->SetHiddenInGame(false);
	TownHid.Reset();
	if (IsValid(TownAir)) TownAir->Stop();
	TownAir = nullptr;
	if (IsValid(AreaActor)) AreaActor->Destroy();
	AreaActor = nullptr;
	InArea = -1;
	WashTime = -1.f;
	bWaypoint = false;
}

// Anything of the city's that reaches into the town (a far hill, a distant block) is hidden while you are there. Not what is as big as a sky.
void ASunsetCityDirector::HideCityThere()
{
	if (InArea < 0) return;
	const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[InArea];
	const FBox Land(AreaOrigin + FVector(Town.X0, Town.Y0, -3000.0), AreaOrigin + FVector(Town.X1, Town.Y1, 12000.0));
	const AActor* Own = AreaActor.Get();
	int32 Big = 0;
	FString Names;
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		UStaticMeshComponent* C = *It;
		if (!SunsetAreas::IsOn(C, GetWorld()) || !C->GetStaticMesh() || !C->Bounds.GetBox().Intersect(Land)) continue;
		const AActor* Of = C->GetOwner();
		if (!Of || Of == Own || Of == this || Of == PlayerPawn.Get() || Cast<APawn>(Of) || TownThings.Contains(TWeakObjectPtr<AActor>(C->GetOwner()))) continue;
		if (C->Bounds.SphereRadius > 300000.0) { ++Big; continue; }
		if (TownHid.Num() < 8) Names += TEXT(" ") + C->GetStaticMesh()->GetName();
		C->SetHiddenInGame(true);
		TownHid.Add(C);
	}
	if (TownHid.Num() > 0 || Big > 0) UE_LOG(LogTemp, Log, TEXT("Sunset City towns: %d things of the city's reached into the town and are hidden (%d too big to):%s"), TownHid.Num(), Big, *Names);
}

// The city's own sun and sky light the towns too. Should they not be there this far out, a sun like the city's, and a sky.
void ASunsetCityDirector::EnsureSun()
{
	UWorld* W = GetWorld();
	bool bSun = false, bSky = false, bAir = false;
	for (TObjectIterator<UDirectionalLightComponent> It; It; ++It) bSun |= SunsetAreas::IsOn(*It, W);
	for (TObjectIterator<USkyLightComponent> It; It; ++It) bSky |= SunsetAreas::IsOn(*It, W);
	for (TObjectIterator<USkyAtmosphereComponent> It; It; ++It) bAir |= SunsetAreas::IsOn(*It, W);
	AActor* A = AreaActor.Get();
	if (!IsValid(A) || (bSun && bSky)) return;
	UE_LOG(LogTemp, Warning, TEXT("Sunset City towns: the city's %s not shining out here, so the town has its own"), bSun ? TEXT("sky light is") : TEXT("sun is"));
	auto Put = [A](USceneComponent* C)
	{
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(A->GetRootComponent());
		C->RegisterComponent();
	};
	if (!bSun)
	{
		UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(A);
		SunsetAreas::SetFlag(Sun, TEXT("bAtmosphereSunLight"), true);
		Sun->SetRelativeRotation(SunKept.X > 0.0 ? FRotator(SunKept.Y, SunKept.Z, 0.0) : FRotator(-35.0, 140.0, 0.0));
		Sun->SetIntensity(SunKept.X > 0.0 ? float(SunKept.X) : 10.f);
		if (SunKept.X > 0.0) Sun->SetLightColor(SunColour);
		Put(Sun);
		if (!bAir) Put(NewObject<USkyAtmosphereComponent>(A));
	}
	if (!bSky)
	{
		USkyLightComponent* Dome = NewObject<USkyLightComponent>(A);
		SunsetAreas::SetFlag(Dome, TEXT("bRealTimeCapture"), true);
		Put(Dome);
	}
}

// ------------------------------------------------------------------------------------------------------------------------ who and what is about

// The parked cars and the people walking about, once there is ground for them.
void ASunsetCityDirector::PutOutTown()
{
	if (InArea < 0) return;
	const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[InArea];
	if (!bSearched) FindPoliceCars();          // (City Sample's cars: any of them will do here)
	int32 Cars = 0;
	for (int32 i = 0; i < Town.NumCars && PoliceCarClasses.Num() > 0; ++i)
	{
		const SunsetAreaData::FCarSpot& S = Town.Cars[i];
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		SP.ObjectFlags |= RF_Transient;
		APawn* Car = GetWorld()->SpawnActor<APawn>(PoliceCarClasses[i % PoliceCarClasses.Num()], AreaOrigin + FVector(S.X, S.Y, S.Z + 55.f), FRotator(0.f, S.Yaw, 0.f), SP);
		if (!Car) continue;
		TownThings.Add(Car);
		++Cars;
	}
	const int32 Want = FMath::Clamp(CVarScTownPeople.GetValueOnGameThread(), 0, 24);
	for (int32 i = 0; i < Want; ++i) AddTowner(false);
	UE_LOG(LogTemp, Log, TEXT("Sunset City towns: %d cars parked, %d people about%s"), Cars, Towners.Num(),
		Towners.Num() == 0 && Want > 0 ? TEXT(" (no one has been seen in the city's streets yet whose looks they could have)") : TEXT(""));
}

// Someone walking one of the town's rounds. bUnseen: only out of the player's sight.
bool ASunsetCityDirector::AddTowner(bool bUnseen)
{
	const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[InArea];
	// (every other one of the game's own people, whoever of them is not about already)
	TArray<USunsetLook*> Worn;
	for (const FSunsetTowner& T : Towners)
	{
		const int32 Who = WhoIs(T.Body.Get());
		if (Who >= 0) for (const TPair<int32, TObjectPtr<USunsetLook>>& P : MadeLooks) if (P.Value && P.Value->Member == Who) { Worn.Add(P.Value); break; }
	}
	bool bComing = false;
	USunsetLook* Look = Towners.Num() % 2 == 0 ? PickMade(SunsetCast::Folk, uint32(FMath::Rand()), Worn, bComing) : nullptr;
	if (!Look) Look = PickLook();
	if (!Look || Town.NumWalks == 0) return false;
	for (int32 Try = 0; Try < 6; ++Try)
	{
		const int32 Round = Try == 0 ? Towners.Num() % Town.NumWalks : FMath::RandRange(0, Town.NumWalks - 1);
		const SunsetAreaData::FWalk& Path = Town.Walks[Round];
		const int32 K = FMath::RandRange(0, Path.Num - 1), N = (K + 1) % Path.Num;
		const FVector From(Path.At[3 * K], Path.At[3 * K + 1], Path.At[3 * K + 2]), To(Path.At[3 * N], Path.At[3 * N + 1], Path.At[3 * N + 2]);
		FVector Feet = AreaOrigin + FMath::Lerp(From, To, double(FMath::FRandRange(0.1f, 0.9f)));
		if (bUnseen && (FVector::Dist2D(Feet, PlayerLoc) < 5000.0 || OnCamera(Feet + FVector(0, 0, 90)))) continue;
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetTowner), false, this);
		if (!GetWorld()->LineTraceSingleByChannel(H, Feet + FVector(0, 0, 160), Feet - FVector(0, 0, 160), ECC_Visibility, Q)) continue;
		Feet.Z = H.ImpactPoint.Z;
		const bool bForward = FMath::RandBool();
		ACharacter* Body = SpawnPerson(Feet, float((bForward ? To - From : From - To).Rotation().Yaw), Look, TEXT("SunsetTowner"), false);
		if (!Body) continue;
		FSunsetTowner& T = Towners.AddDefaulted_GetRef();
		T.Body = Body;
		T.Round = Round;
		T.Way = bForward ? 1 : -1;
		T.Corner = bForward ? N : K;
		T.Speed = FMath::FRandRange(115.f, 165.f);
		TownThings.Add(Body);
		return true;
	}
	return false;
}

// Round and round their walk, stopping now and then to look about; away from a fight or shooting.
void ASunsetCityDirector::UpdateTowners(float Dt)
{
	const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[InArea];
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 i = Towners.Num() - 1; i >= 0; --i)
	{
		FSunsetTowner& T = Towners[i];
		ACharacter* B = T.Body.Get();
		if (!IsValid(B)) { Towners.RemoveAt(i); continue; }
		if (Hostage.Get() == B) continue;
		if (const FSunsetBody* Theirs = BodyFor(B); Theirs && Theirs->bRises && (Theirs->IsDown() || Theirs->Mind != SunsetHurt::Calm)) continue;          // (hurt, in a fight or running: SunsetCityFight.cpp)
		bool bDown = false, bFights = false;
		for (const FSunsetPerson& P : People) if (P.Actor.Get() == B) { bDown = P.bDown; bFights = P.bFighting; }
		if (bDown) { Towners.RemoveAt(i); continue; }          // (they lie where they fell)
		UCharacterMovementComponent* CM = B->GetCharacterMovement();
		if (bFights || !CM) continue;
		if (CM->MovementMode == MOVE_None) CM->SetMovementMode(MOVE_Walking);          // (they stood to fight, or were let go)

		const FVector L = B->GetActorLocation();
		FVector To;
		float Speed = T.Speed;
		if (Now - FightNear < 9.0 && FVector::Dist(L, FightAt) < 3200.0) { To = L + (L - FightAt).GetSafeNormal2D() * 1500.0; Speed = 470.f; }
		else
		{
			const SunsetAreaData::FWalk& Path = Town.Walks[T.Round];
			To = AreaOrigin + FVector(Path.At[3 * T.Corner], Path.At[3 * T.Corner + 1], Path.At[3 * T.Corner + 2]);
			if (FVector::Dist2D(L, To) < 130.0)
			{
				T.Corner = (T.Corner + T.Way + Path.Num) % Path.Num;
				if (FMath::FRand() < 0.35f) T.Pause = FMath::FRandRange(2.f, 7.f);
			}
			if (T.Pause > 0.f) { T.Pause -= Dt; continue; }
		}
		FVector Dir = (To - L).GetSafeNormal2D();
		const FVector Rt = FVector::CrossProduct(FVector::UpVector, Dir);
		T.Feel -= Dt;
		if (T.Feel <= 0.f)
		{
			// (what is ahead, a few times a second: round it on the side with more room)
			T.Feel = 0.15f;
			T.Turn = 0.f;
			auto Free = [&](const FVector& Way)
			{
				FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetTownerFeeler), false, B);
				Q.AddIgnoredActor(this);
				FHitResult H;
				const FVector Knee = L - FVector(0, 0, 45);
				return GetWorld()->LineTraceSingleByChannel(H, Knee, Knee + Way * 170.f, ECC_Visibility, Q) ? H.Distance / 170.f : 1.f;
			};
			const float F0 = Free(Dir);
			if (F0 < 1.f) T.Turn = (Free((Dir + Rt).GetSafeNormal()) >= Free((Dir - Rt).GetSafeNormal()) ? 1.6f : -1.6f) * (1.f - F0);
		}
		if (B->GetVelocity().Size2D() < 35.f) T.Stuck += Dt; else T.Stuck = FMath::Max(0.f, T.Stuck - Dt);
		if (T.Stuck > 1.5f) { T.Stuck = 0.f; T.Aside = 1.2f; T.AsideWay = FMath::RandBool() ? 1.f : -1.f; }
		if (T.Aside > 0.f) { T.Aside -= Dt; Dir = (Dir * 0.2f + Rt * T.AsideWay).GetSafeNormal(); }
		else if (T.Turn != 0.f) Dir = (Dir + Rt * T.Turn).GetSafeNormal();
		CM->MaxWalkSpeed = PaceOf(B, Speed);
		B->AddMovementInput(Dir, 1.f);
	}
}

// ------------------------------------------------------------------------------------------------------------------------ every frame in a town

void ASunsetCityDirector::UpdateArea(APlayerController* PC, float Dt, float Real)
{
	if (InArea < 0) return;
	const SunsetAreaData::FArea& Town = SunsetAreaData::Areas[InArea];
	const bool bInside = InRoom >= 0 || DoorPhase != 0;
	const FVector Here = PlayerLoc - AreaOrigin;

	// now and then: the lamps, how loud the sea is, and someone new for those who are gone
	TownIn -= Real;
	if (TownIn <= 0.f)
	{
		TownIn = 1.f;
		if (IsValid(TownAir))
		{
			const float Away = SunsetAreas::SeaAway(Town, Here.X, Here.Y);
			if (SunsetAreas::HasSea(Town)) TownAir->SetAir(1, 0.55f * FMath::Clamp(1.f - Away / 9500.f, 0.12f, 1.f));
			else TownAir->SetAir(2, 0.3f);
		}
		if (!bInside)
		{
			MeasureDaylight();
			for (const TWeakObjectPtr<USceneComponent>& L : TownLamps) if (L.IsValid() && L->IsVisible() != (Daylight < 0.35f)) L->SetVisibility(Daylight < 0.35f);
			TownNew += 1.f;
			if (TownNew > 12.f)
			{
				TownNew = 0.f;
				if (Towners.Num() < FMath::Clamp(CVarScTownPeople.GetValueOnGameThread(), 0, 24)) AddTowner(true);
				for (int32 i = TownThings.Num() - 1; i >= 0; --i)
				{
					// (the ones who fell, once you are gone from there)
					AActor* Gone = TownThings[i].Get();
					if (!Gone) { TownThings.RemoveAt(i); continue; }
					if (!Gone->Tags.Contains(TEXT("SunsetTowner")) || FVector::Dist2D(Gone->GetActorLocation(), PlayerLoc) < 6000.0 || OnCamera(Gone->GetActorLocation())) continue;
					bool bWalks = Hostage.Get() == Gone;
					for (const FSunsetTowner& T : Towners) bWalks |= T.Body.Get() == Gone;
					if (!bWalks) { Gone->Destroy(); TownThings.RemoveAt(i); }
				}
			}
		}
	}
	if (bInside) return;

	const double Now = GetWorld()->GetTimeSeconds();
	for (FSunsetTurning& T : Turning)
	{
		T.Angle = FMath::Fmod(T.Angle + T.Speed * Dt, 360.f);
		const FQuat Q(FVector(1.0, 0.0, 0.0), FMath::DegreesToRadians(double(T.Angle)));
		for (const TWeakObjectPtr<UStaticMeshComponent>& P : T.Parts) if (P.IsValid()) P->SetRelativeRotation(Q);
		for (int32 k = 0; k < T.Hung.Num(); ++k)
		{
			// (hung from the rim: round with it, but upright)
			if (!T.Hung[k].IsValid()) continue;
			const double Ang = 2.0 * PI * double(k) / double(T.Hung.Num());
			T.Hung[k]->SetRelativeLocation(T.At + Q.RotateVector(FVector(0.0, FMath::Cos(Ang), FMath::Sin(Ang)) * T.Radius));
		}
	}
	for (int32 i = 0; i < Floating.Num(); ++i)
	{
		const FSunsetFloating& F = Floating[i];
		if (!F.Part.IsValid() || FVector::DistSquared2D(F.At, Here) > 4.0e8) continue;
		const double A = Now * 0.9 + 1.7 * double(i);
		F.Part->SetRelativeLocationAndRotation(F.At + FVector(0.0, 0.0, 9.0 * FMath::Sin(A)), FRotator(1.4 * FMath::Sin(0.8 * A + 1.0), double(F.Yaw), 2.2 * FMath::Sin(0.63 * A)));
	}
	UpdateTowners(Dt);

	// out of your depth, off the pier, or through the ground somehow: back to where you last stood dry
	APawn* Me = PlayerPawn.Get();
	if (!Me || bOtherPawn || SlowMo > 0.f || CustodyKind != 0) return;
	const ACharacter* Ch = Cast<ACharacter>(Me);
	const float Feet = float(Here.Z) - (Ch && Ch->GetCapsuleComponent() ? Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 40.f);
	if (WashTime < 0.f)
	{
		const bool bDeep = SunsetAreas::HasSea(Town) && Feet < Town.Sea - 90.f && SunsetAreas::GroundZ(Town, Here.X, Here.Y) < Town.Sea - SunsetAreas::Deep;
		if (bDeep || Feet < -1600.f) { WashTime = 0.f; bWashed = false; Note(bDeep ? TEXT("Too deep: you swim back") : TEXT("Back on your feet")); }
		else if (!SunsetAreas::HasSea(Town) || Feet > Town.Sea + 25.f)
		{
			const bool bStands = Ch ? (Ch->GetCharacterMovement() && Ch->GetCharacterMovement()->IsMovingOnGround()) : FMath::Abs(PlayerVel.Z) < 60.0;
			DryFor += Real;
			if (bStands && DryFor > 0.7f) { DryFor = 0.f; DryBefore = DryNow; DryNow = PlayerLoc; DryYaw = float(Me->GetActorRotation().Yaw); }
		}
		return;
	}
	WashTime += Real;
	Hud.Fade = FMath::Max(Hud.Fade, WashTime < 0.4f ? WashTime / 0.4f : FMath::Clamp(1.f - (WashTime - 0.6f) / 0.6f, 0.f, 1.f));
	if (WashTime >= 0.4f && !bWashed)
	{
		bWashed = true;
		const FVector Back = DryBefore + FVector(0, 0, 5);
		if (Ch) MovePlayer(PC, Back, DryYaw);
		else Me->SetActorLocationAndRotation(Back + FVector(0, 0, 40), FRotator(0.f, DryYaw, 0.f), false, nullptr, ETeleportType::ResetPhysics);
	}
	if (WashTime > 1.2f) WashTime = -1.f;
}
