// Combat: the guns (pistol, submachine gun, shotgun, rocket launcher), the knife, fists and kicks, grenades, ducking, hostages, and the people in
// the street who are hurt by it or (about one in nine, who carry a pistol) fight back.
//
// City Sample's crowd are drawn as cheap copies far away and become real actors (characters) near the camera: those are the people who can be hit.
// What being hurt does to them, and what they do about it: SunsetCityHurt.cpp and SunsetCityFight.cpp. (Someone the moves do not fit only falls:
// their own physics body. A few people far off are not actors and cannot be hit.)
// How the player moves while doing it: SunsetCityBody.cpp (the moves) and SunsetCityJump.cpp (jumping, going over things, rolling).
#include "SunsetCityDirector.h"
#include "SunsetCityBlast.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityGunModel.h"
#include "SunsetCityHurt.h"
#include "SunsetCitySynth.h"

#include "Camera/PlayerCameraManager.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "NiagaraComponent.h"

namespace SunsetCombat
{
	struct FGunDef
	{
		int32 MagSize;
		float Rate;          // seconds between shots
		bool bAuto;          // keeps firing while the button is held
		int32 Pellets;
		float Damage;        // to a person (100 is dead)
		float SpreadHip, SpreadAim;
		float ReloadTime;
		float Loud;          // how loud the shot is
		float Push;          // how hard a hit person or thing is pushed (cm/s)
	};
	//                          mag   rate   auto  pel  dmg   hip    aim    reload loud  push
	static const FGunDef Guns[6] = {
		{ 0,  0.40f, false, 0,  0.f,  0.f,   0.f,   0.f,  0.f,  0.f },     // fists (Melee)
		{ 12, 0.16f, false, 1,  34.f, 0.02f, 0.004f, 1.4f, 1.0f, 350.f },   // pistol
		{ 30, 0.075f, true, 1,  20.f, 0.035f, 0.012f, 1.9f, 0.8f, 250.f },  // submachine gun
		{ 6,  0.85f, false, 8,  16.f, 0.07f, 0.05f,  2.6f, 1.6f, 300.f },   // shotgun
		{ 1,  1.0f,  false, 1,  0.f,  0.f,   0.f,   2.2f, 0.6f, 0.f },     // rocket launcher (LaunchRocket)
		{ 0,  0.45f, false, 0,  0.f,  0.f,   0.f,   0.f,  0.f,  0.f },     // knife (Melee)
	};
	static const int32 StartSpare[6] = { 0, -1, 180, 36, 4, 0 };          // (-1: no limit)
	static constexpr float RocketFrom = 4500.f, RocketGains = 16000.f, RocketMost = 12500.f;          // (cm/s: out of the tube, more each second, at most)
	static const int32 StartGrenades = 4;

	UMaterialInstanceDynamic* Paint(UMaterialInterface* Base, UObject* Outer, const FLinearColor& Color)
	{
		if (!Base) return nullptr;
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, Outer);
		if (D) D->SetVectorParameterValue(TEXT("Color"), Color);
		return D;
	}

	// A character's own mesh, if it is one the others can follow (not the player's hidden copy: SunsetCityBody.cpp).
	USkeletalMeshComponent* OwnMeshOf(const AActor* A)
	{
		const ACharacter* C = Cast<ACharacter>(A);
		USkeletalMeshComponent* Own = C ? C->GetMesh() : nullptr;
		return (Own && !Own->ComponentHasTag(TEXT("SunsetBodyDriver"))) ? Own : nullptr;
	}

	// The skeletal mesh that carries the physics body (a MetaHuman is several meshes following one body; so is a look someone wears:
	// SunsetCityPeople.cpp).
	USkeletalMeshComponent* BodyOf(const AActor* A)
	{
		if (!A) return nullptr;
		USkeletalMeshComponent* Own = OwnMeshOf(A);
		if (Own && Own->GetPhysicsAsset()) return Own;
		TArray<USkeletalMeshComponent*> Meshes;
		A->GetComponents<USkeletalMeshComponent>(Meshes);
		USkeletalMeshComponent* Any = Own;
		for (USkeletalMeshComponent* M : Meshes)
		{
			if (!M || M->ComponentHasTag(TEXT("SunsetBodyDriver")) || M->ComponentHasTag(TEXT("SunsetLook"))) continue;
			if (M->GetPhysicsAsset()) return M;
			if (!Any) Any = M;
		}
		return Any;
	}

	FVector HandOf(const AActor* A, const FVector& Fallback)
	{
		const USkeletalMeshComponent* Own = OwnMeshOf(A);
		if (Own && Own->DoesSocketExist(TEXT("hand_r"))) return Own->GetSocketLocation(TEXT("hand_r"));
		TArray<USkeletalMeshComponent*> Meshes;
		if (A) A->GetComponents<USkeletalMeshComponent>(Meshes);
		for (USkeletalMeshComponent* M : Meshes)
		{
			if (M && !M->ComponentHasTag(TEXT("SunsetBodyDriver")) && !M->ComponentHasTag(TEXT("SunsetLook")) && M->DoesSocketExist(TEXT("hand_r")))
				return M->GetSocketLocation(TEXT("hand_r"));
		}
		return Fallback;
	}
}
using namespace SunsetCombat;

// ------------------------------------------------------------------------------------------------------------------------ keys

void ASunsetCityDirector::CombatKeys(APlayerController* PC, float Real)
{
	auto Pressed = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); };

	Cooldown = FMath::Max(0.f, Cooldown - Real);
	MeleeCooldown = FMath::Max(0.f, MeleeCooldown - Real);
	UpdateBlows(Real);
	UpdateReload(Real);

	// choosing a weapon: 1 to 5, 0 or ` for the fists, the mouse wheel or the d-pad to go through them
	static const FKey Slots[6] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
	for (int32 i = 0; i < 6; ++i) if (Pressed(Slots[i])) SelectWeapon(i);
	if (Pressed(EKeys::Tilde)) SelectWeapon(0);
	if (Controls.Pressed(PC, ESunsetAct::NextWeapon)) SelectWeapon((Weapon + 1) % 6);
	if (Controls.Pressed(PC, ESunsetAct::PrevWeapon)) SelectWeapon((Weapon + 5) % 6);

	if (!bOnFoot || !PlayerPawn.Get() || PlayerDown()) return;

	const bool bPress = Controls.Pressed(PC, ESunsetAct::Fire);
	const bool bHeld = Controls.Down(PC, ESunsetAct::Fire);
	if (bPress) PullTrigger(PC, false);
	else if (bHeld) PullTrigger(PC, true);

	if (Controls.Pressed(PC, ESunsetAct::Jump)) JumpKey(PC);
	if (Controls.Pressed(PC, ESunsetAct::Kick)) Melee(true);
	if (Controls.Pressed(PC, ESunsetAct::Reload)) StartReload();
	if (Controls.Pressed(PC, ESunsetAct::Grenade)) ThrowGrenade();
	if (Controls.Pressed(PC, ESunsetAct::Hostage)) ToggleHostage();
}

