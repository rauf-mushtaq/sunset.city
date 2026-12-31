// The street: the shop, jobs, the radar and its waypoint, the car radio, and the controller's vibration.
//
//   The shop: walk up to a shop front with your fists (no gun out) and press E (the hold-up key): rounds, grenades, body armour and a first
//     aid kit, over the paused game. With a gun out, the same key holds the place up instead.
//   Jobs and the taxi (J, the phone). A taxi takes you to the towns outside the city and back (SunsetCityAreas.cpp). Jobs: one at a time, for money. Two hold-ups in five minutes; get three stars and lose them; take down a marked, armed
//     person nearby; get a car to a marked spot in three minutes. Busted or wasted, and the job is off.
//   Find a place (J, the first line): the nearest bank, jeweller's, shop... of those the streets round you have, marked on the radar. The radar
//     shows the near ones by a letter too.
//   The radar (bottom left): the police cars (flashing), officers on foot, armed people fighting you, the job's mark, the waypoint and where the
//     game began, with the way you came; up is where the camera looks. M marks the spot you look at as the waypoint (M again clears it).
//   The radio (N): SunsetCityRadio, in a car.
//   Vibration: shots, hits, explosions, being busted (sc.Rumble 0 turns it off). A PS5 or PS4 controller's motors too (SunsetCityPad.cpp).
#include "SunsetCityDirector.h"
#include "SunsetCityDoorPath.h"
#include "SunsetCityLife.h"
#include "SunsetCityRadio.h"
#include "SunsetCityRooms.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

static TAutoConsoleVariable<int32> CVarScRumble(TEXT("sc.Rumble"), 1, TEXT("The controller vibrates with shots, hits and explosions (1) or not (0)."));

namespace SunsetStreet
{
	// What the shop sells. What: 2 to 4, spare rounds for that gun; 10 grenades; 11 body armour; 12 a first aid kit.
	struct FShopItem { const TCHAR* Name; int64 Price; int32 What; int32 Amount; };
	static const FShopItem Shop[] = {
		{ TEXT("Submachine gun rounds (90)"), 300, 2, 90 },
		{ TEXT("Shotgun shells (18)"), 250, 3, 18 },
		{ TEXT("Rockets (2)"), 1500, 4, 2 },
		{ TEXT("Grenades (3)"), 600, 10, 3 },
		{ TEXT("Body armour"), 800, 11, 100 },
		{ TEXT("First aid kit"), 250, 12, 100 },
	};
	static const int32 NumShop = UE_ARRAY_COUNT(Shop);

	struct FJobDef { const TCHAR* Name; const TCHAR* Brief; int64 Pay; float Time; };
	static const FJobDef Jobs[] = {
		{ TEXT("Two hold-ups"), TEXT("Hold up two places (a gun out, E at a shop front) within five minutes"), 3000, 300.f },
		{ TEXT("Shake them off"), TEXT("Get the police after you with three stars, then lose them"), 4000, 600.f },
		{ TEXT("The mark"), TEXT("Someone nearby is marked on the radar, and armed. Take them down"), 5000, 300.f },
		{ TEXT("Fast delivery"), TEXT("Get a car to the spot marked on the radar within three minutes"), 2500, 180.f },
	};
	static const int32 NumJobs = UE_ARRAY_COUNT(Jobs);

	// FIND A PLACE, in this order, and the letter each has on the radar (0: none).
	struct FFind { int32 Place; const TCHAR* Name; TCHAR Letter; };
	static const FFind Finds[] = {
		{ SunsetRooms::Bank, TEXT("Bank"), TEXT('$') }, { SunsetRooms::Jeweller, TEXT("Jeweller's"), TEXT('J') }, { SunsetRooms::Shop, TEXT("Shop"), TEXT('S') },
		{ SunsetRooms::Liquor, TEXT("Liquor store"), TEXT('L') }, { SunsetRooms::Diner, TEXT("Diner"), TEXT('D') }, { SunsetRooms::Gym, TEXT("Boxing gym"), 0 },
		{ SunsetRooms::Office, TEXT("Office"), 0 }, { SunsetRooms::Garage, TEXT("Garage"), 0 }, { SunsetRooms::Home, TEXT("Apartment"), 0 }, { SunsetRooms::House, TEXT("Someone's house"), 0 },
	};
	static const int32 NumFinds = UE_ARRAY_COUNT(Finds);

