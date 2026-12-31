// Sunset City's game, on top of City Sample: one of these is put in the world when a city is played (see SunsetCitySubsystem).
//
//   Money and weapons (SunsetCityCombat.cpp): fists, pistol, submachine gun, shotgun, rocket launcher, knife, grenades; kicks, ducking and
//   hostages. People in the street can be hurt, and a few carry a pistol and fight back. Left mouse fires, right mouse aims. Only on foot.
//   Hold-ups: face a shop front or a cash machine (any street-level wall) and press E; stay close for seven seconds. Each place can be
//   held up once every few minutes.
//   A wanted level of one to five stars: gunfire that is heard, shooting at the police and hold-ups raise it. Police cars (City Sample's
//   own cars with a light bar, flashing red and blue lights and a siren) come for you, following the way you went. At one star they try to
//   arrest you (stay still next to one and you are busted); from two stars they shoot, but only when they can see you: never through a wall.
//   Get out of their sight long enough and they lose you. A car that stops near you lets out officers on foot (SunsetCityOfficers.cpp).
//   Busted or wasted: the custody desk (the charges, the fine) or the hospital, then out where the game began.
//   With your fists, E at a shop front is the shop; J the jobs; B a waypoint on the radar; N the car radio (SunsetCityStreet.cpp, SunsetCityRadio.cpp).
//   Two towns outside the city, a beach and a desert one, a taxi ride away: J (SunsetCityAreas.cpp).
//   With the interiors installed, the city's buildings have doors (SunsetCityDoors.cpp): E opens one and you walk in. Shops, a liquor store, a
//   diner, a jeweller's, a bank, an office, someone's house, apartments and garages to buy, boxing gyms (SunsetCityInteriors.cpp), and what can
//   be taken in them (SunsetCityRobbery.cpp).
//   9 or F10 changes the graphics preset (Fast, Ultra, Cinematic); H or F1 shows the keys; M (or F2, or holding Create on the controller) opens
//   SETTINGS: the graphics, and every key and button.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SunsetCityBinds.h"
#include "SunsetCityDirector.generated.h"

class APawn;
class APlayerController;
class UChaosVehicleMovementComponent;
class UPointLightComponent;
class UNiagaraComponent;
class UDirectionalLightComponent;
class UStaticMeshComponent;
class USceneComponent;
class UProceduralMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USunsetCitySynth;
class SSunsetCityHud;
class UAnimMontage;
class UAnimInstance;
class USkeletalMeshComponent;
class USunsetArmedAnim;
class USunsetBodyAnim;
class USunsetLook;
class USunsetPersonAnim;
class USkeletalMesh;
struct FSunsetMoveBook;
struct FPostProcessSettings;
class ACameraActor;
class UPostProcessComponent;
class UPrimitiveComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class ACharacter;
class USunsetCityRadio;
class UAnimSequenceBase;
struct FHitResult;
struct FSunsetBlasts;
struct FSunsetBodies;
struct FSunsetBody;
struct FSunsetGunModel;
struct FSunsetSteps;
struct FSunsetTour;
struct FSunsetJumping;
struct FSunsetWay;
struct FSunsetWhole;
struct FStreamableHandle;
namespace SunsetHurt { struct FHit; }

USTRUCT()
struct FSunsetCop
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<APawn> Car = nullptr;
	UPROPERTY() TObjectPtr<UChaosVehicleMovementComponent> Move = nullptr;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;            // red, blue
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Lamps;         // the light bar's red and blue halves
	UPROPERTY() TObjectPtr<USunsetCitySynth> Siren = nullptr;
	UPROPERTY() TObjectPtr<USunsetCitySynth> Gun = nullptr;

	int32 Health = 8;
	int32 TrailIndex = -1;
	float StuckTime = 0.f, ReverseTime = 0.f, ReverseSteer = 0.f, ShotTimer = 1.5f, Idle = 0.f, Flash = 0.f;
	bool bWrecked = false, bSees = false;
	int32 Dropped = 0;           // officers who got out on foot (the car waits, parked, until they are back in)
	int32 Back = 0;              // (of those, how many are back in)
	float DropWait = 0.f;
};

// A police officer on foot, out of a police car that has stopped near you (SunsetCityOfficers.cpp): one of City Sample's people (their look
// copied from the street: SunsetCityPeople.cpp) with a pistol.
USTRUCT()
struct FSunsetOfficer
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<ACharacter> Body = nullptr;
	UPROPERTY() TObjectPtr<USceneComponent> Gun = nullptr;          // (the pistol)
	TSharedPtr<FSunsetGunModel> Pistol;                      // (from its real parts, if they are there)
	float SinceShot = 100.f;
	FVector Muzzle = FVector::ZeroVector;                    // (where a shot leaves it, in its own space)
	UPROPERTY() TObjectPtr<APawn> Car = nullptr;            // the car they came in (they go back to it)
	float Health = 100.f;
	bool bDown = false, bSees = false;
	float ShotTimer = 1.5f, Idle = 0.f, StuckTime = 0.f, Strafe = 0.f, StrafeTime = 0.f, NextStrafe = 3.f;
	FVector LastSeen = FVector::ZeroVector;                  // where they last saw you (they go there, then along the way you went)
};

USTRUCT()
struct FSunsetTracer
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light = nullptr;
	FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
	float Life = 0.f;
};

// Something small that has fallen from a gun: a spent case, a magazine.
USTRUCT()
struct FSunsetDropped
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
	FVector Vel = FVector::ZeroVector, Spin = FVector::ZeroVector;
	float Life = 0.f;
	bool bLies = false;
};

// Someone in the street the player has hurt, or who has a gun and fights back (City Sample's crowd: the people near the camera are actors).
USTRUCT()
struct FSunsetPerson
{
	GENERATED_BODY()

	UPROPERTY() TWeakObjectPtr<AActor> Actor;
	float Health = 100.f;
	bool bDown = false;          // dead or knocked out: lying in the street
	bool bArmed = false;         // has a pistol (about one in nine)
	bool bFighting = false;      // shooting back at the player
	float ShotTimer = 1.f;
	float Since = 0.f;           // seconds since anything happened to them
};

// A rocket in flight or a thrown grenade.
USTRUCT()
struct FSunsetProjectile
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light = nullptr;
	FVector Pos = FVector::ZeroVector, Vel = FVector::ZeroVector;
	float Fuse = 0.f;
	bool bRocket = false;
	bool bLive = false;
	bool bReal = false;                          // (its real model is there)
	float Age = 0.f, High = 0.f;                 // (how long it has been going; its model's height: the models stand on their origin)
	FVector Spin = FVector::ZeroVector;          // (a grenade tumbles)
	TWeakObjectPtr<UNiagaraComponent> Tail;      // (a rocket's flame and smoke)
};

// The plain fireball of an explosion, growing and fading (where the real effects are not there: SunsetCityBlast.cpp).
USTRUCT()
struct FSunsetBlast
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light = nullptr;
	FVector Pos = FVector::ZeroVector;
	float Radius = 500.f;
	float Life = 0.f;
};