void ASunsetCityDirector::SelectWeapon(int32 Slot)
{
	Slot = FMath::Clamp(Slot, 0, 5);
	if (Slot == Weapon) return;
	if (Hostage.IsValid() && Slot >= 2 && Slot <= 4) { Note(TEXT("With a hostage you can only use the pistol or the knife.")); return; }
	Weapon = Slot;
	Reload = 0.f;
	SinceShot = 100.f;
	WasReloading = -1.f;
	bCaseOwed = false;
	Cooldown = 0.25f;
	static const TCHAR* Names[6] = { TEXT("Fists"), TEXT("Pistol"), TEXT("Submachine gun"), TEXT("Shotgun"), TEXT("Rocket launcher"), TEXT("Knife") };
	Note(Names[Slot]);
	// the weapon drawn: its own move (the shotgun and the launcher, if they have none, the rifle's)
	static const TCHAR* Draws[6] = { nullptr, TEXT("EquipPistol"), TEXT("EquipRifle"), TEXT("EquipShotgun"), TEXT("EquipRocket"), TEXT("EquipKnife") };
	if (Draws[Slot]) PlayAction(Draws[Slot], (Slot == 3 || Slot == 4) ? TEXT("EquipRifle") : nullptr);
	if (Keeps()) GConfig->SetInt(TEXT("SunsetCity"), TEXT("Weapon"), Weapon, GGameUserSettingsIni);
}

void ASunsetCityDirector::PullTrigger(APlayerController* PC, bool bHeld)
{
	switch (Weapon)
	{
	case 0: if (!bHeld) Melee(false); break;
	case 5: if (!bHeld) Melee(false); break;
	case 4: if (!bHeld) LaunchRocket(); break;
	default:
		if (bHeld && !Guns[Weapon].bAuto) break;
		FireGun(PC);
		break;
	}
}

// ------------------------------------------------------------------------------------------------------------------------ guns

void ASunsetCityDirector::StartReload()
{
	if (Weapon < 1 || Weapon > 4 || Reload > 0.f) return;
	const FGunDef& G = Guns[Weapon];
	if (Mag[Weapon] >= G.MagSize) return;
	if (Spare[Weapon] == 0) { Note(TEXT("No ammunition left for this one.")); return; }
	Reload = ReloadLasts = G.ReloadTime;
	WasReloading = -1.f;
	// the gun's own reload, as long as the reload takes
	static const TCHAR* Reloads[5] = { nullptr, TEXT("ReloadPistol"), TEXT("ReloadRifle"), TEXT("ReloadShotgun"), TEXT("ReloadRocket") };
	PlayAction(Reloads[Weapon], Weapon == 4 ? TEXT("ReloadRifle") : nullptr, G.ReloadTime);
}

void ASunsetCityDirector::UpdateReload(float Real)
{
	if (Reload <= 0.f) return;
	Reload -= Real;
	if (Reload > 0.f) return;
	Reload = 0.f;
	if (Weapon < 1 || Weapon > 4) return;
	const int32 Need = Guns[Weapon].MagSize - Mag[Weapon];
	const int32 Take = Spare[Weapon] < 0 ? Need : FMath::Min(Need, Spare[Weapon]);
	Mag[Weapon] += Take;
	if (Spare[Weapon] > 0) Spare[Weapon] -= Take;
}

bool ASunsetCityDirector::AimTrace(FVector& OutStart, FVector& OutDir, float Spread) const
{
	OutDir = Spread > 0.f ? FMath::VRandCone(CamRot.Vector(), Spread) : CamRot.Vector();
	OutStart = CamLoc + OutDir * FMath::Max(0.f, float(FVector::DotProduct(PlayerEye - CamLoc, OutDir)));
	return true;
}

// What a bullet from From to To hits first: a wall, or a person or a car (people are found by their bodies as well as by what blocks sight).
bool ASunsetCityDirector::ShotTrace(const FVector& From, const FVector& To, FHitResult& Out) const
{
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetShot), true, PlayerPawn.Get());
	Q.AddIgnoredActor(this);
	Q.bReturnPhysicalMaterial = true;          // (what it is made of: SunsetCityBlast.cpp, HitMark)
	if (Hostage.IsValid()) Q.AddIgnoredActor(Hostage.Get());
	FHitResult Wall, Body;
	const bool bWall = GetWorld()->LineTraceSingleByChannel(Wall, From, To, ECC_Visibility, Q);
	FCollisionObjectQueryParams O;
	O.AddObjectTypesToQuery(ECC_Pawn);
	O.AddObjectTypesToQuery(ECC_PhysicsBody);
	O.AddObjectTypesToQuery(ECC_Vehicle);
	const bool bBody = GetWorld()->LineTraceSingleByObjectType(Body, From, bWall ? FVector(Wall.ImpactPoint) : To, O, Q);
	if (bBody) { Out = Body; return true; }
	if (bWall) { Out = Wall; return true; }
	return false;
}

FVector ASunsetCityDirector::Muzzle(const FVector& Toward) const
{
	const APawn* P = PlayerPawn.Get();
	if (!P) return PlayerEye;
	if (HandGun.IsValid() && HandGun->IsShown()) return HandGun->Muzzle();
	FVector Built;
	if (BuiltMuzzle(Built)) return Built;          // (the model built from shapes: SunsetCityGuns.cpp)
	const FVector Chest = PlayerEye - FVector(0, 0, 40) + P->GetActorForwardVector() * 40.f + P->GetActorRightVector() * 20.f;
	const FVector Hand = HandOf(P, Chest);
	return Hand + (Toward - Hand).GetSafeNormal() * 25.f;
}