	static FString Cash(int64 N) { return TEXT("$") + FText::AsNumber(N).ToString(); }

	static bool AnyPressed(APlayerController* PC, std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys) if (K.IsValid() && PC->WasInputKeyJustPressed(K)) return true;
		return false;
	}
}
using namespace SunsetStreet;

// ------------------------------------------------------------------------------------------------------------------------ keys, vibration

void ASunsetCityDirector::StreetKeys(APlayerController* PC)
{
	if (Controls.Pressed(PC, ESunsetAct::Radio))
	{
		RadioStation = RadioStation + 1 >= USunsetCityRadio::NumStations() ? -1 : RadioStation + 1;
		if (CarRadio) CarRadio->Tune(RadioStation);
		Hud.Radio = USunsetCityRadio::StationName(RadioStation);
		Hud.RadioTime = 3.f;
		SaveProgress();
	}
	if (Controls.Pressed(PC, ESunsetAct::Mark)) MarkWaypoint();
	if (Controls.Pressed(PC, ESunsetAct::Jobs))
	{
		if (Wanted > 0 && Job < 0) Note(TEXT("No one gives you work while the police are after you."));
		else OpenMenu(PC, 2);
	}
	if (Controls.Pressed(PC, ESunsetAct::People)) OpenMenu(PC, 7);          // (CLOTHES: SunsetCityPeople.cpp)
}

void ASunsetCityDirector::Rumble(float Strength, float Seconds, bool bHeavy)
{
	if (CVarScRumble.GetValueOnGameThread() == 0) return;
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || Strength <= 0.f) return;
	// the big motors for a heavy jolt (a shotgun, a hit, an explosion), the small ones for a light buzz
	PC->PlayDynamicForceFeedback(FMath::Clamp(Strength, 0.f, 1.f), Seconds, bHeavy, true, bHeavy, true);
}

// ------------------------------------------------------------------------------------------------------------------------ menus

void ASunsetCityDirector::OpenMenu(APlayerController* PC, int32 Kind)
{
	MenuKind = Kind;
	MenuCursor = 0;
	MenuMessage.Empty();
	UGameplayStatics::SetGamePaused(GetWorld(), true);
	BuildMenu();
}

void ASunsetCityDirector::CloseMenu(APlayerController* PC)
{
	MenuKind = 0;
	Hud.bMenu = false;
	UGameplayStatics::SetGamePaused(GetWorld(), false);
}

