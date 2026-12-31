// The jump, the fall or the landing the player is in (SunsetCityJump.cpp).
#pragma once

#include "CoreMinimal.h"
#include "SunsetCityJumpLogic.h"

class ACharacter;

struct FSunsetJumping
{
	enum EPhase
	{
		Nothing,
		Pushes,          // the key is pressed: the recording has begun, the feet are still on the ground
		Flies,           // off it, in a jump or off an edge
		Falls,           // off it, with something else on the body (or nothing)
		Down             // the landing has begun: its feet are about to touch, or have
	};
	EPhase Phase = Nothing;
	float For = 0.f, Launched = 1.f;                             // (how long in this one, and since it was sent off the ground)
	FVector Way = FVector(1.0, 0.0, 0.0);                        // which way it goes
	float Along = 0.f, Push = 0.f, Rate = 1.f, Off = 0.f;        // how fast along, and up; how fast the recording goes by; when its feet leave the ground
	double Highest = 0.0;                                        // (the feet's highest place on the way)
	float DownBy = 0.f, Touch = 0.f;                             // how fast it is going down at the ground; when the landing's feet touch it
	bool bTouched = false, bAsked = false;                       // (they have; bAsked: a roll somebody wanted, not a fall)
	SunsetJump::EGo Go = SunsetJump::Stand;
	SunsetJump::ELands How = SunsetJump::Soft;

	// the feet now, whatever moves them
	SunsetJump::FFeet Feet;
	bool bFeet = false;
	void Look(const ACharacter* C, const SunsetMoves::FRig* Rig, float Dt);

	void Reset()
	{
		const SunsetJump::FFeet Kept = Feet;
		const bool bKept = bFeet;
		const double High = Highest;
		*this = FSunsetJumping();
		Feet = Kept;
		bFeet = bKept;
		Highest = High;
	}
};