// Something on the radar.
enum class ESunsetBlip : uint8 { CopRed, CopBlue, CopOff, Officer, Armed, Target, Waypoint, Home, Garage, Place };
struct FSunsetBlip
{
	FVector2D At = FVector2D::ZeroVector;      // (in the camera's frame: x to the right, y down the screen, in cm from the player)
	ESunsetBlip Kind = ESunsetBlip::Home;
	TCHAR Letter = 0;                          // (a Place: $ a bank, J a jeweller's...)
};

// A shop front or a door on one of the city's buildings (SunsetCityDoors.cpp).
USTRUCT()
struct FSunsetFront
{
	GENERATED_BODY()

	FVector At = FVector::ZeroVector;            // the middle of the doorway, on the ground, at the wall
	float Yaw = 0.f;                             // which way is in
	int32 Front = 0, Place = 0;                  // (SunsetInteriorData::Fronts, SunsetRooms::EPlace)
	uint32 Seed = 0;
	uint32 Taken = 0;                            // what has been taken inside, a bit for each thing, and when
	double RobbedAt = -1.0e6;
	UPROPERTY() TObjectPtr<AActor> Actor = nullptr;                    // (while it is up: near you)
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Leaf = nullptr;       // the door itself, which opens
	UPROPERTY() TObjectPtr<UPrimitiveComponent> Block = nullptr;       // (what stops you walking into it while it is shut)

	FTransform Frame() const { return FTransform(FRotator(0.f, Yaw, 0.f), At); }          // (door space: x into the building, y along the wall)
	FVector StandAt() const { return At - FRotator(0.f, Yaw, 0.f).Vector() * 150.0 + FVector(0.0, 0.0, 95.0); }
};

// Part of a room that goes when something in it is taken: the thing itself, or the glass in front of it (SunsetCityRobbery.cpp).
USTRUCT()
struct FSunsetTake
{
	GENERATED_BODY()

	int32 Number = 0;
	bool bGlass = false, bShards = false;          // (in front of it; what is left of that when it is broken)
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Part = nullptr;
};

// Someone walking about in a town outside the city, something there that turns (the big wheel and what hangs from it, the wind pump), and
// something that floats (SunsetCityAreas.cpp).
struct FSunsetTowner
{
	TWeakObjectPtr<ACharacter> Body;
	int32 Round = 0, Corner = 0, Way = 1;          // (the walk they are on, the corner they are going to, and which way round)
	float Speed = 140.f, Pause = 0.f, Stuck = 0.f, Aside = 0.f, AsideWay = 1.f, Feel = 0.f, Turn = 0.f;
};
struct FSunsetTurning
{
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Parts, Hung;
	FVector At = FVector::ZeroVector;
	float Speed = 0.f, Radius = 0.f, Angle = 0.f;
};
struct FSunsetFloating
{
	TWeakObjectPtr<UStaticMeshComponent> Part;
	FVector At = FVector::ZeroVector;
	float Yaw = 0.f;
};

// What the HUD shows (filled in every frame).
struct FSunsetHudState
{
	bool bHidden = false;        // (nothing on the screen: for pictures)
	int64 Money = 0;
	int32 Wanted = 0;
	bool bSeen = false;
	float Health = 100.f;
	float Armour = 0.f;
	int32 Ammo = 12;
	int32 Spare = 0;             // rounds left to reload with (-1: no limit)
	bool bShowAmmo = true;       // (not for the fists and the knife)
	FString Weapon;
	int32 Grenades = 0;
	bool bHostage = false;
	bool bDucking = false;
	bool bCrosshair = true;
	bool bReloading = false;
	bool bOnFoot = true;
	bool bAiming = false;
	float Progress = -1.f;          // a hold-up or an arrest under way (0..1), or -1
	FString ProgressText;
	FString Big, Small;
	float BigTime = 0.f, SmallTime = 0.f;
	float Hurt = 0.f;
	bool bHelp = false;
	FString Preset;
	float Custody = -1.f;           // after BUSTED or WASTED: the custody (or hospital) screen, how far through it (0..1), or -1
	float CustodyAlpha = 0.f;
	FString CustodyTitle, CustodyFoot;
	TArray<FString> CustodyLines;
	// the radar (bottom left): what is around, and the way you came
	TArray<FSunsetBlip> Blips;
	TArray<FVector2D> RadarTrail;
	float RadarRange = 12000.f;                // (cm from the centre to the edge)
	float RadarHeading = 0.f;                  // (which way the player faces, in degrees from straight up)
	bool bRadar = true;
	FString Waypoint;                          // "WAYPOINT 340 m" (empty: none)
	FString Job;                               // the job under way and how it is going (empty: none)
	FString Radio;                             // the station, for a moment after it changes
	float RadioTime = 0.f;
	// a menu over the paused game: the shop, the jobs
	bool bMenu = false;
	FString MenuTitle, MenuFoot, MenuMessage;
	TArray<FString> MenuItems, MenuPrices;
	TArray<bool> MenuDim;
	int32 MenuCursor = 0;
	// the interiors: what E does here (at a door, or inside), and the screen going dark on the way in or out (0..1)
	FString Prompt;
	float Fade = 0.f;
};

UCLASS(NotPlaceable, Transient)
class SUNSETCITYGAME_API ASunsetCityDirector : public AActor
{
	GENERATED_BODY()

public:
	ASunsetCityDirector();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	void SetWanted(int32 Stars, const TCHAR* Why = nullptr);
	void AddMoney(int64 Amount);
	const FSunsetHudState& HudState() const { return Hud; }
	const FSunsetControls& GetControls() const { return Controls; }

private:
	// the player
	void ReadPlayer(APlayerController* PC);
	void UpdateTrail();
	void HandleKeys(APlayerController* PC, float Dt);
	void StartHoldUp(APlayerController* PC);
	void UpdateHoldUp(float Dt);
	void UpdateHealth(float Dt);
	// The PS controller's light bar, player lights and (PS5) adaptive triggers, from how things stand (bPlaying false: a menu, paused, the cells).
	void UpdatePadLook(bool bPlaying);
	void Hurt(float Amount);
	void HurtMe(float Amount, const FVector& Push, const FVector& At, int32 How);          // (How: SunsetHurt::EHow)
	void Busted();
	void Wasted();
	void EndOfChase(const FString& Text, int64 Fine);
	void StartCustody(APlayerController* PC);
	void UpdateCustody(APlayerController* PC, float Real);
	void AddCharge(const TCHAR* Why);

	// the police
	void FindPoliceCars();
	void UpdateWanted(float Dt);
	bool SpawnCop();
	bool PlaceForCop(FVector& OutLoc, FRotator& OutRot) const;
	void DressCop(FSunsetCop& Cop);
	void DriveCop(FSunsetCop& Cop, float Dt);
	void CopShoots(FSunsetCop& Cop);
	void WreckCop(FSunsetCop& Cop);
	void RemoveCop(int32 Index);
	FSunsetCop* CopOf(const AActor* Actor);