void ASunsetCityDirector::FireGun(APlayerController* PC)
{
	if (Reload > 0.f || Cooldown > 0.f || !PlayerPawn.Get()) return;
	const FGunDef& G = Guns[Weapon];
	if (Mag[Weapon] <= 0) { StartReload(); return; }
	--Mag[Weapon];
	Cooldown = G.Rate;
	SinceShot = 0.f;
	bCaseOwed = true;
	bPumpDue = Weapon == 3;
	PlayAction(Weapon == 1 ? TEXT("FirePistol") : Weapon == 3 ? TEXT("FireShotgun") : TEXT("FireRifle"));
	BodyShot(Weapon == 3 ? 1.f : Weapon == 1 ? 0.7f : 0.45f);          // (the gun up where the camera looks, and its kick)

	const float Moving = FMath::Min(PlayerVel.Size() / 600.f, 1.f);
	const float Spread = (bAiming ? G.SpreadAim : G.SpreadHip) + (G.Pellets > 1 ? 0.f : Moving * 0.02f);
	for (int32 p = 0; p < G.Pellets; ++p)
	{
		FVector Start, Dir;
		AimTrace(Start, Dir, Spread);
		const FVector Far = Start + Dir * 40000.f;
		FHitResult H;
		bool bHit = ShotTrace(Start, Far, H);
		FVector End = bHit ? FVector(H.ImpactPoint) : Far;
		// a wall between the gun and what the camera aims at (shooting round a corner) takes the bullet
		const FVector From = Muzzle(End);
		FHitResult H2;
		if (ShotTrace(From, End, H2) && FVector::Dist(H2.ImpactPoint, End) > 30.f) { H = H2; bHit = true; End = H2.ImpactPoint; }
		if (p == 0) MuzzleFlash(Weapon, HandGun.IsValid() && HandGun->IsShown() ? HandGun->Root.Get() : nullptr, From, (End - From).Rotation());
		if (p < 3 && (Weapon != 2 || Mag[2] % 3 == 0 || !Effects.IsValid())) Tracer(From, End, true);          // (of a submachine gun's, every third is seen)
		if (!bHit) continue;
		AActor* A = H.GetActor();
		if (FSunsetCop* C = CopOf(A))
		{
			if (!C->bWrecked && FMath::FRand() < G.Damage / 34.f && --C->Health <= 0) WreckCop(*C);
			if (Wanted < 2) SetWanted(2, TEXT("You shot at the police"));
		}
		else if (IsPerson(A))
		{
			HurtPerson(A, G.Damage * (H.BoneName.ToString().Contains(TEXT("head")) ? 3.f : 1.f), Dir * G.Push, H.ImpactPoint, false, SunsetHurt::Shot);
			if (Effects.IsValid() && p < 3) Effects->Play(FSunsetBlasts::OnBody, H.ImpactPoint, 0.7f, 1.f, FSunsetBlasts::NearHeard, float(FVector::Dist(H.ImpactPoint, CamLoc)) / 34300.f);
			continue;
		}
		else if (UPrimitiveComponent* Prim = H.GetComponent())
		{
			if (Prim->IsSimulatingPhysics()) Prim->AddImpulseAtLocation(Dir * G.Push * 100.f, H.ImpactPoint);
		}
		HitMark(H, G.Pellets > 1 ? 0.7f : 1.f);
	}
	if (!GunSound(Weapon, Muzzle(PlayerEye + CamRot.Vector() * 1000.0)) && PlayerGun) PlayerGun->Bang(G.Loud);
	Rumble(0.2f + 0.25f * G.Loud, 0.07f + 0.06f * G.Loud, G.Loud > 1.2f);          // (the shotgun kicks hardest)
	if (Mag[Weapon] == 0) StartReload();

	FightNear = GetWorld()->GetTimeSeconds();
	FightAt = PlayerLoc;
	Panic(PlayerLoc, 2000.f, 12.f);          // (everyone near runs)
	++ShotsHeard;
	ShotsDecay = 0.f;
	if (Wanted == 0 && bAnySees) SetWanted(1, TEXT("The police saw you shoot"));
	else if (Wanted == 0 && ShotsHeard >= 3 && CallDelay < 0.f) CallDelay = 5.f;
}

// ------------------------------------------------------------------------------------------------------------------------ fists, kicks, the knife

void ASunsetCityDirector::Melee(bool bKick)
{
	if ((bKick || Weapon == 0) && SwingAt(bKick)) return;          // (at whoever is in front of you, with footwork: SunsetCityFight.cpp)
	if (MeleeCooldown > 0.f || !bOnFoot || !PlayerPawn.Get()) return;
	const bool bKnife = !bKick && Weapon == 5;
	MeleeCooldown = bKick ? 0.7f : bKnife ? 0.45f : 0.35f;
	const TCHAR* Which = bKick ? TEXT("Kick") : bKnife ? TEXT("Stab") : TEXT("Punch");
	BlowIn.Reset();
	if (PlayMove(Which)) BlowTimes(bKick, BlowIn);          // (each blow lands when the fist or the foot gets there)
	else { PlayAction(Which, TEXT("Melee")); BlowIn.Add(0.f); }
	bBlowKick = bKick;
	bBlowKnife = bKnife;
	BlowShare = BlowIn.Num() > 1 ? 0.6f : 1.f;

	// the knife on a hostage
	if (bKnife && Hostage.IsValid())
	{
		AActor* H = Hostage.Get();
		HurtPerson(H, 200.f, PlayerPawn->GetActorForwardVector() * 150.f, H->GetActorLocation(), false, SunsetHurt::Blade);
		BlowIn.Reset();
		return;
	}
	UpdateBlows(0.f);
}

void ASunsetCityDirector::UpdateBlows(float Real)
{
	if (BlowIn.Num() == 0) return;
	if (!bOnFoot || !PlayerPawn.Get() || CustodyKind != 0) { BlowIn.Reset(); return; }
	int32 Landed = 0;
	for (int32 i = BlowIn.Num() - 1; i >= 0; --i)
	{
		BlowIn[i] -= Real;
		if (BlowIn[i] <= 0.f) { BlowIn.RemoveAt(i); ++Landed; }
	}
	for (int32 i = 0; i < Landed; ++i) Blow();
}

