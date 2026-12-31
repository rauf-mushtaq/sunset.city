// Someone's own way of standing, walking, running and stopping, in the game. SunsetCityGait.h picks the pieces of their recordings; this tells it where
// the game has them, where they are off to and how high the ground is under each foot, and puts the pose on the body. The player (Ace) and everybody the
// game puts out have it alike, each with recordings of their own (FSunsetMoveBook::WayOf).
#pragma once

#include "CoreMinimal.h"
#include "SunsetCityGait.h"

class UCharacterMovementComponent;
class USkeletalMeshComponent;

// The recordings of one person.
struct FSunsetWay
{
	FString Name;
	TArray<TSharedPtr<const SunsetMoves::FMove>> Moves;          // (kept: Steps points into them)
	SunsetGait::FWay Steps;
	TArray<int32> Asides;                                 // what they do now and then while they stand: another way of standing, a stretch, a look round
	double Walk = 0.0, Run = 0.0, Sprint = 0.0;           // how fast they do it themselves (leg lengths a second; 0: not recorded)
};

// ... and how far they are with it: the animation proxy's half.
struct FSunsetStepsPose
{
	SunsetGait::FGait Gait;

	// On the game's thread, once a frame, after the person has been moved. No way of their own: off. bUnder: something else has the whole body now (a fall,
	// a jump, a blow): afterwards they go on from wherever that leaves their feet.
	void Update(const TSharedPtr<const FSunsetWay>& InWay, const TSharedPtr<const SunsetMoves::FRig>& Rig, const USkeletalMeshComponent* Mesh, float Dt, bool bUnder);
	bool IsOn() const { return Way.IsValid() && Gait.bOn; }
	// On the animation's thread: the whole body, over the pose in Base.
	void Put(const SunsetMoves::FRig& Rig, SunsetMoves::FPose& Posed, std::vector<SunsetMoves::FXf>& Base);

private:
	TSharedPtr<const FSunsetWay> Way;
	SunsetGait::FFeet Feet;
	SunsetGait::FPlace At;                                // (where the mesh is, in its own size)
	double Ground[2] = { 0.0, 0.0 };
	SunsetMoves::FVec Slope[2] = { SunsetMoves::Make(0, 0, 1), SunsetMoves::Make(0, 0, 1) };
	bool Down[2] = { false, false };
	int Seen = -1;
	float Since = 0.f, AsideIn = 6.f;
	bool bWasUnder = false, bFoot = false;
	SunsetMoves::FVec FootWas[2], FootGoes[2];          // (where the balls of their feet were in the frame before, and how fast they go)
};

namespace SunsetSteps
{
	// Moved the way the recordings were made: no faster off the mark, round a corner or to a stop than a person. Most: how fast they want to go (cm a second).
	void Weigh(UCharacterMovementComponent* CM, const FSunsetWay& Way, double Leg, float Most);
}
