// What explosions, fire, gunshots and bullets look and sound like: Epic's own effects (its free Niagara Examples Pack) and Lyra's recordings,
// as far as they are in the game's project. SunsetCityBlast.cpp has what they do to people, cars and walls as well.
//
// None of it has to be there: each thing says whether it is, and without it the game draws its plain fireball and makes its own bang, as before
// (SunsetCitySynth.cpp).
#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

class AActor;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class UMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UPointLightComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USoundAttenuation;
class USoundBase;
class UTexture2D;
class UWorld;

// A car that has been hit by an explosion: alight until its tank goes, then a wreck.
struct FSunsetWreck
{
	struct FPaint { TWeakObjectPtr<UMeshComponent> Mesh; int32 Slot = 0; TStrongObjectPtr<UMaterialInterface> Was; };

	TWeakObjectPtr<AActor> Car;
	float Fuse = -1.f;                           // seconds until the tank goes (below 0: it is not alight)
	bool bBlown = false;
	float Since = 0.f;                           // seconds since it blew up
	FVector Last = FVector::ZeroVector;          // where it was a moment ago
	TArray<FPaint> Paints;                       // what it looked like (City Sample may use the same car again)
	TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Hot;          // its burnt paint, cooling
	TArray<TWeakObjectPtr<UMeshComponent>> Away;                   // its glass and what else is not there any more (put back with the paint)
	float PaintIn = 0.f;                                           // (it comes apart as it lands: its new parts are burnt too)
};

struct FSunsetBlasts : public TSharedFromThis<FSunsetBlasts>
{
	enum EFx
	{
		Blast, BlastMid, BlastSmall, Dirt, DirtSmall, Plume, Fire, Trail, Muzzle, HitStone, HitMetal, HitGlass, HitWood, Burst, HoodSmoke, Shards, NumFx
	};
	enum ESound
	{
		// an explosion: near (the punch, the air, the body of it), far, in a room, and what comes down after
		BoomPunch, BoomAir, BoomBody, BoomThump, BoomFar, BoomFarAir, BoomRoom, Shrapnel, GlassRain, StoneRain,
		// what a bullet does where it hits
		OnGlass, OnStone, OnBody,
		Whoosh,
		// the guns: the shot itself near, the gun's own works, its weight, the street or the room answering, and far off
		PistolNear, PistolWorks, PistolWeight, PistolRoom, PistolFar,
		RifleNear, RifleWorks, RifleRoom, RifleFar, StreetNear, StreetFar,
		ShotgunNear, ShotgunWorks, ShotgunWeight, ShotgunStreet, ShotgunStreetFar, ShotgunRoom,
		// handling them
		PistolOut, PistolIn, PistolSlide, PistolDry, RifleOut, RifleIn, RifleBolt, RifleDry, ShellIn, ShellOut, ShotgunHand, ShotgunDry,
		// a fist or a foot through the air, one that lands, and someone coming down on the ground
		Swish, Thump, Landed,
		NumSounds
	};
	enum EReach { FarHeard, ShotHeard, NearHeard, NumReaches };          // how far off a sound is still heard

	// Asks for everything that is there, to come in quietly while the game goes on.
	void Start();
	// Flashes fade, sounds arrive when they should, fires and smoke burn out. Ear: where the player hears from.
	void Tick(UWorld* W, float Real);
	void End();

	bool Has(EFx Which) const;
	bool Hears(ESound Which) const;

	// An effect at a place, turned Way, at Size of its own size; on something it goes with (On), if given. bOften: one of many (bullets), so its
	// component is used again. Null if it is not there.
	UNiagaraComponent* Show(UWorld* W, EFx Which, const FVector& At, const FRotator& Way, float Size = 1.f, USceneComponent* On = nullptr, bool bOften = false);
	// ... that goes on by itself: put out after Secs. bBurns: hurts whoever stands in it. With: what it goes about with (a car), if anything. (Never
	// hung on it: Epic's fire takes what it hangs on for the shape it burns on.)
	UNiagaraComponent* Keep(UWorld* W, EFx Which, const FVector& At, const FRotator& Way, float Size, float Secs, bool bBurns = false, const AActor* With = nullptr);
	// A ball of fire that rolls up from a place and turns to thick black smoke (Size 1: a rocket's, about 8 m across). False: its pictures are not
	// there.
	bool Fireball(const FVector& At, float Size, bool bOnRoad);
	// Whatever burns or smokes on something goes out.
	void PutOut(const AActor* With);
	// A flash and the glow after it, lighting the street round it (candelas; seconds; how far it reaches, cm).
	void Flash(AActor* Owner, const FVector& At, float Peak, float Glow, float Secs, float Reach);