// A fist, a foot or the blade gets there: whoever is in front of it is hurt.
void ASunsetCityDirector::Blow()
{
	const bool bKick = bBlowKick, bKnife = bBlowKnife;
	FVector F = CamRot.Vector();
	F.Z = 0.f;
	F = F.GetSafeNormal();
	if (F.IsNearlyZero()) F = PlayerPawn->GetActorForwardVector();
	const float Reach = bKnife ? 180.f : bKick ? 175.f : 150.f;
	const FVector A = PlayerEye - FVector(0, 0, bKick ? 110.f : 45.f);
	TArray<FHitResult> Hits;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetMelee), false, PlayerPawn.Get());
	Q.AddIgnoredActor(this);
	if (Hostage.IsValid()) Q.AddIgnoredActor(Hostage.Get());
	FCollisionObjectQueryParams O;
	O.AddObjectTypesToQuery(ECC_Pawn);
	O.AddObjectTypesToQuery(ECC_PhysicsBody);
	O.AddObjectTypesToQuery(ECC_WorldDynamic);
	GetWorld()->SweepMultiByObjectType(Hits, A, A + F * Reach, FQuat::Identity, O, FCollisionShape::MakeSphere(38.f), Q);
	for (const FHitResult& H : Hits)
	{
		AActor* Who = H.GetActor();
		if (IsPerson(Who))
		{
			const float Dmg = bKnife ? 70.f : (bKick ? 40.f : 26.f) * BlowShare * (1.f + 0.08f * float(GymStrength));          // (stronger from the gym)
			const FVector Push = F * (bKick ? 420.f : 220.f) + FVector(0, 0, bKick ? 120.f : 40.f);
			HurtPerson(Who, Dmg, Push, H.ImpactPoint, !bKnife, bKnife ? SunsetHurt::Blade : bKick ? SunsetHurt::Foot : SunsetHurt::Fist);
			if (PlayerGun) PlayerGun->Bang(0.15f);
			Rumble(bKick ? 0.5f : 0.3f, 0.1f, bKick);
			FightNear = GetWorld()->GetTimeSeconds();
			FightAt = PlayerLoc;
			return;
		}
		if (UPrimitiveComponent* Prim = H.GetComponent())
		{
			if (Prim->IsSimulatingPhysics()) { Prim->AddImpulseAtLocation(F * (bKick ? 60000.f : 25000.f), H.ImpactPoint); return; }
		}
	}
}

// ------------------------------------------------------------------------------------------------------------------------ people

bool ASunsetCityDirector::IsPerson(const AActor* A) const
{
	if (!A || A == PlayerPawn.Get() || A == this) return false;
	if (!A->IsA(ACharacter::StaticClass())) return false;
	if (A->FindComponentByClass<UChaosVehicleMovementComponent>()) return false;
	for (const FSunsetCop& C : Cops) if (C.Car.Get() == A) return false;
	return true;
}

FSunsetPerson& ASunsetCityDirector::PersonOf(AActor* A)
{
	for (FSunsetPerson& P : People) if (P.Actor.Get() == A) return P;
	FSunsetPerson& P = People.AddDefaulted_GetRef();
	P.Actor = A;
	P.bArmed = (GetTypeHash(A->GetFName()) % 9u) == 0u;          // (about one in nine carries a pistol: always the same people)
	P.ShotTimer = FMath::FRandRange(0.6f, 1.4f);
	return P;
}

// Someone is hurt. How: SunsetHurt::EHow, by what; bYours: by you (else by a car going by, say: no one comes for you). Whoever is of the crowd is
// taken over by someone of ours who looks the same, and from then on they jolt, fall, lie there, get up, and hit back, run or cower.
void ASunsetCityDirector::HurtPerson(AActor* A, float Damage, const FVector& Push, const FVector& At, bool bKnockOutOnly, int32 How, bool bYours)
{
	if (!A) return;
	if (HurtOfficer(A, Damage, Push, At, How, bYours)) return;          // (a police officer on foot: SunsetCityOfficers.cpp)
	const FVector Where = A->GetActorLocation();
	ACharacter* Ours = StandIn(Cast<ACharacter>(A));
	FSunsetPerson& P = PersonOf(Ours ? static_cast<AActor*>(Ours) : A);
	const float Was = P.Health;
	const bool bArmed = P.bArmed;
	P.Since = 0.f;
	if (P.bDown)
	{
		// a body still moves when it is hit; and someone who was only knocked out can still be killed
		if (!Ours) { FallDown(A, Push, At); return; }
		const FSunsetBody* B = BodyFor(Ours);
		const bool bLived = B && B->bRises;
		React(Ours, How, Damage, 0.f, Push, At, true, bKnockOutOnly);
		if (bLived && !bKnockOutOnly && bYours) Alarm(Where, 2, TEXT("Murder: the police saw it"));
		return;
	}
	P.Health -= Damage;
	const float Left = P.Health;
	const bool bDies = Left <= 0.f;
	if (bDies) { P.bDown = true; P.bFighting = false; }
	else if (bArmed) P.bFighting = true;
	if (Ours) React(Ours, How, Damage, Was, Push, At, bDies, bDies && bKnockOutOnly);
	else if (bDies) FallDown(A, Push, At);

	// what they do about it, if they can
	if (FSunsetBody* B = Ours && !bDies ? BodyFor(Ours) : nullptr)
	{
		SunsetHurt::EMind Mind = SunsetHurt::MindOf(B->Own, SunsetHurt::EHow(How), double(Left), Weapon >= 1 && Weapon <= 4, bArmed);
		if (Ours == Clerk.Get()) Mind = SunsetHurt::Cowers;          // (they stay behind their counter)
		else if (InRoom >= 0 && Mind == SunsetHurt::Runs) Mind = SunsetHurt::Cowers;          // (and there is nowhere to run to in a room)
		if (Mind == SunsetHurt::Fights && bArmed && !B->Gun.IsValid()) { DrawOn(Ours); Note(TEXT("They have a gun!")); }
		else if (B->Mind != Mind) { B->Mind = Mind; B->MindFor = 0.f; B->Cowered = 0.f; }
	}
	if (!bYours) return;
	if (!bDies) Alarm(Where, 1, TEXT("Assault: the police were watching"));
	else if (bKnockOutOnly) { Note(TEXT("Knocked out")); Alarm(Where, 1, TEXT("Assault: the police were watching")); }
	else
	{
		Alarm(Where, 2, How == SunsetHurt::Car ? TEXT("Hit and run: the police saw it") : TEXT("Murder: the police saw it"));
		Panic(Where, 2500.f, 15.f);
	}
}