void ASunsetCityDirector::BuildMenu()
{
	Hud.bMenu = MenuKind != 0;
	Hud.MenuItems.Reset();
	Hud.MenuPrices.Reset();
	Hud.MenuDim.Reset();
	auto Add = [this](const FString& Item, const FString& Price, bool bDim)
	{
		Hud.MenuItems.Add(Item);
		Hud.MenuPrices.Add(Price);
		Hud.MenuDim.Add(bDim);
	};
	if (MenuKind == 1)
	{
		Hud.MenuTitle = TEXT("THE SHOP");
		for (const FShopItem& It : Shop)
		{
			bool bFull = false;
			FString Have;
			if (It.What >= 2 && It.What <= 4) { bFull = Spare[It.What] >= SunsetLife::MaxSpare[It.What]; Have = FString::Printf(TEXT("  (%d)"), Spare[It.What]); }
			else if (It.What == 10) { bFull = Grenades >= SunsetLife::MaxGrenades; Have = FString::Printf(TEXT("  (%d)"), Grenades); }
			else if (It.What == 11) { bFull = Armour >= 99.f; Have = FString::Printf(TEXT("  (%d%%)"), FMath::RoundToInt(Armour)); }
			else if (It.What == 12) { bFull = Health >= 99.f; Have = FString::Printf(TEXT("  (health %d)"), FMath::RoundToInt(Health)); }
			Add(FString(It.Name) + Have, Cash(It.Price), bFull || Money < It.Price);
		}
		Add(TEXT("Leave"), FString(), false);
		Hud.MenuFoot = FString::Printf(TEXT("You have %s"), *Cash(Money));
	}
	else if (MenuKind == 7) BuildClothesMenu();
	else if (MenuKind == 8) BuildPlacesMenu();
	else if (MenuKind >= 3) BuildInteriorMenu();          // (a door: an apartment or a garage for sale, a gym's membership)
	else if (MenuKind == 2)
	{
		Hud.MenuTitle = TEXT("JOBS AND TAXI");
		Add(TEXT("Find a place: the bank, a jeweller's, a shop..."), FString(), !bFronts);
		if (Job >= 0) Add(FString::Printf(TEXT("Give up: %s"), Jobs[Job].Name), FString(), false);
		for (const FJobDef& J : Jobs) Add(FString(J.Name) + TEXT(": ") + J.Brief, Cash(J.Pay), Job >= 0);
		BuildTaxiMenu();          // (to the towns outside the city, and back: SunsetCityAreas.cpp)
		Add(TEXT("Close"), FString(), false);
		Hud.MenuFoot = Job >= 0 ? FString(TEXT("One job at a time.")) : FString(TEXT("One job at a time. Busted or wasted, and it is off."));
	}
	Hud.MenuCursor = FMath::Clamp(MenuCursor, 0, FMath::Max(0, Hud.MenuItems.Num() - 1));
	Hud.MenuMessage = MenuMessage;
}

// While a menu is open (the game paused under it): up and down to pick, Enter or Cross to choose, Backspace, Circle or the key that opened it to leave.
bool ASunsetCityDirector::MenuTick(APlayerController* PC)
{
	if (MenuKind == 0) return false;
	if (!GetWorld()->IsPaused()) UGameplayStatics::SetGamePaused(GetWorld(), true);
	const int32 N = Hud.MenuItems.Num();
	if (N == 0) { CloseMenu(PC); return false; }
	if (AnyPressed(PC, { EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up, EKeys::MouseScrollUp })) MenuCursor = (MenuCursor + N - 1) % N;
	if (AnyPressed(PC, { EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down, EKeys::MouseScrollDown })) MenuCursor = (MenuCursor + 1) % N;
	const ESunsetAct Opener = (MenuKind == 2 || MenuKind == 8) ? ESunsetAct::Jobs : MenuKind == 7 ? ESunsetAct::People : ESunsetAct::HoldUp;
	const FKey* OpenKeys = Controls.Keys[int32(Opener)];
	if (MenuKind == 6 && AnyPressed(PC, { OpenKeys[0], OpenKeys[1] }))
	{
		// (WHAT IS THIS PLACE?: E again picks, so E, E goes into the building as guessed)
		MenuChoose(MenuCursor);
		if (MenuKind != 0) BuildMenu();
		return true;
	}
	if (AnyPressed(PC, { EKeys::Escape, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right, OpenKeys[0], OpenKeys[1] })) { CloseMenu(PC); return true; }
	if (AnyPressed(PC, { EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom, EKeys::LeftMouseButton })) MenuChoose(MenuCursor);
	if (MenuKind != 0) BuildMenu();
	return true;
}

