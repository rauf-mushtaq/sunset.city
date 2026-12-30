// The faces of the people the game puts out, and of the player wearing someone's look (SunsetCityFace.cpp).
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimCurveTypes.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/NamedValueArray.h"
#include "SunsetCityFaceLogic.h"
#include "SunsetCityFace.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USkeletalMeshComponent;
class USkinnedMeshComponent;

namespace SunsetFaces
{
	// Whether a part of someone is a face with Epic's facial rig in it (City Sample's people have one each).
	bool IsFace(const USkinnedMeshComponent* Part);
	// A face about to be put on someone, not registered yet: it moves by this file's animation, every frame.
	void Begin(USkeletalMeshComponent* Face);
	// It is on them: its head and neck go where Body's are from now on, and it is shaped for their build (told by the name of the body's mesh).
	void Follow(USkeletalMeshComponent* Face, USkeletalMeshComponent* Body, const FString& Build);
	// Whose face a mesh is ("m_004_nrw_FaceMesh"), or nothing if it is not one.
	FString NameOf(const USkinnedMeshComponent* Part);
}

struct FSunsetFaceProxy : public FAnimInstanceProxy
{
	FSunsetFaceProxy() {}
	FSunsetFaceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	// a bone the face has in common with the body, or one that such a bone hangs from
	struct FShared
	{
		int32 Bone = INDEX_NONE;          // (of the face)
		int32 Up = INDEX_NONE;            // (where the one it hangs from is in this list)
		int32 Theirs = INDEX_NONE;        // (of the body; none: it stays as it is made)
		FTransform Rest;
	};
	void FollowBody(const USkeletalMeshComponent* Face, const USkeletalMeshComponent* Body);

	TArray<FShared> Shared;
	TArray<int32> SharedIn;                   // (each bone of the face: where it is in that list, or not)
	TArray<FTransform> Space, Local;          // (each of them this frame: in the mesh's space, and against the one it hangs from)
	TWeakObjectPtr<const USkeletalMesh> SharedFace, SharedBody;
	int32 SharedMoving = -1;
	bool bHead = false;                       // (the face's own space is known: X to its left, Y down, Z out of it)
	int32 HeadIn = INDEX_NONE;
	FTransform FaceInHead, FaceSpace;
	FVector EyeL = FVector(3.2, -2.24, 8.98), EyeR = FVector(-3.2, -2.24, 8.98);

	enum { Neutral, Happy, Angry, Concerned, NumRecorded };
	const UAnimSequence* Recorded[NumRecorded] = {};
	float RecordedAt[NumRecorded] = {}, RecordedShare[NumRecorded] = {}, RecordedRate = 1.f;
	bool bStarted = false;
	float Cheer = 0.f, Worry = 0.f;           // (how they are when nothing is the matter: each a little their own)

	SunsetFace::FGaze Gaze;
	SunsetFace::FFace Eyes, Words;
	float GazeAlpha = 0.f, Says = 0.f, MoodShare[SunsetFace::NumMoods] = {};
	float Keep[SunsetFace::NumCurves] = {}, Add[SunsetFace::NumCurves] = {};          // (each curve of SunsetFace::Curves: how much of the recording's stays, and what is put on it)
	UE::Anim::TNamedValueArray<FDefaultAllocator, UE::Anim::FCurveElementIndexed> Which;          // (their names, and which each is)
};

UCLASS(Transient, NotBlueprintable)
class USunsetFaceAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<USkeletalMeshComponent> Body;          // (whose head it is; what they look at and say is on the body's animation: FSunsetActing)
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Recorded;

protected:
	virtual void NativeInitializeAnimation() override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FSunsetFaceProxy(this); }
};