// Down in the street: the body goes limp (its physics body takes over), or, for a person with no physics body, lies down.
void ASunsetCityDirector::FallDown(AActor* A, const FVector& Push, const FVector& At)
{
	if (!A) return;
	if (Hostage.Get() == A) { A->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform); Hostage.Reset(); }
	if (ACharacter* C = Cast<ACharacter>(A))
	{
		if (UCharacterMovementComponent* M = C->GetCharacterMovement()) { M->StopMovementImmediately(); M->DisableMovement(); }
		if (UCapsuleComponent* Cap = C->GetCapsuleComponent()) Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	USkeletalMeshComponent* Body = BodyOf(A);
	if (!Body) return;
	if (Body->GetPhysicsAsset())
	{
		if (!Body->IsSimulatingPhysics())
		{
			Body->SetCollisionProfileName(TEXT("Ragdoll"));
			Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Body->SetAllBodiesSimulatePhysics(true);
			Body->SetSimulatePhysics(true);
			Body->WakeAllRigidBodies();
		}
		Body->AddImpulse(Push, NAME_None, true);
	}
	else if (!A->Tags.Contains(TEXT("SunsetDown")))
	{
		A->Tags.Add(TEXT("SunsetDown"));
		Body->AddLocalRotation(FRotator(0.f, 0.f, 90.f));
		Body->AddWorldOffset(FVector(0, 0, -60.f));
	}
}

// Something the police care about happened: if they can see it, the wanted level goes up at once; if not, someone may call them.
void ASunsetCityDirector::Alarm(const FVector& Where, int32 Stars, const TCHAR* Why)
{
	FightNear = GetWorld()->GetTimeSeconds();
	FightAt = Where;
	if (bAnySees) { if (Wanted < Stars) SetWanted(Stars, Why); }
	else if (Wanted == 0 && CallDelay < 0.f) CallDelay = Stars >= 2 ? 3.f : 6.f;
}

void ASunsetCityDirector::UpdatePeople(float Dt)
{
	UWorld* W = GetWorld();
	const double Now = W->GetTimeSeconds();
	for (int32 i = People.Num() - 1; i >= 0; --i)
	{
		if (!People[i].Actor.IsValid()) People.RemoveAt(i);
	}

	// a fight or shooting nearby: people with a gun close by join in
	static float Scan = 0.f;
	Scan -= Dt;
	if (Now - FightNear < 12.0 && Scan <= 0.f && bOnFoot)
	{
		Scan = 0.5f;
		TArray<FOverlapResult> Near;
		FCollisionObjectQueryParams O;
		O.AddObjectTypesToQuery(ECC_Pawn);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetCrowd), false, PlayerPawn.Get());
		W->OverlapMultiByObjectType(Near, FightAt, FQuat::Identity, O, FCollisionShape::MakeSphere(3000.f), Q);
		for (const FOverlapResult& R : Near)
		{
			AActor* A = R.GetActor();
			if (!IsPerson(A) || A == Hostage.Get() || OfficerOf(A) || A->IsHidden()) continue;
			const FSunsetBody* Had = BodyFor(A);
			if (((Had ? Had->Own : GetTypeHash(A->GetFName())) % 9u) != 0u || (Had && (Had->IsDown() || !Had->bRises))) continue;
			FSunsetPerson& P = PersonOf(A);
			if (!P.bDown && !P.bFighting && Clear(A->GetActorLocation() + FVector(0, 0, 60), PlayerEye, A, PlayerPawn.Get()))
			{
				P.bFighting = true;
				DrawOn(Cast<ACharacter>(A));
				Note(TEXT("Someone in the street has a gun!"));
				break;          // (one at a time)
			}
		}
	}

	// the ones fighting stand, turn to you and shoot when they can see you
	for (FSunsetPerson& P : People)
	{
		AActor* A = P.Actor.Get();
		P.Since += Dt;
		if (!A || P.bDown || !P.bFighting) continue;
		if (P.Since > 40.f || Wanted >= 4) { P.bFighting = false; continue; }          // (they give up, or leave it to the police)
		if (const FSunsetBody* B = BodyFor(A); B && B->Gun.IsValid()) { P.bFighting = B->Mind == SunsetHurt::Fights; continue; }          // (one of ours: SunsetCityFight.cpp)
		const FVector L = A->GetActorLocation();
		const float Dist = FVector::Dist(L, PlayerLoc);
		if (Dist > 4500.f || bOtherPawn || SlowMo > 0.f) continue;
		if (ACharacter* C = Cast<ACharacter>(A)) if (UCharacterMovementComponent* M = C->GetCharacterMovement()) M->DisableMovement();
		FRotator Face = (PlayerLoc - L).GetSafeNormal2D().Rotation();
		A->SetActorRotation(FRotator(0.f, Face.Yaw, 0.f));
		P.ShotTimer -= Dt;
		if (P.ShotTimer > 0.f) continue;
		P.ShotTimer = FMath::FRandRange(0.9f, 1.7f);
		const FVector From = HandOf(A, L + FVector(0, 0, 50)) + (PlayerEye - L).GetSafeNormal() * 30.f;
		if (!Clear(From, PlayerEye, A, PlayerPawn.Get())) continue;          // (never through a wall)
		float Chance = 0.32f * (1.f - FMath::Clamp(Dist / 4500.f, 0.f, 0.8f));
		if (bDucking || bRolling) Chance *= 0.5f;
		if (PlayerVel.Size() > 400.f) Chance *= 0.7f;
		const bool bHits = FMath::FRand() < Chance;
		FVector End = PlayerEye - FVector(0, 0, 30);
		if (!bHits) End += FMath::VRand() * FMath::FRandRange(80.f, 200.f);
		Tracer(From, End, false);
		MuzzleFlash(1, nullptr, From, (End - From).Rotation());
		if (!GunSound(1, From) && PlayerGun) PlayerGun->Bang(FMath::Clamp(0.7f - Dist / 7000.f, 0.15f, 0.7f));
		if (bHits) HurtMe(bInCar ? 3.f : 6.f, (End - From).GetSafeNormal() * 300.0, End, SunsetHurt::Shot);
	}

	// keep the list short: the oldest bodies are forgotten (they stay where they are)
	if (People.Num() > 60) People.RemoveAt(0, People.Num() - 60);
}