void ASunsetCityDirector::MenuChoose(int32 Index)
{
	const int32 N = Hud.MenuItems.Num();
	if (Index == N - 1) { CloseMenu(nullptr); return; }          // (Leave, Close)
	if (MenuKind == 7) { ClothesMenuChoose(Index); return; }
	if (MenuKind == 8) { PlacesMenuChoose(Index); return; }
	if (MenuKind >= 3) { InteriorMenuChoose(Index); return; }
	if (MenuKind == 1)
	{
		if (Index < 0 || Index >= NumShop) return;
		const FShopItem& It = Shop[Index];
		if (Hud.MenuDim[Index] && Money >= It.Price) { MenuMessage = TEXT("You cannot carry any more of that."); return; }
		if (Money < It.Price) { MenuMessage = TEXT("Not enough money."); return; }
		AddMoney(-It.Price);
		if (It.What >= 2 && It.What <= 4) Spare[It.What] = FMath::Min(SunsetLife::MaxSpare[It.What], FMath::Max(0, Spare[It.What]) + It.Amount);
		else if (It.What == 10) Grenades = FMath::Min(SunsetLife::MaxGrenades, Grenades + It.Amount);
		else if (It.What == 11) Armour = 100.f;
		else if (It.What == 12) Health = 100.f;
		MenuMessage = FString::Printf(TEXT("Bought: %s for %s"), It.Name, *Cash(It.Price));
		SaveProgress();
		return;
	}
	if (MenuKind == 2)
	{
		if (Index == 0)
		{
			if (bFronts) OpenMenu(GetWorld()->GetFirstPlayerController(), 8);
			else MenuMessage = TEXT("The buildings here have no doors of their own yet.");
			return;
		}
		--Index;          // (the rest come after it)
		const int32 Taxi = NumJobs + (Job >= 0 ? 1 : 0);
		if (Index >= Taxi) { TaxiMenuChoose(Index - Taxi); return; }
		if (Job >= 0)
		{
			if (Index == 0) { EndJob(false, TEXT("You gave up the job.")); MenuMessage = TEXT("Job given up."); }
			else MenuMessage = TEXT("Finish the job you have, or give it up, first.");
			return;
		}
		if (Index >= 0 && Index < NumJobs) StartJob(Index);
	}
}

// ------------------------------------------------------------------------------------------------------------------------ find a place

int32 ASunsetCityDirector::NearestDoor(int32 Place, double& Away) const
{
	const FVector From = InRoom >= 0 ? DoorAt : PlayerLoc;          // (a room is out of sight, somewhere under the street)
	int32 Best = -1;
	Away = 1.0e12;
	for (int32 i = 0; i < Doors.Num(); ++i)
	{
		if (Doors[i].Place != Place) continue;
		const double D = FVector::Dist2D(Doors[i].At, From);
		if (D < Away) { Away = D; Best = i; }
	}
	return Best;
}

void ASunsetCityDirector::BuildPlacesMenu()
{
	Hud.MenuTitle = TEXT("FIND A PLACE");
	int32 Known = 0;
	for (const FFind& F : Finds)
	{
		double Away = 0.0;
		const int32 Door = NearestDoor(F.Place, Away);
		const FString Name = Door >= 0 ? SunsetRooms::Str(SunsetDoorPath::NameOf(F.Place, Doors[Door].Seed)) : FString();
		Hud.MenuItems.Add(Name.IsEmpty() ? FString(F.Name) : FString(F.Name) + TEXT(": ") + Name);
		Hud.MenuPrices.Add(Door >= 0 ? FString::Printf(TEXT("%d m"), FMath::RoundToInt(float(Away) / 100.f)) : FString(TEXT("none seen yet")));
		Hud.MenuDim.Add(Door < 0);
		if (Door >= 0) ++Known;
	}
	Hud.MenuItems.Add(TEXT("Close"));
	Hud.MenuPrices.Add(FString());
	Hud.MenuDim.Add(false);
	Hud.MenuFoot = Known == NumFinds ? FString(TEXT("Pick one, and the radar shows the way.")) : FString(TEXT("Pick one, and the radar shows the way. More turn up as you go along the streets."));
}