	// combat (SunsetCityCombat.cpp): the guns, the knife, fists and kicks, grenades and rockets, people who are hurt or fight back, hostages
	void CombatKeys(APlayerController* PC, float Real);
	void SelectWeapon(int32 Slot);
	void PullTrigger(APlayerController* PC, bool bHeld);
	void FireGun(APlayerController* PC);
	void Melee(bool bKick);
	void Blow();
	void UpdateBlows(float Real);
	void StartReload();
	void UpdateReload(float Real);
	void ThrowGrenade();
	void LaunchRocket();
	void UpdateProjectiles(float Dt);
	FSunsetProjectile& NewProjectile(float LightReach);

	// explosions, fire, burning cars, what guns sound like and what bullets knock out of things (SunsetCityBlast.cpp)
	void Explode(const FVector& At, float Radius, float Damage, int32 Kind = 0);
	void ShowBlast(const FVector& At, float Radius, int32 Kind);
	void PlainBlast(const FVector& At, float Radius);
	void UpdateBlasts(float Real);
	bool GunSound(int32 Which, const FVector& At);
	void MuzzleFlash(int32 Which, USceneComponent* On, const FVector& At, const FRotator& Way);
	void HitMark(const FHitResult& Hit, float Size = 1.f);
	bool IsCar(const AActor* A) const;
	void HitCar(AActor* Car, float Near, const FVector& From);
	void BlowCar(int32 Index);
	void UpdateWrecks(float Real);
	void UpdatePeople(float Dt);
	void UpdateHostage(float Dt);
	void ToggleHostage();
	void ReleaseHostage(bool bQuiet);
	void UpdateDuck(APlayerController* PC);
	void UpdateGunModel();
	void BuildGun(USkeletalMeshComponent* Hand);
	// (a weapon's model into a mesh, each paint a section: the rounds' sections into Rounds; false if it is not a gun, else its muzzle)
	bool FillWeaponMesh(UProceduralMeshComponent* Into, int32 ForWeapon, TArray<int32>* Rounds, FVector& OutMuzzle);
	bool BuiltMuzzle(FVector& Out) const;
	// the real models, put together from their parts (SunsetCityGunModel.cpp), and what falls from them
	bool UpdateHandGun(USkeletalMeshComponent* Hand);
	void SkinHandGun();
	void DropPiece(UStaticMesh* Mesh, const FTransform& From, const FVector& Vel, float Life);
	void UpdateDropped(float Dt);
	void ResetCombat();
	bool IsPerson(const AActor* A) const;
	FSunsetPerson& PersonOf(AActor* A);
	void HurtPerson(AActor* A, float Damage, const FVector& Push, const FVector& At, bool bKnockOutOnly, int32 How = 0, bool bYours = true);
	void FallDown(AActor* A, const FVector& Push, const FVector& At);
	void Alarm(const FVector& Where, int32 Stars, const TCHAR* Why);
	bool AimTrace(FVector& OutStart, FVector& OutDir, float Spread) const;
	bool ShotTrace(const FVector& From, const FVector& To, FHitResult& Out) const;
	FVector Muzzle(const FVector& Toward) const;

	// gun models and arm animations from Lyra (SunsetCityLyra.cpp; the one-click script copies them in and lists them in Saved\SunsetCityLyra.txt)
	void LoadLyra();
	UObject* LyraAsset(const TCHAR* Key) const;
	UAnimInstance* PlayerAnim() const;
	void LoadMyMoves();
	void PlayAction(const TCHAR* Key, const TCHAR* Fallback = nullptr, float Seconds = 0.f);
	void UpdateAnims(float Dt);
	USunsetArmedAnim* ArmedAnim() const;
	void UpdateArmed();
	void Disarm();

	// Sunset City's own moves, on the player (SunsetCityBody.cpp; the plugin's Moves folder, made from videos and from key poses): punches,
	// kicks, the knife, each weapon held, aimed, drawn, fired and reloaded, grenades thrown, hits taken
	void LoadMoves();
	bool PlayMove(const TCHAR* Group, float Seconds = 0.f);
	void BlowTimes(bool bFeet, TArray<float>& Out) const;          // (when the move just played lands its blows)
	void UpdateBody(float Dt);
	USunsetBodyAnim* BodyAnim() const;
	USunsetBodyAnim* StartBody();
	TSharedPtr<const FSunsetWay> OwnWay() const;
	TSharedPtr<const FSunsetWay> WayOfLook(const USunsetLook* Look) const;
	void OwnPace(ACharacter* C, const FSunsetWay* Way, double Leg, float Dt);
	float PaceOf(const ACharacter* Who, float Asked) const;
	void EndBody();
	void FaceCamera(ACharacter* C, bool bFace);
	void BodyShot(float Strength);
	bool PlayerCanUse(const UAnimSequenceBase* Anim) const;
	bool GunGrip(USkeletalMeshComponent* Hand, int32 ForWeapon, FTransform& Out) const;

	// jumping, over things, rolling and diving (SunsetCityJump.cpp)
	void JumpKey(APlayerController* PC);
	bool StartVault(APlayerController* PC, ACharacter* C, const FVector& Way);
	void StartRoll(ACharacter* C, const FVector& Way, bool bDive);
	void UpdateJump(float Dt);
	bool ComeDown(ACharacter* C, double High, bool bRolled);
	bool InJump() const;
	bool PlayByName(const TCHAR* MoveName, float Rate, bool bUnder);
	void UpdateGoing(float Dt);
	TSharedPtr<FSunsetJumping> Jumping;

	// being hurt, falling, going limp and getting up again, for you and everyone else (SunsetCityHurt.cpp)
	FSunsetBody* BodyFor(const AActor* Who, bool bMake = false);
	FSunsetWhole* WholeOf(const AActor* Who) const;
	bool IsDown(const AActor* Who) const;
	bool PlayerDown() const;
	ACharacter* StandIn(ACharacter* Who);
	void ForgetBody(int32 Index);
	void React(ACharacter* Who, int32 How, float Damage, float HealthWas, const FVector& Push, const FVector& At, bool bDies, bool bOut = false);
	void Jolt(ACharacter* Who, const SunsetHurt::FHit& Hit);
	void Decide(FSunsetBody& B);
	void GoLimp(FSunsetBody& B);
	void UpdateLimp(FSunsetBody& B, float Dt);
	bool GetUp(FSunsetBody& B);
	void StandUpNow(ACharacter* Who);
	void StillMe(bool bStill);
	void LetGunFall(ACharacter* Of, TSharedPtr<FSunsetGunModel>& Gun);
	void UpdateCarHits(float Dt);
	void Panic(const FVector& At, float Radius, float Seconds);
	void UpdateBodies(float Dt);