// ------------------------------------------------------------------------------------------------------------------------ grenades and rockets

// One of the projectiles that is not in the air, with its model and light (made the first time).
FSunsetProjectile& ASunsetCityDirector::NewProjectile(float LightReach)
{
	FSunsetProjectile* G = nullptr;
	for (FSunsetProjectile& P : Projectiles) if (!P.bLive) { G = &P; break; }
	if (!G) G = &Projectiles.AddDefaulted_GetRef();
	if (!G->Mesh)
	{
		G->Mesh = NewObject<UStaticMeshComponent>(this);
		G->Mesh->SetMobility(EComponentMobility::Movable);
		G->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->Mesh->SetupAttachment(GetRootComponent());
		G->Mesh->SetUsingAbsoluteLocation(true);
		G->Mesh->SetUsingAbsoluteRotation(true);
		G->Mesh->SetUsingAbsoluteScale(true);
		G->Mesh->RegisterComponent();
		G->Light = NewObject<UPointLightComponent>(this);
		G->Light->SetMobility(EComponentMobility::Movable);
		G->Light->SetupAttachment(GetRootComponent());
		G->Light->SetUsingAbsoluteLocation(true);
		G->Light->SetIntensityUnits(ELightUnits::Candelas);
		G->Light->SetCastShadows(false);
		G->Light->RegisterComponent();
	}
	G->Light->SetAttenuationRadius(LightReach);
	G->Mesh->EmptyOverrideMaterials();
	G->Mesh->SetVisibility(true);
	G->bLive = true;
	G->Age = 0.f;
	G->High = 0.f;
	G->Spin = FVector::ZeroVector;
	G->Tail.Reset();
	return *G;
}

void ASunsetCityDirector::ThrowGrenade()
{
	if (!bOnFoot || Grenades <= 0 || MeleeCooldown > 0.f || !PlayerPawn.Get()) { if (Grenades <= 0) Note(TEXT("No grenades left.")); return; }
	--Grenades;
	MeleeCooldown = 0.8f;
	PlayAction(TEXT("Throw"));
	FSunsetProjectile& G = NewProjectile(400.f);
	const FVector Aim = CamRot.Vector();
	G.Pos = Muzzle(PlayerEye + Aim * 1000.f);
	G.Vel = Aim * 1500.f + FVector(0, 0, 380.f) + PlayerVel * 0.5f;
	G.Fuse = 2.4f;
	G.bRocket = false;
	UStaticMesh* Real = RoomMesh("SCM_g_grenade_body_X");
	G.bReal = Real != nullptr;
	if (Real)
	{
		G.Mesh->SetStaticMesh(Real);
		G.Mesh->SetWorldScale3D(FVector(1.f));
		G.High = float(Real->GetBounds().BoxExtent.Z) * 2.f;
		G.Spin = FVector::CrossProduct(FVector::UpVector, Aim) * FMath::FRandRange(7.f, 12.f) + FMath::VRand() * 3.f;
		G.Light->SetIntensity(0.f);
		return;
	}
	G.Mesh->SetStaticMesh(Sphere ? Sphere.Get() : Cube.Get());
	G.Mesh->SetWorldScale3D(FVector(0.09f));
	G.Mesh->SetMaterial(0, Paint(Glow, this, FLinearColor(0.02f, 0.025f, 0.015f)));
	G.Light->SetLightColor(FLinearColor(1.f, 0.05f, 0.02f));
	G.Light->SetIntensity(30.f);
}

void ASunsetCityDirector::LaunchRocket()
{
	if (Reload > 0.f || Cooldown > 0.f || !PlayerPawn.Get()) return;
	if (Mag[4] <= 0) { StartReload(); return; }
	--Mag[4];
	Cooldown = Guns[4].Rate;
	SinceShot = 0.f;
	PlayAction(TEXT("FireRocket"), TEXT("FireRifle"));
	BodyShot(1.2f);
	FVector Start, Dir;
	AimTrace(Start, Dir, bAiming ? 0.f : 0.01f);
	FHitResult H;
	const FVector Target = ShotTrace(Start, Start + Dir * 40000.f, H) ? FVector(H.ImpactPoint) : Start + Dir * 40000.f;
	FSunsetProjectile& R = NewProjectile(1800.f);
	R.Pos = Muzzle(Target);
	const FVector Along = (Target - R.Pos).GetSafeNormal();
	R.Vel = Along * RocketFrom;
	R.Fuse = 6.f;
	R.bRocket = true;
	UStaticMesh* Real = RoomMesh("SCM_g_rocket_rocket_X");
	R.bReal = Real != nullptr;
	const bool bTail = Effects.IsValid() && Effects->Has(FSunsetBlasts::Trail);
	if (Real)
	{
		R.Mesh->SetStaticMesh(Real);
		R.Mesh->SetWorldScale3D(FVector(1.f));
		R.High = float(Real->GetBounds().BoxExtent.Z) * 2.f;
	}
	else
	{
		R.Mesh->SetStaticMesh(Cube);
		R.Mesh->SetWorldScale3D(FVector(0.5f, 0.06f, 0.06f));
		R.Mesh->SetMaterial(0, Paint(bTail ? Glow.Get() : GlowAdd.Get(), this, bTail ? FLinearColor(0.03f, 0.035f, 0.025f) : FLinearColor(40.f, 14.f, 3.f)));
	}
	R.Mesh->SetWorldLocationAndRotation(R.Pos - Along.Rotation().Quaternion().GetUpVector() * R.High * 0.5f, Along.Rotation());
	R.Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
	R.Light->SetIntensity(9000.f);
	if (bTail)
	{
		R.Tail = Effects->Show(GetWorld(), FSunsetBlasts::Trail, R.Pos - Along * 45.0, Along.Rotation(), 1.f, R.Mesh);
		// the flame out of the launcher's back, and the dust it throws up behind
		const bool bHeld = HandGun.IsValid() && HandGun->IsShown() && HandGun->Kit;
		const FVector Back = bHeld ? HandGun->Place(HandGun->Kit->Port) : R.Pos - Along * 110.0;
		Effects->Show(GetWorld(), FSunsetBlasts::Muzzle, Back, (-Along).Rotation(), 2.6f, nullptr, true);
		Effects->Show(GetWorld(), FSunsetBlasts::Muzzle, R.Pos, Along.Rotation(), 1.6f, nullptr, true);
		FHitResult Floor;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetBackBlast), false, PlayerPawn.Get());
		Q.AddIgnoredActor(this);
		if (GetWorld()->LineTraceSingleByChannel(Floor, Back - Along * 60.0, Back - Along * 170.0 - FVector(0, 0, 320), ECC_Visibility, Q))
			Effects->Show(GetWorld(), FSunsetBlasts::HitStone, FVector(Floor.ImpactPoint) + FVector(Floor.ImpactNormal), FVector(Floor.ImpactNormal).Rotation(), 2.2f);
		Effects->Flash(this, R.Pos - Along * 40.0, 60000.f, 12000.f, 0.35f, 2500.f);
	}
	if (Effects.IsValid() && Effects->Hears(FSunsetBlasts::ShotgunNear))
	{
		Effects->Play(FSunsetBlasts::ShotgunNear, R.Pos, 0.9f, 0.62f, FSunsetBlasts::ShotHeard);
		Effects->Play(FSunsetBlasts::Whoosh, R.Pos, 1.f, 0.8f, FSunsetBlasts::ShotHeard);
		Effects->Play(FSunsetBlasts::BoomAir, R.Pos, 0.35f, 1.35f, FSunsetBlasts::ShotHeard);
	}
	else if (PlayerGun) PlayerGun->Bang(Guns[4].Loud);
	Rumble(0.6f, 0.25f, true);
	FightNear = GetWorld()->GetTimeSeconds();
	FightAt = PlayerLoc;
	if (Mag[4] == 0) StartReload();
}