void ASunsetCityDirector::PlacesMenuChoose(int32 Index)
{
	if (Index < 0 || Index >= NumFinds) return;
	double Away = 0.0;
	const int32 Door = NearestDoor(Finds[Index].Place, Away);
	if (Door < 0) { MenuMessage = TEXT("None seen yet: go along a street with tall buildings, and one turns up."); return; }
	if (Job == 3) { MenuMessage = TEXT("Finish the delivery first: the radar shows the way to it."); return; }
	WaypointAt = Doors[Door].StandAt();
	bWaypoint = true;
	CloseMenu(nullptr);
	const FString Name = SunsetRooms::Str(SunsetDoorPath::NameOf(Finds[Index].Place, Doors[Door].Seed));
	Note(FString::Printf(TEXT("%s: %d m away, the yellow square on the radar"), Name.IsEmpty() ? Finds[Index].Name : *Name, FMath::RoundToInt(float(Away) / 100.f)));
}

// ------------------------------------------------------------------------------------------------------------------------ jobs

void ASunsetCityDirector::StartJob(int32 Which)
{
	switch (Which)
	{
	case 1:
		if (Wanted > 0) { MenuMessage = TEXT("Lose the police you have first."); return; }
		break;
	case 2:
	{
		// someone in the street, not too close: the one farthest off of those near enough to be real people (City Sample's crowd far away are not)
		TArray<FOverlapResult> Near;
		FCollisionObjectQueryParams O;
		O.AddObjectTypesToQuery(ECC_Pawn);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetMark), false, PlayerPawn.Get());
		GetWorld()->OverlapMultiByObjectType(Near, PlayerLoc, FQuat::Identity, O, FCollisionShape::MakeSphere(6000.f), Q);
		AActor* Best = nullptr;
		double BestD = 0.0;
		for (const FOverlapResult& R : Near)
		{
			AActor* A = R.GetActor();
			if (!IsPerson(A) || OfficerOf(A) || A == Hostage.Get()) continue;
			bool bDown = false;
			for (const FSunsetPerson& P : People) if (P.Actor.Get() == A && P.bDown) bDown = true;
			const double D = FVector::Dist(A->GetActorLocation(), PlayerLoc);
			if (!bDown && D > 1500.0 && D > BestD) { BestD = D; Best = A; }
		}
		if (!Best) { MenuMessage = TEXT("There is no one suitable near here: try a busier street."); return; }
		JobMark = Best;
		PersonOf(Best).bArmed = true;
		break;
	}
	case 3:
		if (!FindJobSpot(JobSpot)) { MenuMessage = TEXT("No delivery today: drive around the city a little first."); return; }
		WaypointAt = JobSpot;
		bWaypoint = true;
		break;
	default:
		break;
	}
	Job = Which;
	JobCount = 0;
	JobTime = Jobs[Which].Time;
	CloseMenu(nullptr);
	Say(TEXT("JOB"), Jobs[Which].Brief);
}

// A spot 600 m to 1.5 km away, on open, flat ground near the height you are at (street level, with sky above), or else the far end of the way
// you came (wherever you went, a car can go).
bool ASunsetCityDirector::FindJobSpot(FVector& Out) const
{
	const float BaseZ = float(bHaveGround ? PlayerGround.Z : PlayerLoc.Z - 90.0);
	for (int32 Try = 0; Try < 24; ++Try)
	{
		const float A = FMath::FRand() * 2.f * PI, D = FMath::FRandRange(60000.f, 150000.f);
		const FVector Near(PlayerLoc.X + FMath::Cos(A) * D, PlayerLoc.Y + FMath::Sin(A) * D, BaseZ + 200.f);
		FVector G;
		if (!GroundAt(Near, G) || FMath::Abs(float(G.Z) - BaseZ) > 1500.f) continue;
		if (!Clear(G + FVector(0, 0, 100), G + FVector(0, 0, 3000))) continue;          // (open sky: not under a bridge or in a building)
		Out = G;
		return true;
	}
	double Far = 0.0;
	for (const FVector& P : Trail)
	{
		const double D = FVector::Dist2D(P, PlayerLoc);
		if (D > Far) { Far = D; Out = P; }
	}
	return Far > 30000.0;
}