	// fights: your punches and kicks, and what everyone does about being hit or shot at (SunsetCityFight.cpp)
	bool SwingAt(bool bFoot);
	void UpdateSwing(float Dt);
	void LandBlow(double Reach, double High);
	float WalkOn(ACharacter* Who, FSunsetSteps& Steps, const FVector& Target, float Speed, float Dt);
	void GivePistol(ACharacter* Who, USceneComponent*& OutGun, FVector& OutMuzzle, TSharedPtr<FSunsetGunModel>& OutPistol);
	ACharacter* DrawOn(ACharacter* Who);
	void ShotAtYou(ACharacter* Who, USceneComponent* Gun, const FVector& At, FSunsetGunModel* Pistol, float Chance, float Hurts);
	void UpdateMind(FSunsetBody& B, float Dt);
	void TheirBlow(FSunsetBody& B, double Reach, double High);

	// police on foot (SunsetCityOfficers.cpp): out of a car that has stopped near you; at one star they come to arrest you, from two they shoot
	void UpdateOfficers(float Dt);
	void DropOfficers(FSunsetCop& Cop);
	ACharacter* SpawnOfficer(const FVector& Ground, float Yaw, USceneComponent*& OutGun, FVector& OutMuzzle, TSharedPtr<FSunsetGunModel>& OutPistol);
	float WalkOfficer(FSunsetOfficer& Off, const FVector& Target, float Speed, float Dt);
	void OfficerShoots(FSunsetOfficer& Off, float Dist);
	bool HurtOfficer(AActor* A, float Damage, const FVector& Push, const FVector& At, int32 How, bool bYours);
	FSunsetOfficer* OfficerOf(const AActor* A);
	int32 CrewOut(const APawn* Car) const;
	void RemoveOfficer(int32 Index);

	// people's looks (SunsetCityPeople.cpp): copied from City Sample's people in the street as you pass them, and worn by the police on foot,
	// the clerks and the teller, and by you: always Ace (P: what he wears, kept between games)
	void UpdateLooks(float Real);
	void UpdateCast(float Real);
	USunsetLook* CaptureLook(ACharacter* From, bool bUnseen = false);
	USunsetLook* LookOf(AActor* From, USkeletalMeshComponent* Shape);          // (the same, of anyone whose body is Shape)
	USunsetLook* MadePerson(const FString& Name);                              // one of Epic's MetaHumans made for the game (/Game/MetaHumans/<Name>)
	USunsetLook* FromWardrobe(const FString& Options);                         // someone of City Sample's made up as asked ("Skeleton=A,OutfitIndex=3")
	USunsetLook* Dressed(USunsetLook* Person, USunsetLook* In);                // the one in the other's clothes
	bool BeginCast(const FString& Options);                                    // (someone of City Sample's made up in the background: as asked, or at random)
	int32 CastDone(float Real, USunsetLook*& Out);                             // (1: here is their look, 0: not dressed yet, -1: it did not work)
	USunsetLook* KeepLook(USunsetLook* Look);
	USunsetLook* PickLook(const USunsetLook* Avoid = nullptr) const;
	USunsetLook* PickLookFor(bool bSmart, const TArray<USunsetLook*>& Worn) const;
	ACharacter* SpawnPerson(const FVector& Feet, float Yaw, USunsetLook* Look, FName Tag, bool bAlways);
	USunsetPersonAnim* PersonAnim(const AActor* A) const;
	void TintClothes(ACharacter* Who, const FLinearColor& Colour);
	bool WearLook(USunsetLook* Look);

	// the game's own people at work (SunsetCityCast.cpp; who they are and what they wear: SunsetCityCast.h)
	void PreloadPlayer();
	void FindMade();
	bool UpdateMade(float Real);
	void MakeRoom(int32 For);
	USunsetLook* MadeLook(int32 Member, int32 Outfit, bool bUniform, bool bNow);
	USunsetLook* KeepMade(int32 Key, USunsetLook* Clothes);
	USunsetLook* PickMade(int32 InJob, uint32 Seed, const TArray<USunsetLook*>& Worn, bool& bComing);
	int32 WhoIs(const AActor* A) const;
	bool WearAce(int32 Which);
	void LoadMade(const FString& Text);
	FString MadeText() const;
	int32 LooksKnown() const { return Looks.Num() + MadeLooks.Num(); }
	void TakeOffLook();
	void SaveLook();
	void LoadLook();
	FString LookName(const USunsetLook* Look) const;
	void BuildClothesMenu();
	void ClothesMenuChoose(int32 Index);

	// the shop, jobs, the radar and its waypoint, the radio and the controller's vibration (SunsetCityStreet.cpp)
	int32 NearestDoor(int32 Place, double& Away) const;          // (of the doors known: how far, in cm)
	void BuildPlacesMenu();
	void PlacesMenuChoose(int32 Index);
	void StreetKeys(APlayerController* PC);
	void Rumble(float Strength, float Seconds, bool bHeavy);
	void OpenMenu(APlayerController* PC, int32 Kind);
	bool MenuTick(APlayerController* PC);
	void CloseMenu(APlayerController* PC);
	void BuildMenu();
	void MenuChoose(int32 Index);
	void StartJob(int32 Which);
	void UpdateJob(float Dt);
	void EndJob(bool bDone, const FString& Why);
	bool FindJobSpot(FVector& Out) const;
	void MarkWaypoint();
	void UpdateRadio(float Real);
	void FillRadar();

	// interiors (SunsetCityInteriors.cpp): corner shops, apartments, boxing gyms, garages and banks, each room built out of sight under the street
	void LoadInteriors();
	void SaveInteriors();
	void WarmInteriors();
	int32 RoomStillBuilding() const;
	// What a door's building is: yours, what you said, what its parts are called, or a guess (bKnown false: E asks WHAT IS THIS PLACE?).
	int32 PlaceAt(const FIntPoint& Cell, const FHitResult& Door, bool& bKnown);
	int32 PlaceByLooks(const FIntPoint& Cell, const FHitResult& Door);
	bool GoToPlace(APlayerController* PC, int32 Place);
	bool InteriorKey(APlayerController* PC);
	void UpdateInterior(APlayerController* PC, float Real);
	bool DoorAhead(FHitResult& Out) const;
	// A wall, door or shop front in front of the player on foot or right beside them (what E / D-pad up is for). Why: what was found, or what
	// was nearest when there is no wall (for the note on the screen). bTell: say it in the log too (once a key press, for the checkup).
	bool WallAhead(FHitResult& Out, bool bTell = false, FString* Why = nullptr) const;
	// What the player walks into, as their own movement reports it (whatever a building's collision is made of): WallAhead's last resort.
	UFUNCTION() void PlayerBumped(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit);
	void StartDoor(APlayerController* PC, int32 Room, int32 Phase);
	bool GoIn(APlayerController* PC, int32 Room);
	void GoOut(APlayerController* PC);
	void ArriveIn();
	void LeaveRoom();
	FString LookAtDoor();
	void EndInteriorNow();
	void MovePlayer(APlayerController* PC, const FVector& Loc, float Yaw);
	bool FindRoomSpot(int32 Room, FVector& Out) const;
	void HideOutside(bool bHide);
	void MeasureDaylight();
	UStaticMesh* RoomMesh(const char* Token);
	void PaintPlain(const TArray<UStaticMeshComponent*>& Parts, const char* Whose);
	void SetStreetSound(float Volume);
	void BuildRoom(int32 Room);
	void ClearRoom();
	void SpawnClerk();
	void SpawnFolk();
	ACharacter* PutInRoom(const FVector& Feet, float Yaw, USunsetLook* Look, const TCHAR* Move, float StartAt);
	void UpdateFolk(float Real);
	int32 SpotHere() const;
	FString SpotPrompt(int32 Spot) const;
	void UseSpot(APlayerController* PC, int32 Spot);
	void UpdateTraining(APlayerController* PC, float Real);
	float TrainProgress() const;
	void SpawnKeptCar();
	void ParkOutside();
	void BuildInteriorMenu();
	void InteriorMenuChoose(int32 Index);

