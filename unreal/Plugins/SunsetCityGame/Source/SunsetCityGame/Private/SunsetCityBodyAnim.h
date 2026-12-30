// The player's body while one of Sunset City's moves plays, or while a weapon is in hand (SunsetCityBody.cpp says when).
//
// City Sample's own animation still moves the body: it runs on a hidden copy of the character's mesh (the "driver"), and its pose is
// taken from there each frame. The moves are put on over it (SunsetCityMoves.h turns the character's own bones so that each part of the
// body points the way the move says): a punch, a kick or the knife with the whole body; a reload, a throw or a draw with the upper body; a
// flinch with the spine and the head; running flat out, round and round with the whole body; the weapon held low and ready (the arms) or aimed where the camera looks (the arms, the chest and the
// head), the left hand kept on the gun wherever it goes; and the kick of a shot. Written in C++, with no animation blueprint.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "SunsetCityFaceLogic.h"
#include "SunsetCityMoves.h"
#include "SunsetCityBodyAnim.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;

// The moves read from the plugin's Moves folder, and the skeleton they were last fitted to.
struct FSunsetMoveBook
{
	TMap<FString, TArray<TSharedPtr<const SunsetMoves::FMove>>> Groups;          // by the name before "_" (Kick_Front, Kick_Knee: Kick)
	TMap<FString, TSharedPtr<const SunsetMoves::FMove>> ByName;
	TMap<TWeakObjectPtr<const USkeletalMesh>, TSharedPtr<const SunsetMoves::FRig>> Rigs;          // (each body asked about; none: they do not fit it)
	FString RigWhy;          // (why the last skeleton asked about is not one the moves fit)

	TSharedPtr<const SunsetMoves::FMove> Find(const FString& MoveName) const;
	// The moves' view of a skeletal mesh's skeleton (made once per mesh), or none, with RigWhy saying why.
	TSharedPtr<const SunsetMoves::FRig> RigFor(const USkeletalMesh* SkelMesh);
};

// How someone behaves while they talk (or only look at somebody), as the game says: who they look at, whether they are speaking (the head goes with
// the words), a gesture to make, a nod or a shake of the head. The player and the people the game puts out have it alike.
struct FSunsetActing
{
	bool bLooks = false;                                  // someone to look at (their eyes, in the world), or no one: the head turns to them as far as a head does
	FVector LooksAt = FVector::ZeroVector;
	float EyeUp = 72.f;                                   // (their own eyes over the middle of their capsule)
	float Speaking = 0.f;                                 // (0 to 1: how loud, just now)
	int32 Mood = 0;                                       // (how they feel, on the face: SunsetFace::EMood)
	TSharedPtr<const SunsetFace::FTrack> Words;           // what they are saying, as the sounds the mouth makes for it, and how far they are with it (seconds); none: nothing
	float WordsAt = 0.f;

	void Gesture(const TSharedPtr<const SunsetMoves::FMove>& Move, float Rate = 1.f) { PendingGesture = Move; PendingRate = Rate; }
	void Nod(float Strength = 1.f) { PendingNod = Strength; }
	void ShakeHead(float Strength = 1.f) { PendingShake = Strength; }

	// (handed to the proxy)
	TSharedPtr<const SunsetMoves::FMove> PendingGesture;
	float PendingRate = 1.f, PendingNod = 0.f, PendingShake = 0.f;
};

// ... and how far they are with it: the proxy's half.
struct FSunsetActingPose
{
	TSharedPtr<const SunsetMoves::FMove> Now, Before;          // the gesture, and the one before it, blended away as this one comes in
	float Time = 0.f, Rate = 1.f, BeforeTime = 0.f, BeforeRate = 1.f, BeforeWeight = 0.f;
	float LookAlpha = 0.f, LookPitch = 0.f, LookYaw = 0.f;
	float Speak = 0.f, Clock = 0.f, NodTime = -1.f, NodPower = 0.f, ShakeTime = -1.f, ShakePower = 0.f;
	float AddPitch = 0.f, AddYaw = 0.f, AddRoll = 0.f;          // (the head's own small movements, radians)

	void Update(FSunsetActing& From, const AActor* Who, float Dt);
	float Weight() const;
	bool IsBusy() const { return Now.IsValid() || Before.IsValid() || LookAlpha > 0.004f; }
	// The head turned to who they look at, from whatever it was doing: shared out along the neck, eased in and out.
	void TurnHead(const SunsetMoves::FRig& Rig, SunsetMoves::FPose& Posed, std::vector<SunsetMoves::FXf>& Base) const;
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
	bool bPlayingUnder = false, bFadingUnder = false;          // (a jump: the weapon's hold goes on over it, so a gun stays up)
	// going round and round over City Sample's own legs: running flat out, or walking or running with a gun aimed (and the one before it,
	// blended away: they all start as the right foot comes down, so one phase does for both)
	TSharedPtr<const SunsetMoves::FMove> SprintMove, OldSprint;
	float SprintAlpha = 0.f, SprintPhase = 0.f, OldSprintShare = 0.f, LegsYaw = 0.f;
	FSunsetActingPose Acting;          // (in a conversation)
};