void ASunsetCityDirector::UpdateJob(float Dt)
{
	if (Job < 0) { Hud.Job.Empty(); return; }
	JobTime -= Dt;
	FString State;
	switch (Job)
	{
	case 0:
		if (JobCount >= 2) { EndJob(true, FString()); return; }
		State = FString::Printf(TEXT("%d of 2"), JobCount);
		break;
	case 1:
		JobCount = FMath::Max(JobCount, Wanted);
		if (JobCount >= 3 && Wanted == 0) { EndJob(true, FString()); return; }
		State = JobCount >= 3 ? FString(TEXT("now lose them")) : FString::Printf(TEXT("%d of 3 stars"), Wanted);
		break;
	case 2:
	{
		AActor* A = JobMark.Get();
		if (!A) { EndJob(false, TEXT("The mark got away: lost in the crowd.")); return; }
		FSunsetPerson& P = PersonOf(A);
		P.bArmed = true;
		if (P.bDown) { EndJob(true, FString()); return; }
		const float D = float(FVector::Dist(A->GetActorLocation(), PlayerLoc));
		if (!P.bFighting && D < 2000.f && bOnFoot && Clear(A->GetActorLocation() + FVector(0, 0, 60), PlayerEye, A, PlayerPawn.Get()))
		{
			P.bFighting = true;
			P.Since = 0.f;
			Note(TEXT("The mark has seen you!"));
			DrawOn(Cast<ACharacter>(A));                                 // (from here on they are somebody of our own, with a gun in the hand: P is gone)
		}
		State = FString::Printf(TEXT("%d m away"), FMath::RoundToInt(D / 100.f));
		break;
	}
	case 3:
	{
		const float D = float(FVector::Dist2D(JobSpot, PlayerLoc));
		if (bInCar && D < 1500.f) { EndJob(true, FString()); return; }
		State = FString::Printf(TEXT("%d m%s"), FMath::RoundToInt(D / 100.f), bInCar ? TEXT("") : TEXT(" (get a car)"));
		break;
	}
	default:
		break;
	}
	if (JobTime <= 0.f) { EndJob(false, TEXT("Out of time.")); return; }
	const int32 Secs = FMath::Max(0, FMath::CeilToInt(JobTime));
	Hud.Job = FString::Printf(TEXT("JOB  %s: %s   %d:%02d"), Jobs[Job].Name, *State, Secs / 60, Secs % 60);
}

void ASunsetCityDirector::EndJob(bool bDone, const FString& Why)
{
	if (Job < 0) return;
	const int32 Was = Job;
	Job = -1;
	Hud.Job.Empty();
	JobMark.Reset();
	if (Was == 3) bWaypoint = false;
	if (bDone)
	{
		AddMoney(Jobs[Was].Pay);
		Say(TEXT("JOB DONE"), FString::Printf(TEXT("%s: +%s"), Jobs[Was].Name, *Cash(Jobs[Was].Pay)));
	}
	else Say(TEXT("JOB FAILED"), Why);
}

// ------------------------------------------------------------------------------------------------------------------------ the radar, the radio

void ASunsetCityDirector::MarkWaypoint()
{
	if (Job == 3) { Note(TEXT("The waypoint is the delivery spot.")); return; }
	if (bWaypoint) { bWaypoint = false; Note(TEXT("Waypoint cleared")); return; }
	// where the camera looks, up to 300 m away (beyond what it hits, at the height you are at)
	const FVector Dir = CamRot.Vector();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetMarkSpot), false, PlayerPawn.Get());
	Q.AddIgnoredActor(this);
	FHitResult H;
	if (GetWorld()->LineTraceSingleByChannel(H, CamLoc, CamLoc + Dir * 30000.f, ECC_Visibility, Q)) WaypointAt = H.ImpactPoint;
	else { WaypointAt = CamLoc + Dir * 30000.f; WaypointAt.Z = PlayerLoc.Z; }
	bWaypoint = true;
	Note(FString::Printf(TEXT("Waypoint marked, %d m away (%s again clears it)"), FMath::RoundToInt(float(FVector::Dist2D(WaypointAt, PlayerLoc)) / 100.f), *Controls.Label(ESunsetAct::Mark)));
}