	// the doors on the city's buildings, and walking through them (SunsetCityDoors.cpp)
	void LoadDoors();
	void SaveDoors() const;
	void UpdateDoors(float Real);
	int32 MakeDoor(const FHitResult& Wall, bool bForce);
	bool FitDoor(const FVector& Wall, const FVector& Normal, float Width, bool bForce, FVector& OutAt, float& OutYaw) const;
	void PutUpFront(int32 Door);
	void TakeDownFront(int32 Door);
	void ChangeDoor(int32 Door, int32 Place);
	int32 DoorNear(float Reach) const;
	bool DoorIsMine(int32 Door) const;
	bool ReadyRoom(int32 Room, int32 Door);
	FTransform RoomFrame() const;
	void SetLeaf(int32 Door, float Open);
	void UpdateLeaf(float Real);
	void StartWalk(APlayerController* PC, bool bIn);
	void UpdateWalk(APlayerController* PC, float Real);
	void EndWalk(APlayerController* PC, bool bIn, bool bAbort);
	void BodyOver(APlayerController* PC, bool bIn);
	void CameraOver(APlayerController* PC, bool bIn);
	void PassWall(bool bPass);
	void OpenView(APlayerController* PC, bool bIn);
	void AimView(APlayerController* PC, const FTransform& Camera, bool bIn);
	void CloseView();
	void EaseLight(bool bIn);
	void StreetExposure(FPostProcessSettings& S, float Speed) const;

	// what can be taken in a room besides the till (SunsetCityRobbery.cpp)
	int32 TakeOf(int32 Spot) const;
	bool IsTaken(int32 Take) const;
	void KeepTake(const FString& Token, UStaticMeshComponent* Part);
	void ShowTaken();
	void StartRobbing(APlayerController* PC, int32 Spot);
	void UpdateRobbing(APlayerController* PC, float Real);

	// the towns outside the city, and the taxi there (SunsetCityAreas.cpp)
	void LoadAreas();
	FVector AreaCentre(int32 Area) const;
	int32 AreaAt(const FVector& Where) const;
	bool UnderSea(const FVector& Where) const;
	TArray<int32> TaxiStops() const;
	void BuildTaxiMenu();
	void TaxiMenuChoose(int32 Which);
	void WarmArea(int32 Area);
	bool GroundThere(const FVector& Where) const;
	void HoldPlayer(bool bHold);
	void UpdateTravel(APlayerController* PC, float Real);
	bool BuildArea(int32 Area);
	void LeaveArea();
	void EnsureSun();
	void HideCityThere();
	void PutOutTown();
	bool AddTowner(bool bUnseen);
	void UpdateTowners(float Dt);
	void UpdateArea(APlayerController* PC, float Dt, float Real);

	// doing what a list says and photographing it, for whoever works on the game (SunsetCityTour.cpp): never while playing
	void StartTour();
	void UpdateTour(APlayerController* PC);
	bool TourLine(APlayerController* PC, const FString& Line);
	void TourCamera(APlayerController* PC, const FVector& At, const FRotator& Way, float Fov);

	// effects
	void Tracer(const FVector& From, const FVector& To, bool bPlayer);
	void UpdateEffects(float Dt);
	void Say(const FString& Big, const FString& Small = FString());
	void Note(const FString& Small);

	// looking
	bool GroundAt(const FVector& Near, FVector& Out) const;
	bool RoomForCar(const FVector& Ground, const FRotator& Facing) const;
	bool Clear(const FVector& A, const FVector& B, const AActor* Ignore1 = nullptr, const AActor* Ignore2 = nullptr) const;
	bool OnCamera(const FVector& At) const;