void ASunsetCityDirector::UpdateProjectiles(float Dt)
{
	for (int32 i = 0; i < Projectiles.Num(); ++i)
	{
		if (!Projectiles[i].bLive) continue;
		FVector Burst = FVector::ZeroVector;
		int32 Goes = -1;          // (what goes off, once this one is dealt with: an explosion may do anything)
		{
			FSunsetProjectile& P = Projectiles[i];
			P.Fuse -= Dt;
			P.Age += Dt;
			if (P.bRocket) P.Vel = P.Vel.GetSafeNormal() * FMath::Min(RocketMost, RocketFrom + RocketGains * P.Age);          // (it gathers speed)
			else P.Vel.Z -= 980.f * Dt;
			const FVector Next = P.Pos + P.Vel * Dt;
			FHitResult H;
			const bool bHit = !P.Vel.IsNearlyZero() && ShotTrace(P.Pos, Next, H);
			if (P.bRocket)
			{
				if (bHit || P.Fuse <= 0.f) { P.bLive = false; Goes = 1; Burst = bHit ? FVector(H.ImpactPoint) + H.ImpactNormal * 20.f : P.Pos; }
				else P.Pos = Next;
			}
			else
			{
				if (bHit)
				{
					// a bounce, losing most of its speed
					const float Hard = float(-FVector::DotProduct(P.Vel, H.ImpactNormal));
					P.Pos = FVector(H.ImpactPoint) + H.ImpactNormal * 6.f;
					P.Vel = P.Vel.MirrorByVector(H.ImpactNormal) * 0.4f;
					P.Spin *= 0.45f;
					if (P.Vel.Size() < 80.f) { P.Vel = FVector::ZeroVector; P.Spin = FVector::ZeroVector; }
					if (Hard > 120.f && Effects.IsValid()) Effects->Play(FSunsetBlasts::ShotgunHand, P.Pos, FMath::Clamp(Hard / 1500.f, 0.1f, 0.5f), 1.5f);
				}
				else P.Pos = Next;
				if (P.Fuse <= 0.f) { P.bLive = false; Goes = 0; Burst = P.Pos + FVector(0, 0, 20); }
			}
			if (P.Mesh)
			{
				P.Mesh->SetVisibility(P.bLive);
				if (P.bLive && P.bRocket)
				{
					// (it spins about itself, and swings a little off its line once it is well away)
					const FRotator Way = P.Vel.Rotation();
					const FRotationMatrix Axes(Way);
					const double Off = 14.0 * FMath::Clamp(P.Age / 0.7f, 0.f, 1.f), Round = double(P.Age) * 17.0;
					const FVector At = P.Pos + (Axes.GetUnitAxis(EAxis::Y) * FMath::Cos(Round) + Axes.GetUnitAxis(EAxis::Z) * FMath::Sin(Round)) * Off;
					const FQuat Turn = FQuat(Axes.GetUnitAxis(EAxis::X), double(P.Age) * 9.0) * Way.Quaternion();
					P.Mesh->SetWorldLocationAndRotation(At - Turn.GetUpVector() * P.High * 0.5, Turn);
				}
				else if (P.bLive && P.bReal)
				{
					const FQuat Turn = FQuat(P.Spin.GetSafeNormal(), P.Spin.Size() * Dt) * P.Mesh->GetComponentQuat();
					P.Mesh->SetWorldLocationAndRotation(P.Pos - Turn.GetUpVector() * P.High * 0.5, Turn);
				}
				else if (P.bLive) P.Mesh->SetWorldLocationAndRotation(P.Pos, P.Vel.IsNearlyZero() ? FRotator::ZeroRotator : P.Vel.Rotation());
			}
			if (P.Light)
			{
				P.Light->SetWorldLocation(P.bRocket ? P.Pos - P.Vel.GetSafeNormal() * 60.0 : P.Pos);
				// (a grenade without its real model has a light that blinks faster as the fuse runs down)
				if (!P.bLive) P.Light->SetIntensity(0.f);
				else if (!P.bRocket && !P.bReal) P.Light->SetIntensity(FMath::Frac(P.Fuse * (P.Fuse < 1.f ? 6.f : 2.f)) < 0.5f ? 40.f : 0.f);
			}
			if (!P.bLive)
			{
				// (its smoke hangs in the air behind it, and thins out by itself)
				if (UNiagaraComponent* Tail = P.Tail.Get()) { Tail->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform); Tail->Deactivate(); }
				P.Tail.Reset();
			}
		}
		if (Goes == 1) Explode(Burst, 650.f, 220.f, 1);
		else if (Goes == 0) Explode(Burst, 560.f, 190.f, 0);
	}
}