UCLASS(Transient, NotBlueprintable)
class USunsetBodyAnim : public UAnimInstance, public FSunsetActing
{
	GENERATED_BODY()

public:
	// set by the director, on the game thread
	TWeakObjectPtr<USkeletalMeshComponent> Driver;        // the hidden mesh City Sample's own animation runs on
	TSharedPtr<const SunsetMoves::FRig> Rig;
	TSharedPtr<const SunsetMoves::FMove> HoldPose;        // the weapon held (Hold_Pistol, ...): low and ready, or aimed
	bool bHolding = false, bAimed = false;
	float AimPitch = 0.f, AimYaw = 0.f;                   // (radians: up, and to the right of the way the body faces)
	TSharedPtr<const SunsetMoves::FMove> Sprint;          // running flat out (Run_Sprint), or on the move with a gun aimed (Run_Shoot, Walk_Shoot)
	bool bSprinting = false;
	float GroundSpeed = 0.f;                              // (cm a second)
	float GoingWay = 0.f;                                 // (radians to the right of the way the body faces: which way it goes, with a gun aimed)
	float SlowestRound = 1.45f, FastestRound = 2.4f;      // (times round a second)

	// (bUnder: under the weapon's hold, which goes on over it: a jump)
	void PlayMove(const TSharedPtr<const SunsetMoves::FMove>& NewMove, float Speed, bool bUnder = false);
	void Recoil(float Strength);

	// read by the director
	bool bMoving = false, bWholeBody = false;            // a move is playing (with the whole body)
	bool bUnderHold = false;                              // (and it is under the weapon's hold)
	float MoveLeft = 0.f;                                 // (seconds)
	bool bHoldShown = false;                              // the gun pose is not all blended away yet
	bool bSprintShown = false;                            // (nor the sprint)
	bool bActing = false;                                 // (nor what they do in a conversation)
	bool IsBusy() const { return bMoving || bHoldShown || bSprintShown || bActing || bLooks; }

	// (handed to the proxy)
	TSharedPtr<const SunsetMoves::FMove> PendingMove;
	float PendingSpeed = 1.f, PendingRecoil = 0.f;
	bool bPendingUnder = false;
	TArray<FTransform> TakeOver;

protected:
	virtual void NativeInitializeAnimation() override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FSunsetBodyProxy(this); }
};

// ------------------------------------------------------------------------------------------------------------------------ people the game puts out

// The moves a person the game puts in the street plays (a police officer on foot, a clerk): standing, walking and running round and round
// as fast as they go (flat out, a sprint), hands up, a pistol held ready or aimed, a flinch. Any of them may be missing.
struct FSunsetPersonMoves
{
	TSharedPtr<const SunsetMoves::FMove> Idle, Walk, Run, Sprint, Hold, Raise;
};

struct FSunsetPersonProxy : public FAnimInstanceProxy
{
	FSunsetPersonProxy() {}
	FSunsetPersonProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	TSharedPtr<const SunsetMoves::FRig> BodyRig;
	FSunsetPersonMoves Moves;
	TSharedPtr<const SunsetMoves::FMove> Once;          // a move played once over the rest (a flinch)
	float OnceTime = 0.f;
	float Phase = 0.f, IdlePhase = 0.f, RaisePhase = 0.f;          // (how far round each cycle)
	float Speed = 0.f, LegsYaw = 0.f, WalkShare = 0.f, RunShare = 0.f, SprintShare = 0.f;
	float HoldAlpha = 0.f, AimAlpha = 0.f, RaiseAlpha = 0.f, Pitch = 0.f, Yaw = 0.f, Kick = 0.f;
	FSunsetActingPose Acting;          // (the head turned to someone; gestures)
};

// The animation of a person the game puts out, on any body Sunset City's moves fit (City Sample's people): all its own, from the Moves
// folder, with no animation blueprint and nothing of Lyra's.
UCLASS(Transient, NotBlueprintable)
class USunsetPersonAnim : public UAnimInstance, public FSunsetActing
{
	GENERATED_BODY()

public:
	// set by the director, on the game thread
	TSharedPtr<const SunsetMoves::FRig> Rig;
	FSunsetPersonMoves Moves;
	bool bArmed = false, bAiming = false, bHandsUp = false;
	float AimPitch = 0.f, AimYaw = 0.f;                   // (radians: up, and to the right of the way the body faces)

	void Shot() { PendingKick += 1.f; }
	void PlayOnce(const TSharedPtr<const SunsetMoves::FMove>& Move) { PendingOnce = Move; }
	float StartAt = -1.f;          // (how far round their move they start, 0 to 1: two who do the same do not do it together)

	// (handed to the proxy)
	float PendingKick = 0.f;
	TSharedPtr<const SunsetMoves::FMove> PendingOnce;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FSunsetPersonProxy(this); }
};