	UPROPERTY() TArray<FSunsetCop> Cops;
	UPROPERTY() TArray<FSunsetOfficer> Officers;
	UPROPERTY() TObjectPtr<USunsetCityRadio> CarRadio = nullptr;
	UPROPERTY() TWeakObjectPtr<AActor> JobMark;              // (the marked man, for that job)
	UPROPERTY() TArray<FSunsetTracer> Tracers;
	UPROPERTY() TArray<TSubclassOf<APawn>> PoliceCarClasses;
	UPROPERTY() TObjectPtr<UStaticMesh> Cube = nullptr;
	UPROPERTY() TObjectPtr<UMaterialInterface> Glow = nullptr;          // unlit, emissive: the light bar
	UPROPERTY() TObjectPtr<UMaterialInterface> GlowAdd = nullptr;       // unlit, added on top: tracers
	UPROPERTY() TObjectPtr<USunsetCitySynth> PlayerGun = nullptr;
	UPROPERTY() TObjectPtr<APawn> PlayerPawn = nullptr;
	TWeakObjectPtr<AActor> BumpWatched;          // (the pawn PlayerBumped hears from)
	FHitResult LastBump;                         // (the wall the player last walked into, and when)
	double LastBumpTime = -100.0;
	UPROPERTY() TArray<FSunsetPerson> People;
	UPROPERTY() TArray<FSunsetProjectile> Projectiles;
	UPROPERTY() TArray<FSunsetBlast> Blasts;
	TSharedPtr<FSunsetBodies> Bodies;            // whoever is hurt, down, or in a fight
	TSharedPtr<FSunsetBlasts> Effects;           // Epic's effects, Lyra's recordings, and the cars that have been blown up
	float BurnIn = 0.f;                          // (standing in a fire: how long until it hurts again)
	UPROPERTY() TObjectPtr<UStaticMesh> Sphere = nullptr;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> GunMesh = nullptr;       // the weapon in hand built as a mesh (SunsetCityGunMesh.h, SunsetCityGuns.cpp)
	UPROPERTY() TObjectPtr<UMaterialInterface> GunSkin = nullptr;            // (the weapons' skins' material)
	UPROPERTY() TWeakObjectPtr<AActor> Hostage;
	UPROPERTY() TMap<FString, TObjectPtr<UObject>> Lyra;
	bool bLyraList = false;                      // (Saved\SunsetCityLyra.txt was there)
	int32 LyraListed = 0, LyraNotLoaded = 0, LyraWrongKind = 0;
	FString StartNote;                           // what is missing, said on screen a few seconds after the start (Lyra's models, the rooms)
	float StartNoteIn = -1.f;
	UPROPERTY() TObjectPtr<UAnimMontage> HoldMontage = nullptr;
	UPROPERTY() TObjectPtr<UAnimMontage> ProbeMontage = nullptr;
	UPROPERTY() TSubclassOf<UAnimInstance> OriginalAnimClass;
	UPROPERTY() TWeakObjectPtr<ACharacter> ArmedChar;
	TSharedPtr<FSunsetMoveBook> MoveBook;                                 // the moves from the plugin's Moves folder
	UPROPERTY() TWeakObjectPtr<ACharacter> BodyChar;                      // the player, while its animation is Sunset City's body animation
	UPROPERTY() TWeakObjectPtr<USkeletalMeshComponent> BodyDriver;        // (the hidden copy of its mesh City Sample's own animation runs on)
	UPROPERTY() TSubclassOf<UAnimInstance> BodyOrigClass;
	UPROPERTY() TObjectPtr<AActor> RoomActor = nullptr;                  // the room you are in (its walls, furniture, lights)
	UPROPERTY() TMap<FString, TObjectPtr<UStaticMesh>> InteriorMeshes;   // (loaded as the rooms need them)
	UPROPERTY() TObjectPtr<ACharacter> Clerk = nullptr;
	UPROPERTY() TArray<TObjectPtr<ACharacter>> Folk;                     // the others who are in the room: more who work there, customers (none yet: null)
	UPROPERTY() TArray<TObjectPtr<USunsetLook>> RoomLooks;               // (the looks the people in the room wear, the clerk's first)
	TArray<float> FolkGlance;                                            // (how long each goes on looking at you, or, below 0, not)
	TArray<bool> FolkCame;                                               // (who has been put in the room, whatever became of them)
	bool bClerkCame = false;
	float FolkScare = 0.f;                                               // (how long everyone in the room keeps their hands up yet: a gun was pointed)
	int32 FolkLooks = -1;                                                // (how many looks there were when the room was last filled)
	UPROPERTY() TArray<TObjectPtr<USunsetLook>> Looks;                   // the people seen in the street (their looks), the first seen first
	UPROPERTY() TObjectPtr<USunsetLook> PlayerLook = nullptr;            // you: Ace, in what he wears (none: not put on yet)
	UPROPERTY() TMap<FString, TObjectPtr<USunsetLook>> MadePeople;       // (the MetaHumans asked for so far, by their names; null: not there)
	UPROPERTY() TMap<int32, TObjectPtr<USunsetLook>> MadeLooks;          // ... and each of them dressed for what they do (SunsetCityCast.cpp: KeyOf)
	UPROPERTY() TObjectPtr<UObject> MadeKept = nullptr;                  // (the one you play, loaded before the game shows)
	UPROPERTY() TObjectPtr<USkeletalMesh> OwnFrame = nullptr;            // (the player's own mesh, while a look of another build is on)
	TArray<int32> MadeQueue;                                             // (who is still to be made ready, the next one first)
	TArray<bool> MadeHere;                                               // (which of them this PC has; empty: not looked yet)
	TSharedPtr<FStreamableHandle> MadeLoad;                              // (the one being loaded, and for how long)
	int32 MadeLoading = -1, CastFor = -1, WornWhich = 0;
	TMap<int32, double> MadeUsed;                                        // (when each was asked for last: who is let go when others are needed)
	float MadeWaits = 0.f, FolkWaited = 0.f;
	uint32 FolkSeed = 1;                                                 // (who the customers are this time)
	TArray<TWeakObjectPtr<USceneComponent>> WornParts;                   // (what wearing it put on the player)
	TArray<TWeakObjectPtr<USceneComponent>> HiddenOwn;                   // (the player's own parts, hidden under it)
	TWeakObjectPtr<USkeletalMeshComponent> WornMesh;                     // (the player's mesh the parts follow)
	uint8 WornTick = 0;                                                  // (its animation's tick option before)
	TMap<TWeakObjectPtr<AActor>, double> LookTried;                      // (people looked at, and when)
	UPROPERTY() TSubclassOf<ACharacter> CastClass;                       // City Sample's own person, made up at random (UpdateCast)
	UPROPERTY() TObjectPtr<ACharacter> CastMember = nullptr;             // (the one being dressed)
	float CastTime = 0.f, CastPause = 4.f, CastDressed = 0.f;
	int32 CastMade = 0, CastFails = 0;
	bool bCastOver = false;
	float LookScan = 0.f;
	bool bLookLoaded = false;
	UPROPERTY() TObjectPtr<APawn> KeptCar = nullptr;                     // the car in the garage, while you are in there
	UPROPERTY() TWeakObjectPtr<APawn> LastCar;                           // the car you were in last (for the garage)

	TSharedPtr<SSunsetCityHud> HudWidget;
	TSharedPtr<FSunsetTour> Tour;
	FSunsetHudState Hud;
	FSunsetControls Controls;          // the keys and controller buttons, changeable in game (M: SETTINGS): SunsetCityBinds.cpp

	// the player, this frame
	FVector PlayerLoc = FVector::ZeroVector, PlayerEye = FVector::ZeroVector, PlayerVel = FVector::ZeroVector, PlayerGround = FVector::ZeroVector;
	bool bHaveGround = false;
	FVector CamLoc = FVector::ZeroVector;
	FRotator CamRot = FRotator::ZeroRotator;
	float CamFov = 90.f;
	bool bInCar = false, bOnFoot = true, bOtherPawn = false;

	// the way the player went (for police cars to follow: wherever the player went, a car can go)
	TArray<FVector> Trail;