void ASunsetCityDirector::UpdateRadio(float Real)
{
	Hud.RadioTime -= Real;
	if (!CarRadio) return;
	const bool bPlay = bInCar && RadioStation >= 0 && SlowMo <= 0.f && CustodyKind == 0;
	if (bPlay && RadioLoud <= 0.f) { Hud.Radio = USunsetCityRadio::StationName(RadioStation); Hud.RadioTime = 3.f; }          // (getting in: the station's name)
	RadioLoud = bPlay ? 1.f : 0.f;
	CarRadio->SetLoudness(RadioLoud);          // (it fades in and out by itself)
}

// What the radar shows, in the camera's frame (up the screen is where the camera looks), in cm from the player.
void ASunsetCityDirector::FillRadar()
{
	Hud.Blips.Reset();
	Hud.RadarTrail.Reset();
	Hud.RadarRange = bInCar ? 25000.f : 12000.f;
	const float Yaw = FMath::DegreesToRadians(float(CamRot.Yaw));
	const float Cs = FMath::Cos(Yaw), Sn = FMath::Sin(Yaw);
	auto Rel = [&](const FVector& Where)
	{
		const float Dx = float(Where.X - PlayerLoc.X), Dy = float(Where.Y - PlayerLoc.Y);
		return FVector2D(-Dx * Sn + Dy * Cs, -(Dx * Cs + Dy * Sn));
	};
	auto Blip = [&](const FVector& Where, ESunsetBlip Kind)
	{
		FSunsetBlip& B = Hud.Blips.AddDefaulted_GetRef();
		B.At = Rel(Where);
		B.Kind = Kind;
	};
	Hud.RadarHeading = PlayerPawn ? float(PlayerPawn->GetActorRotation().Yaw - CamRot.Yaw) : 0.f;
	for (int32 i = FMath::Max(0, Trail.Num() - 40); i < Trail.Num(); ++i) Hud.RadarTrail.Add(Rel(Trail[i]));
	const bool bRed = FMath::Frac(GetWorld()->GetRealTimeSeconds() * 2.0) < 0.5;
	if (bHaveHome && AreaAt(HomeLoc) == InArea) Blip(HomeLoc, ESunsetBlip::Home);          // (not one a taxi ride away)
	if (bOwnGarage && AreaAt(GarageDoor) == InArea) Blip(GarageDoor, ESunsetBlip::Garage);
	for (const FFind& F : Finds)
	{
		double Away = 0.0;
		const int32 Door = F.Letter ? NearestDoor(F.Place, Away) : -1;
		if (Door < 0 || Away > 1.4 * Hud.RadarRange) continue;
		Blip(Doors[Door].At, ESunsetBlip::Place);
		Hud.Blips.Last().Letter = F.Letter;
	}
	for (const FSunsetCop& C : Cops) if (IsValid(C.Car)) Blip(C.Car->GetActorLocation(), C.bWrecked || Wanted == 0 ? ESunsetBlip::CopOff : bRed ? ESunsetBlip::CopRed : ESunsetBlip::CopBlue);
	for (const FSunsetOfficer& Off : Officers) if (IsValid(Off.Body) && !Off.bDown) Blip(Off.Body->GetActorLocation(), ESunsetBlip::Officer);
	for (const FSunsetPerson& P : People) if (P.bFighting && !P.bDown && P.Actor.IsValid()) Blip(P.Actor->GetActorLocation(), ESunsetBlip::Armed);
	if (AActor* Mark = JobMark.Get()) Blip(Mark->GetActorLocation(), ESunsetBlip::Target);
	if (bWaypoint)
	{
		const float D = float(FVector::Dist2D(WaypointAt, PlayerLoc));
		if (Job != 3 && D < 2000.f) { bWaypoint = false; Note(TEXT("You are at the waypoint")); }
		else Blip(WaypointAt, ESunsetBlip::Waypoint);
		Hud.Waypoint = bWaypoint ? FString::Printf(TEXT("WAYPOINT %d m"), FMath::RoundToInt(D / 100.f)) : FString();
	}
	else Hud.Waypoint.Empty();
}