// ------------------------------------------------------------------------------------------------------------------------ hostages

void ASunsetCityDirector::ToggleHostage()
{
	if (Hostage.IsValid()) { ReleaseHostage(false); return; }
	if (!bOnFoot || !PlayerPawn.Get()) return;
	FVector F = CamRot.Vector();
	F.Z = 0.f;
	F = F.GetSafeNormal();
	TArray<FOverlapResult> Near;
	FCollisionObjectQueryParams O;
	O.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetGrab), false, PlayerPawn.Get());
	GetWorld()->OverlapMultiByObjectType(Near, PlayerLoc, FQuat::Identity, O, FCollisionShape::MakeSphere(230.f), Q);
	AActor* Best = nullptr;
	float BestD = 1e9f;
	for (const FOverlapResult& R : Near)
	{
		AActor* A = R.GetActor();
		if (!IsPerson(A) || OfficerOf(A)) continue;          // (not a police officer)
		FSunsetPerson* P = nullptr;
		for (FSunsetPerson& X : People) if (X.Actor.Get() == A) P = &X;
		if ((P && P->bDown) || IsDown(A) || A->IsHidden()) continue;
		const FVector D = A->GetActorLocation() - PlayerLoc;
		if (FVector::DotProduct(D.GetSafeNormal2D(), F) < 0.2f) continue;
		const float Dist = float(D.Size2D());
		if (Dist < BestD) { BestD = Dist; Best = A; }
	}
	if (!Best) { Note(TEXT("Walk up behind someone, face them and press T to grab them.")); return; }
	if (ACharacter* Ours = StandIn(Cast<ACharacter>(Best))) Best = Ours;          // (someone of the crowd: the game moves them from now on)
	FSunsetPerson& P = PersonOf(Best);
	P.bFighting = false;
	P.Since = 0.f;
	if (FSunsetBody* B = BodyFor(Best)) { B->Mind = SunsetHurt::Calm; B->Swing.Reset(); }
	if (USunsetPersonAnim* Anim = PersonAnim(Best)) { Anim->Undo(0.2f); Anim->bAiming = false; Anim->bHandsUp = true; }          // (their hands go up)
	if (ACharacter* C = Cast<ACharacter>(Best))
	{
		if (UCharacterMovementComponent* M = C->GetCharacterMovement()) { M->StopMovementImmediately(); M->DisableMovement(); }
		if (UCapsuleComponent* Cap = C->GetCapsuleComponent()) Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Best->AttachToActor(PlayerPawn.Get(), FAttachmentTransformRules::KeepWorldTransform);
	// held close in front, facing the same way, the left arm round their neck (the hostage holds in the Moves folder have them 30 cm ahead)
	if (const USceneComponent* Grabbed = Best->GetRootComponent())
	{
		Best->SetActorRelativeLocation(FVector(30.0, 0.0, Grabbed->GetRelativeLocation().Z));
		Best->SetActorRelativeRotation(FRotator::ZeroRotator);
	}
	Hostage = Best;
	if (Weapon >= 2 && Weapon <= 4) { Weapon = 1; Reload = 0.f; }
	Say(TEXT("HOSTAGE"), TEXT("The police will not shoot while you hold them.  T: let go"));
	Alarm(PlayerLoc, 2, TEXT("Hostage taken: the police saw it"));
}

void ASunsetCityDirector::ReleaseHostage(bool bQuiet)
{
	AActor* A = Hostage.Get();
	Hostage.Reset();
	if (!A) return;
	A->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	bool bDown = false;
	for (const FSunsetPerson& P : People) if (P.Actor.Get() == A) bDown = P.bDown;
	if (USunsetPersonAnim* Anim = PersonAnim(A)) Anim->bHandsUp = false;
	if (FSunsetBody* B = BodyFor(A)) { bDown = false; B->Mind = SunsetHurt::Runs; B->MindFor = 0.f; }          // (away, as fast as they can)
	if (!bDown)
	{
		if (ACharacter* C = Cast<ACharacter>(A))
		{
			if (UCapsuleComponent* Cap = C->GetCapsuleComponent()) Cap->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			if (UCharacterMovementComponent* M = C->GetCharacterMovement()) M->SetMovementMode(MOVE_Walking);
		}
	}
	if (!bQuiet) Note(TEXT("You let them go."));
}

void ASunsetCityDirector::UpdateHostage(float Dt)
{
	AActor* A = Hostage.Get();
	if (!A) return;
	if (!bOnFoot || !PlayerPawn.Get() || A->GetAttachParentActor() != PlayerPawn.Get()) { ReleaseHostage(false); return; }
	// held in front of you, facing the same way
	A->SetActorRelativeLocation(FVector(65.f, 12.f, 0.f));
	A->SetActorRelativeRotation(FRotator::ZeroRotator);
}

// ------------------------------------------------------------------------------------------------------------------------ ducking, the gun in hand, starting again

void ASunsetCityDirector::UpdateDuck(APlayerController* PC)
{
	const bool bWant = bOnFoot && !PlayerDown() && Controls.Down(PC, ESunsetAct::Duck);
	if (bWant == bDucking) return;
	bDucking = bWant;
	if (ACharacter* C = Cast<ACharacter>(PlayerPawn.Get()))
	{
		if (UCharacterMovementComponent* M = C->GetCharacterMovement()) M->GetNavAgentPropertiesRef().bCanCrouch = true;
		if (bWant) C->Crouch(); else C->UnCrouch();
	}
}

void ASunsetCityDirector::ResetCombat()
{
	for (int32 i = 0; i < 6; ++i) { Mag[i] = Guns[i].MagSize; Spare[i] = StartSpare[i]; }
	Grenades = StartGrenades;
	Reload = 0.f;
	Cooldown = 0.f;
	ReleaseHostage(true);
	for (FSunsetPerson& P : People) P.bFighting = false;
	if (Bodies.IsValid()) for (FSunsetBody& B : Bodies->All) if (B.Mind == SunsetHurt::Fights) { B.Mind = SunsetHurt::Runs; B.MindFor = 8.f; }
}