	int32 Wanted = 0;
	int64 Money = 0;
	float Health = 100.f, SinceHurt = 100.f;
	int32 Ammo = 12;
	float Reload = 0.f, Cooldown = 0.f;
	// combat: the weapon in hand (0 fists, 1 pistol, 2 submachine gun, 3 shotgun, 4 rocket launcher, 5 knife), each gun's magazine and spare rounds
	int32 Weapon = 1;
	int32 Mag[6] = { 0, 12, 30, 6, 1, 0 };
	int32 Spare[6] = { 0, -1, 180, 36, 4, 0 };
	int32 Grenades = 4;
	float MeleeCooldown = 0.f;
	TArray<float> BlowIn;                        // (a punch or a kick under way: how long until each of its blows lands)
	bool bBlowKick = false, bBlowKnife = false;
	float BlowShare = 1.f;
	// a roll or a dive under way (its move's name, how far into it, which way, and how fast it left the floor), and going over something
	FString GoingName;
	float GoingTime = 0.f, GoingKeep = 0.f;
	FVector GoingWay = FVector(1.0, 0.0, 0.0);
	bool bRolling = false;                       // (harder to hit)
	float VaultTime = -1.f, VaultLong = 0.55f, VaultRise = 0.f;
	FVector VaultFrom = FVector::ZeroVector, VaultTo = FVector::ZeroVector;
	TWeakObjectPtr<ACharacter> VaultWho;
	// what is kept between games (ammunition and grenades; the money and the gun in hand are saved as they change): SaveProgress, every few seconds if it changed
	void LoadProgress();
	bool Keeps() const;
	void SaveProgress();
	void QuietCitySample(APlayerController* PC);
	float ProgressTimer = 0.f;
	int32 SavedSig = 0;
	bool bDucking = false;
	float FightNear = -100.f;                    // (when the last fight or shot was, for people with guns to join in)
	FVector FightAt = FVector::ZeroVector;
	int32 GunModelFor = -1;
	TArray<int32> GunRounds;                     // (the built model's sections that are its round: the rocket)
	FVector GunMuzzleAt = FVector::ZeroVector;   // (where a shot leaves the built model, in its own space, if it is a gun)
	bool bGunMuzzleAt = false;
	TSharedPtr<FSunsetGunModel> HandGun;         // the weapon in hand, from its real parts
	TSet<int32> NoParts;                         // (weapons whose real models are not there: the built one instead)
	UPROPERTY() TArray<FSunsetDropped> Dropped;  // spent cases, empty magazines
	float SinceShot = 100.f;                     // (seconds since this weapon's last shot)
	float ReloadLasts = 0.f, WasReloading = -1.f;          // (how long this reload takes; how far through it was a moment ago, 0 to 1)
	bool bCaseOwed = false;                      // (a shot's case has yet to come out)
	bool bPumpDue = false;                       // (a shotgun's pump has yet to be heard)
	int32 GoingQuarter = 0;                      // (which way the legs go with a gun in hand: 0 ahead, 1 right, 2 back, 3 left; and whether they do)
	bool bGaitGoes = false;
	int32 SlotTry = 0;                           // (which of the slot names the character's animation has: found by trying them, see UpdateAnims)
	float SlotProbe = -1.f;
	bool bNoSlot = false;
	bool bToldMoves = false;                     // (said once why the moves do not fit the character)
	bool bBodyFacing = false, bBodyOrient = true, bBodyDesired = false, bBodyYaw = false;
	struct FPaces          // (City Sample's own numbers for how the player walks, while his own are in their place)
	{
		bool bHeld = false, bOwnGrip = false, bOrient = true, bDesired = false, bYaw = false;
		float Walk = 170.f, Sprint = 450.f, Speeds = 1000.f, Grip = 8.f, BrakeGrip = 0.f, Brakes = 1000.f;
		FRotator Turns = FRotator(0.f, 540.f, 0.f);
	};
	FPaces Paces;
	float RanFor = 0.f;
	bool bToldPaces = false;
	bool bBodyStill = false;                     // (standing still for a whole-body move)
	float AimLinger = 0.f;                       // (after a shot, the gun stays up a moment)
	FString LastMove;
	FString HoldKey;
	bool bOrigOrient = true, bOrigDesired = false, bOrigYaw = false;
	float ArmedPause = 0.f;                      // (after C, the key for cars: City Sample's own animation is back while it gets in)
	bool bAiming = false;
	float DefaultFov = 0.f, Zoom = 0.f;
	int32 ShotsHeard = 0;
	float ShotsDecay = 0.f, CallDelay = -1.f;
	float Unseen = 0.f, SpawnTimer = 0.f, BustTime = 0.f, LastStarUp = -100.f;
	bool bAnySees = false, bNearArrest = false;
	float HoldUp = -1.f;
	bool bBankJob = false;                       // (the hold-up under way is a bank's: longer, more money, more police)
	FVector HoldUpAt = FVector::ZeroVector;
	TMap<FIntPoint, double> HeldUp;              // (a place, by its 40 m square: when it was last held up)
	float SearchRetry = 0.f;
	bool bSearched = false;
	float Reapplied = 0.f;
	float QuietIn = 0.f;                      // City Sample's own list of keys is put away again in this long (QuietCitySample)
	float SlowMo = 0.f;
	// after BUSTED or WASTED (and the slow-motion moment): the custody or hospital screen, then out on the street where the game began
	int32 CustodyKind = 0;                       // 0 none, 1 the cells, 2 hospital
	float CustodyTime = -1.f, CustodyLength = 0.f;          // (-1: the slow-motion moment first)
	bool bCustodyMoved = false;
	int32 CustodyStars = 0;
	int64 CustodyFine = 0;
	TArray<FString> Charges, CustodyCharges;     // what this chase is for (from the reasons the wanted level went up)
	int32 Arrests = 0, Deaths = 0;               // (kept between games: more arrests, longer inside)
	FVector HomeLoc = FVector::ZeroVector;       // where the game began on foot: where you are let out
	FRotator HomeRot = FRotator::ZeroRotator;
	bool bHaveHome = false;
	bool bOfficerNote = false;                   // (said once: police on foot, or why there are none)
	// SunsetCityStreet.cpp
	float Armour = 0.f;                          // body armour (from the shop): takes two thirds of each hit until it is used up
	int32 RadioStation = 0;                      // (-1: off; kept between games)
	float RadioLoud = 0.f;
	int32 MenuKind = 0, MenuCursor = 0;          // (0 no menu, 1 the shop, 2 the jobs, 3 to 5 for sale or membership at a door, 6 what a building is, 7 CLOTHES, 8 find a place)
	FString MenuMessage;
	int32 Job = -1, JobCount = 0;                // the job under way (-1: none), and how far it has got
	float JobTime = 0.f;
	FVector JobSpot = FVector::ZeroVector;
	FVector WaypointAt = FVector::ZeroVector;
	bool bWaypoint = false;
	// SunsetCityInteriors.cpp
	TMap<FString, FString> InteriorPaths;        // (from Saved\SunsetCityInteriors.txt: a mesh's name in SunsetCityInteriorData.h -> its asset)
	TArray<bool> RoomReady;
	bool bInteriors = false;
	TArray<TWeakObjectPtr<USceneComponent>> HiddenOutside;   // (the sun, the sky and the fog, off while you are in)
	int32 InRoom = -1;                           // the room you are in (-1: out in the street)
	FVector RoomOrigin = FVector::ZeroVector;
	int32 DoorPhase = 0, DoorRoom = -1, DoorSkip = 0;   // a door under way (SunsetRooms::EDoorPhase): a fade, or walking through
	float DoorTime = 0.f, DoorScan = 0.f, Daylight = 1.f;
	bool bDoorDone = false;
	FString DoorPrompt;
	FIntPoint DoorCell = FIntPoint::ZeroValue, PendingCell = FIntPoint::ZeroValue;     // the door you came in by (its 50 m square), and one whose menu is open
	FVector DoorAt = FVector::ZeroVector, DoorOut = FVector::ZeroVector, PendingAt = FVector::ZeroVector, PendingOut = FVector::ZeroVector;
	float DoorOutYaw = 0.f, PendingYaw = 0.f;
	int32 PendingRoom = -1;
	int32 PendingGuess = 0;                      // (the guess on top of WHAT IS THIS PLACE?)
	TMap<FIntPoint, int32> PlaceChosen;          // what you said the buildings are, by their 50 m squares (kept between games)
	TMap<FIntPoint, int32> PlaceSeen;            // what their parts' names said (-1: nothing to go by), looked at once each
	float RoomWait = 0.f;                        // (how long the screen has stayed dark for a room to get ready)
	bool bOwnHome = false, bOwnGarage = false, bGym = false;      // (kept between games)
	FIntPoint HomeCell = FIntPoint::ZeroValue, GarageCell = FIntPoint::ZeroValue;
	FVector HomeDoor = FVector::ZeroVector, GarageDoor = FVector::ZeroVector;
	float HomeDoorYaw = 0.f, GarageDoorYaw = 0.f;
	FString StoredCar;                           // the car kept in the garage (its class), or empty
	int32 GymStrength = 0;                        // from the gym (0 to 10): punches and kicks hurt more
	float Train = -1.f, TrainBeat = 0.f;         // training under way (seconds), or -1
	int32 TrainSpot = -1;
	double LastTrained = -1000.0, LastFridge = -1000.0;
	// SunsetCityDoors.cpp
	UPROPERTY() TArray<FSunsetFront> Doors;      // the doors found so far (kept in Saved\SunsetCityDoors.txt)
	TArray<bool> FrontReady, RoomsSeen;          // (which fronts came in; which rooms have been ready once since the start)
	bool bFronts = false, bDoorsChanged = false;
	int32 DoorIndex = -1, PendingDoor = -1;      // the door you came in by, and the one whose menu is open
	int32 BuiltFor = -1, BuiltRoom = -1;         // the room built out of sight: which door's, and which one it is
	float DoorsIn = 0.f, DoorsAge = 0.f, DoorsSaved = 0.f, NearDoorFor = 0.f;
	int32 DoorLooks = 0;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RoomLeaf = nullptr;       // the room's side of its door
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RoomSky = nullptr;        // (the daylight behind its glass while it is shut)
	UPROPERTY() TObjectPtr<UPrimitiveComponent> RoomBlock = nullptr;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> FolkLight = nullptr;          // (a soft light on the people in the room only, from over the camera's shoulder)
	float FolkLit = 0.f;                                                   // (how far it is up, 0 to 1)
	void LightFolk(float Real);
	UPROPERTY() TObjectPtr<UPostProcessComponent> RoomLook = nullptr;      // the exposure in the room, on while the camera is in it
	UPROPERTY() TObjectPtr<UPostProcessComponent> DoorLight = nullptr;     // (and on the way to it)
	float DoorLightFor = 0.f;
	float LeafOpen = 0.f;                        // the door under way: how far open (0 to 1), and whether it is to shut behind you
	bool bLeafShuts = false;
	int32 WalkStage = 0;                         // walking through: 0 up to the door, 1 a hand on it, 2 through
	float WalkTime = 0.f, StageTime = 0.f, StuckFor = 0.f, WalkLastX = 0.f, WalkCamShare = 1.f;
	bool bBodyOver = false, bCameraOver = false, bDoorCamWorks = true;
	FTransform WalkCamFrom = FTransform::Identity;          // (the camera as it was when the walk began, in door space)
	FVector WalkCamLast = FVector::ZeroVector;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> WallsPassed;
	UPROPERTY() TObjectPtr<ACameraActor> DoorCam = nullptr;
	UPROPERTY() TObjectPtr<AActor> ViewActor = nullptr;                    // the pane in the doorway that shows the other side, and the eye there
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewPane = nullptr;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> ViewEye = nullptr;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> ViewPicture = nullptr;
	UPROPERTY() TObjectPtr<UMaterialInterface> ViewPaint = nullptr;
	// the street as a room's windows show it: a wide picture from the doorstep, taken as the room is built
	void TakeStreet(int32 Door);
	void UpdateStreet();
	void EndStreet();
	UMaterialInstanceDynamic* StreetPane(UObject* Outer, const FVector& Out, const FVector& From, float Shine);
	UPROPERTY() TObjectPtr<UMaterialInterface> StreetPaint = nullptr;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> StreetPicture = nullptr;
	UPROPERTY() TObjectPtr<AActor> StreetEye = nullptr;
	int32 StreetFrames = 0;                      // (how many more frames the picture is taken over)
	int32 StreetDrawn = 0, StreetStep = 0;
	float StreetWhite = 1.f;                     // (how many nits come out at 1 in it)
	bool bStreetTaken = false;
	int32 RoomPreset = -1;                       // (which graphics the room's look was made for)
	// SunsetCityRobbery.cpp
	UPROPERTY() TArray<FSunsetTake> Takes;
	int32 Robbing = -1, RobStage = 0;            // the spot being robbed (-1: none)
	float RobTime = 0.f, RobNeed = 1.f;
	FVector RobAt = FVector::ZeroVector;
	bool bRobbedHere = false;                    // (the clerk keeps their hands up)
	// SunsetCityAreas.cpp
	TArray<bool> AreaReady;                      // (which towns came in)
	int32 InArea = -1;                           // the town you are in (-1: the city)
	FVector AreaOrigin = FVector::ZeroVector;    // (the middle of it)
	int32 TravelPhase = 0, TravelTo = -1;        // a taxi ride under way (0: none), and where to (-1: the city)
	float TravelTime = 0.f;
	int32 AreaAsk = 0, AreaAsked = 0, AreaGot = 0;          // (a town's models loading: which time, how many, how many are here)
	bool bHaveCity = false;                      // where the game began in the city, and where the taxi picked you up
	FVector CityLoc = FVector::ZeroVector, BackLoc = FVector::ZeroVector;
	FRotator CityRot = FRotator::ZeroRotator;
	float BackYaw = 0.f;
	FVector SunKept = FVector::ZeroVector;       // (the city's sun: how bright, its pitch and yaw)
	FLinearColor SunColour = FLinearColor::White;
	UPROPERTY() TObjectPtr<AActor> AreaActor = nullptr;                    // the town: everything in it that stands still
	UPROPERTY() TObjectPtr<USunsetCitySynth> TownAir = nullptr;            // (the surf, the wind)
	UPROPERTY() TArray<FSunsetFront> CityDoors;                            // the city's doors, while Doors is the town's
	UPROPERTY() TMap<int32, FSunsetFront> TownDoors;                       // (what was taken behind a town's doors: 1000 for each town and the door's number)
	TArray<FSunsetTowner> Towners;
	TArray<FSunsetTurning> Turning;
	TArray<FSunsetFloating> Floating;
	TArray<TWeakObjectPtr<USceneComponent>> TownLamps, TownHid;          // (its lamps; what of the city's reached into it, hidden meanwhile)
	TArray<TWeakObjectPtr<AActor>> TownThings;   // (the people and the parked cars, to be gone with the town)
	float TownIn = 0.f, TownNew = 0.f;
	float WashTime = -1.f, DryFor = 0.f, DryYaw = 0.f;          // swimming back from too deep, and where you last stood dry
	bool bWashed = false;
	FVector DryNow = FVector::ZeroVector, DryBefore = FVector::ZeroVector;
	bool bCustodyFar = false;                    // (let out in the city after a town: it has to load first)
	float CustodyWait = 0.f;
	FVector CustodyTo = FVector::ZeroVector;
};
