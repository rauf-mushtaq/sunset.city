// The player's body while one of Sunset City's moves plays, or while a weapon is in hand (SunsetCityBody.cpp says when).
//
// City Sample's own animation still moves the body: it runs on a hidden copy of the character's mesh (the "driver"), and its pose is
// taken from there each frame. The moves are put on over it (SunsetCityMoves.h turns the character's own bones so that each part of the
// body points the way the move says): a punch, a kick or the knife with the whole body; a reload, a throw or a draw with the upper body; a
// flinch with the spine and the head; the weapon held low and ready (the arms) or aimed where the camera looks (the arms, the chest and the
// head), the left hand kept on the gun wherever it goes; and the kick of a shot. Written in C++, with no animation blueprint.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "SunsetCityMoves.h"
#include "SunsetCityBodyAnim.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;

// The moves read from the plugin's Moves folder, and the skeleton they were last fitted to.
struct FSunsetMoveBook
{
	TMap<FString, TArray<TSharedPtr<const SunsetMoves::FMove>>> Groups;          // by the name before "_" (Kick_Front, Kick_Knee: Kick)
	TMap<FString, TSharedPtr<const SunsetMoves::FMove>> ByName;
	TWeakObjectPtr<const USkeletalMesh> RigMesh;
	TSharedPtr<const SunsetMoves::FRig> Rig;
	FString RigWhy;          // (why the last skeleton asked about is not one the moves fit)

	TSharedPtr<const SunsetMoves::FMove> Find(const FString& MoveName) const;
	// The moves' view of a skeletal mesh's skeleton (made once per mesh), or none, with RigWhy saying why.
	TSharedPtr<const SunsetMoves::FRig> RigFor(const USkeletalMesh* SkelMesh);
};

struct FSunsetBodyProxy : public FAnimInstanceProxy
{
	FSunsetBodyProxy() {}
	FSunsetBodyProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	float MoveWeight() const;

	TSharedPtr<const SunsetMoves::FRig> BodyRig;
	TArray<FTransform> Driven;              // the driver's pose this frame (each bone in the mesh's space)
	TArray<FTransform> TakeOverPose;        // the pose the character had when this took over, blended away over the first moments
	float TakeOverAlpha = 0.f;
	TSharedPtr<const SunsetMoves::FMove> PlayingMove, FadingMove, HoldMove, OldHold;          // (OldHold: the hold before, blended away)
	float MoveTime = 0.f, MoveSpeed = 1.f, OldTime = 0.f, OldSpeed = 1.f, OldWeight = 0.f;
	float HoldAlpha = 0.f, OldHoldAlpha = 0.f, AimAlpha = 0.f, Pitch = 0.f, Yaw = 0.f, Kick = 0.f;
};

UCLASS(Transient, NotBlueprintable)
class USunsetBodyAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	// set by the director, on the game thread
	TWeakObjectPtr<USkeletalMeshComponent> Driver;        // the hidden mesh City Sample's own animation runs on
	TSharedPtr<const SunsetMoves::FRig> Rig;
	TSharedPtr<const SunsetMoves::FMove> HoldPose;        // the weapon held (Hold_Pistol, ...): low and ready, or aimed
	bool bHolding = false, bAimed = false;
	float AimPitch = 0.f, AimYaw = 0.f;                   // (radians: up, and to the right of the way the body faces)

	void PlayMove(const TSharedPtr<const SunsetMoves::FMove>& NewMove, float Speed);
	void Recoil(float Strength);

	// read by the director
	bool bMoving = false, bWholeBody = false;            // a move is playing (with the whole body)
	float MoveLeft = 0.f;                                 // (seconds)
	bool bHoldShown = false;                              // the gun pose is not all blended away yet
	bool IsBusy() const { return bMoving || bHoldShown; }

	// (handed to the proxy)
	TSharedPtr<const SunsetMoves::FMove> PendingMove;
	float PendingSpeed = 1.f, PendingRecoil = 0.f;
	TArray<FTransform> TakeOver;

protected:
	virtual void NativeInitializeAnimation() override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FSunsetBodyProxy(this); }
};