	// One of a kind of sound, after In seconds. Loud: 1 as recorded.
	void Play(ESound Which, const FVector& At, float Loud = 1.f, float Pitch = 1.f, EReach Reach = NearHeard, float In = 0.f);
	// A shot of a weapon (1 pistol, 2 submachine gun, 3 shotgun), as it is heard from Ear; bInside: in a room. False: there are no recordings.
	bool Shot(int32 Weapon, const FVector& At, const FVector& Ear, bool bInside);
	// An explosion as it is heard from Ear: the bang takes its time to arrive. Big: 1 a grenade, more for more.
	bool Boom(const FVector& At, const FVector& Ear, float Big, bool bInside, bool bGlass);

	// Is there fire where someone stands?
	bool Burns(const FVector& Feet) const;

	// Metal burnt out ("Heat": how much of it still glows), and nothing at all (where glass was).
	UMaterialInterface* Burnt();
	UMaterialInterface* Gone();

	TArray<FSunsetWreck> Wrecks;
	TWeakObjectPtr<AActor> Home;          // whose the lamps of its fires are
	int32 NumAsked = 0, NumIn = 0, NumFailed = 0;

private:
	void Arrived(int32 Kind, int32 Which, UObject* Got);
	void Brighten(UWorld* W);
	void Blacken(UNiagaraSystem* S);
	void RollBalls(UWorld* W);
	USoundAttenuation* Attenuation(EReach Reach);

	struct FFlash { TWeakObjectPtr<UPointLightComponent> Light; float Age = 0.f, Secs = 0.f, Peak = 0.f, Glow = 0.f; };
	struct FKept
	{
		TWeakObjectPtr<UNiagaraComponent> Fx;
		TWeakObjectPtr<UPointLightComponent> Lamp;          // (a big fire lights the street round it)
		TWeakObjectPtr<const AActor> With;
		FVector Off = FVector::ZeroVector;                  // (where it is on that)
		float Left = 0.f, Size = 1.f, Age = 0.f;
		bool bBurns = false, bWith = false;
		EFx Which = Fire;
	};
	struct FBall          // (a picture of fire that faces the camera; a fireball is a few of them)
	{
		TWeakObjectPtr<UStaticMeshComponent> Sheet;
		TWeakObjectPtr<UMaterialInstanceDynamic> Look;
		FVector At = FVector::ZeroVector;
		double Road = -1.e9;          // (how high the road under it is, if it is on one)
		float In = 0.f, Age = 1000.f, Cm = 0.f, Rise = 0.f, Rate = 1.f, Lean = 0.f;
	};
	struct FLater { ESound Which = BoomPunch; FVector At = FVector::ZeroVector; float Loud = 1.f, Pitch = 1.f, In = 0.f; EReach Reach = NearHeard; };

	TStrongObjectPtr<UNiagaraSystem> Systems[NumFx];
	TArray<TStrongObjectPtr<USoundBase>> Sounds[NumSounds];
	int32 LastOne[NumSounds] = {};
	TStrongObjectPtr<UMaterialParameterCollection> Knobs;          // (the effects' brightness)
	TStrongObjectPtr<USoundAttenuation> Reaches[NumReaches];
	TStrongObjectPtr<UMaterialInterface> BurntPaint, NoPaint, BallPaint;
	TStrongObjectPtr<UTexture2D> BallSheets[3];
	TStrongObjectPtr<UStaticMesh> Flat;
	TArray<FBall> Balls;
	TArray<TStrongObjectPtr<UMaterialInterface>> Smokes;          // (the effects' smoke, as black as burning petrol's and tyres')
	TArray<FFlash> Flashes;
	TArray<FKept> Kept;
	TArray<FLater> Later;
	float KnobStops = -100.f, KnobMix = -100.f;
};
