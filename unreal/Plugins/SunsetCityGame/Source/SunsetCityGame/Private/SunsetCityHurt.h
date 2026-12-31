// Everyone whose body is doing something other than standing and walking: hit, falling, limp on the road, lying there, getting up again; and what they
// do about it (hit back, run, cower). SunsetCityHurtLogic.h decides, SunsetCityHurt.cpp does it to their bodies, SunsetCityFight.cpp has the fights.
//
// City Sample's crowd is not ours to move: it belongs to its own simulation and plays its own animations. So the moment someone of the crowd is hurt,
// a person of ours, looking the same, in the same pose at the same place, takes over from them (StandIn), and the crowd lets that one go.
#pragma once

#include "CoreMinimal.h"
#include "SunsetCityHurtLogic.h"
#include "SunsetCityMoves.h"

class AActor;
class ACharacter;
class USceneComponent;
class USkeletalMeshComponent;
struct FSunsetGunModel;

// How someone walks somewhere: round what is in the way, to one side when stuck.
struct FSunsetSteps { float Stuck = 0.f, Aside = 0.f, AsideFor = 0.f; };

struct FSunsetBody
{
	enum EState { Up, Falling, Limp, Lying, Rising };

	TWeakObjectPtr<ACharacter> Who;
	uint32 Own = 0;                        // (a number of their own, always the same: who they are decides what they do)
	bool bStandIn = false;                 // someone of the crowd's until they were hurt: goes away again when out of sight
	EState State = Up;
	float For = 0.f;                       // seconds in this state
	int32 Frames = 0;                      // (since they were put here)
	int32 Throws = 0;                      // (of the dice)

	// what has just been done to them, all of this moment's together (a shotgun's pellets come one by one)
	bool bHit = false, bDies = false, bOut = false;          // (bOut: knocked out, not dead)
	int32 By = 0;                          // (SunsetHurt::EHow)
	float Damage = 0.f, HealthWas = 100.f;
	FVector Push = FVector::ZeroVector, At = FVector::ZeroVector;          // (which way and how fast it sends them, cm a second; and where it lands)

	// falling, and going limp
	float LimpAt = -1.f;                   // seconds into the fall when the body goes limp (below 0: not at all)
	float Lies = 1.f;                      // how long they lie still before they get up
	float Still = 0.f;                     // how long they have lain still
	bool bRises = true;                    // (or never again)
	int32 Tries = 0;                       // (no room to get up: how often)
	FTransform MeshPlace;                  // where the mesh sits on its capsule, and what they both were to the world, before
	FName Profile;
	uint8 Touch = 0, CapTouch = 0;
	TArray<FVector> Was;                   // where each part of the body was a moment ago (the speed it goes limp with)
	float WasDt = 0.f;
	double Speed = 0.0;                    // (the hips', a moment ago: heard when the ground stops them)
	bool bAsleep = false;

	// what they do about it
	SunsetHurt::EMind Mind = SunsetHurt::Calm;
	float MindFor = 0.f;                   // seconds at it
	float SwingIn = 0.6f;                  // until their next blow
	int32 LastBlow = -1;
	TSharedPtr<const SunsetMoves::FMove> Swing;          // the blow they are at, and which of its strikes comes next
	int32 Strike = 0;
	bool bSwingFoot = false, bGuard = false;
	float Cowered = 0.f;
	FSunsetSteps Steps;
	float Unseen = 0.f;

	// a pistol of their own (about one in nine)
	TSharedPtr<FSunsetGunModel> Pistol, Fallen;          // (in the hand; and lying where it fell)
	TWeakObjectPtr<USceneComponent> Gun;
	FVector Muzzle = FVector::ZeroVector;
	float SinceShot = 100.f, ShotIn = 1.f;

	bool IsDown() const { return State != Up; }
};

// The player's own punch or kick.
struct FSunsetSwing
{
	TSharedPtr<const SunsetMoves::FMove> Move;
	std::vector<SunsetMoves::FStrike> Strikes;
	int32 Next = 0;
	TWeakObjectPtr<ACharacter> At;         // who it is for
	float Pull = 0.f;                      // how much further than the move's own steps it goes, so that it gets there (cm)
	float Rate = 1.f, Hurts = 1.f, Stop = 0.f;          // (Stop: held for an instant as it lands)
	int32 Answer = 0;                      // what they do about it (SunsetHurt::EAnswer)
	bool bFoot = false, bHeard = false;
	int32 Chain = 0;                       // which one of the row of punches
	float Since = 100.f;                   // seconds since the last one was over
	bool bAgain = false, bAgainFoot = false;          // (pressed again before it was over)
};

// A car near the player: whoever it runs into goes over it.
struct FSunsetNearCar
{
	TWeakObjectPtr<AActor> Car;
	FVector Mid = FVector::ZeroVector, Half = FVector::ZeroVector;          // (its box, in its own space)
	FVector Last = FVector::ZeroVector, Vel = FVector::ZeroVector;
	bool bNew = true;
};

// Someone who is hurt a moment later: an explosion's push travels, and not everyone it takes is worked out in the same frame.
struct FSunsetLaterHurt { TWeakObjectPtr<AActor> Who; float Damage = 0.f, In = 0.f; FVector Push = FVector::ZeroVector, At = FVector::ZeroVector; int32 How = 0; };

struct FSunsetBodies
{
	TArray<FSunsetBody> All;
	TArray<FSunsetNearCar> Cars;
	TMap<TWeakObjectPtr<AActor>, double> RunOver;          // (when each was last hit by a car)
	TArray<FSunsetLaterHurt> Later;
	FSunsetSwing Mine;
	TMap<FName, std::vector<SunsetMoves::FStrike>> Strikes;          // (where each blow lands, worked out once for each kind of body)
	float CarScan = 0.f, PanicIn = 0.f;
	bool bHeld = false;                    // (the player's walking, and City Sample's own key for car doors, are held off)
};

namespace SunsetCombat
{
	USkeletalMeshComponent* BodyOf(const AActor* A);
	FVector HandOf(const AActor* A, const FVector& Fallback);
}
