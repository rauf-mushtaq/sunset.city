// The faces of the people the game puts out (police on foot, clerks, customers, whoever you talk with) and of the player wearing someone's look.
//
// City Sample's faces are meshes of their own, put on the body: the head, the neck and the top of the chest, on a skeleton with the body's bones
// down to the head and some seven hundred of the face's own under it. Their own animation asks City Sample's own kind of person which body it is
// to follow; on anyone else it follows none, and the head stays where it would be on someone standing up straight, whatever the body does. So the
// faces the game puts on people move by this instead:
//   - the neck and the head go where the body's are, bone by bone, whatever moves the body (its own moves, a ragdoll, the player's);
//   - the neck is shaped for a heavier or a slimmer body, as City Sample does with it (the face's "Frosty_ovw" and "Frosty_unw");
//   - City Sample's recordings of real faces play on it (they blink, the eyes jump about, the mouth is never quite still), a different part of
//     them for each person, and mixed as they feel: pleased, cross, frightened, sad;
//   - the eyes look at who they look at (the head only turns most of the way, and later: people's eyes go first), with small jumps from eye to eye
//     to mouth, and glances away while they think of what to say;
//   - the mouth says what they say (SunsetCityFaceLogic.h: the sounds of the line, one running into the next).
// All of it goes in as the controls of Epic's facial rig (curves, 0 to 1), which the face's own mesh turns into its bones afterwards, wrinkles,
// lids and all, exactly as in a MetaHuman.
#include "SunsetCityFace.h"
#include "SunsetCityBodyAnim.h"

#include "Animation/AnimSequence.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"

namespace SunsetFaces
{
	static const FName FaceRoot(TEXT("FACIAL_C_FacialRoot"));

	bool IsFace(const USkinnedMeshComponent* Part)
	{
		const USkeletalMeshComponent* S = Cast<USkeletalMeshComponent>(Part);
		const USkeletalMesh* M = S ? S->GetSkeletalMeshAsset() : nullptr;
		return M && M->GetRefSkeleton().FindBoneIndex(FaceRoot) != INDEX_NONE && M->GetRefSkeleton().FindBoneIndex(TEXT("head")) != INDEX_NONE;
	}

	FString NameOf(const USkinnedMeshComponent* Part)
	{
		return IsFace(Part) ? CastChecked<USkeletalMeshComponent>(Part)->GetSkeletalMeshAsset()->GetName() : FString();
	}

	void Begin(USkeletalMeshComponent* Face)
	{
		if (!Face) return;
		Face->SetAnimInstanceClass(USunsetFaceAnim::StaticClass());
		Face->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;          // (or a head is left behind when it comes into sight)
		Face->bEnableUpdateRateOptimizations = false;
	}

	void Follow(USkeletalMeshComponent* Face, USkeletalMeshComponent* Body, const FString& Build)
	{
		USunsetFaceAnim* A = Face ? Cast<USunsetFaceAnim>(Face->GetAnimInstance()) : nullptr;
		if (!A || !Body) return;
		A->Body = Body;
		Face->AddTickPrerequisiteComponent(Body);          // (the body first, each frame: the head is never a frame behind it)
		const TCHAR* const Shape = Build.Contains(TEXT("_ovw_")) ? TEXT("Frosty_ovw") : Build.Contains(TEXT("_unw_")) ? TEXT("Frosty_unw") : nullptr;
		if (Shape) Face->SetMorphTarget(FName(Shape), 1.f);
		static bool bTold = false;
		if (!bTold) UE_LOG(LogTemp, Log, TEXT("Sunset City faces: %s goes with %s%s%s"), *GetNameSafe(Face->GetSkeletalMeshAsset()), *Build, Shape ? TEXT(", shaped by ") : TEXT(""), Shape ? Shape : TEXT(""));
		bTold = true;
	}
}

void USunsetFaceAnim::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	static const TCHAR* const Kinds[FSunsetFaceProxy::NumRecorded] = { TEXT("Neutral"), TEXT("Happy"), TEXT("Angry"), TEXT("Concerned") };
	Recorded.SetNum(FSunsetFaceProxy::NumRecorded);
	for (int32 i = 0; i < Recorded.Num(); ++i)
	{
		if (!Recorded[i]) Recorded[i] = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Crowd/Character/Anims/Facial/Crowd_%s.Crowd_%s"), Kinds[i], Kinds[i]));
	}
}

// The bones the face has in common with the body, where the body has them now. (Which they are is worked out once, and again if the body moves
// fewer of its bones than before, further off: one it does not move is where it was the last time it did.)
void FSunsetFaceProxy::FollowBody(const USkeletalMeshComponent* Face, const USkeletalMeshComponent* Body)
{
	const USkeletalMesh* FaceMesh = Face ? Face->GetSkeletalMeshAsset() : nullptr;
	const USkeletalMesh* BodyMesh = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	if (!FaceMesh || !BodyMesh)
	{
		Shared.Reset();
		Local.Reset();
		SharedFace.Reset();
		bHead = false;
		return;
	}
	if (SharedFace.Get() != FaceMesh || SharedBody.Get() != BodyMesh || SharedMoving != Body->RequiredBones.Num())
	{
		SharedFace = FaceMesh;
		SharedBody = BodyMesh;
		SharedMoving = Body->RequiredBones.Num();
		Shared.Reset();
		const FReferenceSkeleton& Mine = FaceMesh->GetRefSkeleton();
		const FReferenceSkeleton& Theirs = BodyMesh->GetRefSkeleton();
		const TArray<FTransform>& Rest = Mine.GetRefBonePose();
		TArray<bool> Moving;
		Moving.Init(SharedMoving == 0, Theirs.GetNum());
		for (const FBoneIndexType B : Body->RequiredBones) if (Moving.IsValidIndex(B)) Moving[B] = true;
		const int32 Num = Mine.GetNum();
		TArray<int32> Match;
		TArray<bool> Wanted;
		Match.Init(INDEX_NONE, Num);
		SharedIn.Init(INDEX_NONE, Num);
		Wanted.Init(false, Num);
		for (int32 B = 0; B < Num; ++B)
		{
			const int32 T = Theirs.FindBoneIndex(Mine.GetBoneName(B));
			if (T == INDEX_NONE || !Moving[T]) continue;
			Match[B] = T;
			for (int32 Up = B; Up != INDEX_NONE && !Wanted[Up]; Up = Mine.GetParentIndex(Up)) Wanted[Up] = true;
		}
		for (int32 B = 0; B < Num; ++B)
		{
			if (!Wanted[B]) continue;
			FShared S;
			S.Bone = B;
			S.Theirs = Match[B];
			const int32 Up = Mine.GetParentIndex(B);
			S.Up = Up == INDEX_NONE ? INDEX_NONE : SharedIn[Up];
			S.Rest = Rest[B];
			SharedIn[B] = Shared.Add(S);
		}
		const int32 Root = Mine.FindBoneIndex(SunsetFaces::FaceRoot);
		HeadIn = Root != INDEX_NONE && Mine.GetParentIndex(Root) != INDEX_NONE ? SharedIn[Mine.GetParentIndex(Root)] : INDEX_NONE;
		bHead = HeadIn != INDEX_NONE;
		if (bHead) FaceInHead = Rest[Root];
		const int32 L = Mine.FindBoneIndex(TEXT("FACIAL_L_Eye")), R = Mine.FindBoneIndex(TEXT("FACIAL_R_Eye"));
		if (L != INDEX_NONE && Mine.GetParentIndex(L) == Root) EyeL = Rest[L].GetTranslation();
		if (R != INDEX_NONE && Mine.GetParentIndex(R) == Root) EyeR = Rest[R].GetTranslation();
	}
	const TArray<FTransform>& Now = Body->GetComponentSpaceTransforms();
	Space.SetNum(Shared.Num());
	Local.SetNum(Shared.Num());
	for (int32 i = 0; i < Shared.Num(); ++i)
	{
		const FShared& S = Shared[i];
		if (Now.IsValidIndex(S.Theirs)) Space[i] = Now[S.Theirs];
		else Space[i] = S.Up == INDEX_NONE ? S.Rest : S.Rest * Space[S.Up];
		Local[i] = S.Up == INDEX_NONE ? Space[i] : Space[i].GetRelativeTransform(Space[S.Up]);
	}
	if (bHead) FaceSpace = FaceInHead * Space[HeadIn];
}

void FSunsetFaceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	USunsetFaceAnim* A = CastChecked<USunsetFaceAnim>(InAnimInstance);
	const USkeletalMeshComponent* Face = A->GetSkelMeshComponent();
	const USkeletalMeshComponent* On = A->Body.Get();
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	FollowBody(Face, On);

	if (!bStarted)
	{
		// (nobody starts where another does, or goes exactly as fast)
		bStarted = true;
		for (int32 i = 0; i < NumRecorded; ++i) RecordedAt[i] = FMath::FRandRange(0.f, 15.f);
		RecordedRate = FMath::FRandRange(0.92f, 1.06f);
		const float Own = FMath::FRand();
		Cheer = Own < 0.35f ? FMath::FRandRange(0.1f, 0.35f) : 0.f;
		Worry = Own > 0.75f ? FMath::FRandRange(0.1f, 0.3f) : 0.f;
		MoodShare[SunsetFace::AsIs] = 1.f;
		for (int32 i = 0; i < SunsetFace::NumCurves; ++i) Which.Add(FName(*(FString(TEXT("CTRL_expressions_")) + UTF8_TO_TCHAR(SunsetFace::Curves[i].Name))), i);
	}

	// what whoever it is does, from the body's animation
	const FSunsetActing* Act = nullptr;
	bool bHandsUp = false;
	if (On)
	{
		if (const USunsetPersonAnim* Person = Cast<USunsetPersonAnim>(On->GetAnimInstance())) { Act = Person; bHandsUp = Person->bHandsUp; }
		else if (const USunsetBodyAnim* Me = Cast<USunsetBodyAnim>(On->GetAnimInstance())) Act = Me;
	}

	// how they feel, coming over the face in a moment (a fright, at once), and City Sample's recordings mixed to go with it
	const int32 Mood = bHandsUp ? int32(SunsetFace::Frightened) : Act ? FMath::Clamp(Act->Mood, 0, int32(SunsetFace::NumMoods) - 1) : int32(SunsetFace::AsIs);
	for (int32 m = 0; m < SunsetFace::NumMoods; ++m) MoodShare[m] = FMath::FInterpTo(MoodShare[m], m == Mood ? 1.f : 0.f, Dt, Mood == SunsetFace::Frightened ? 8.f : 2.8f);
	RecordedShare[Happy] = 0.6f * MoodShare[SunsetFace::Pleased] + Cheer * MoodShare[SunsetFace::AsIs];
	RecordedShare[Angry] = 0.65f * MoodShare[SunsetFace::Cross];
	RecordedShare[Concerned] = 0.75f * MoodShare[SunsetFace::Frightened] + 0.6f * MoodShare[SunsetFace::Sad] + Worry * MoodShare[SunsetFace::AsIs];
	RecordedShare[Neutral] = FMath::Max(0.f, 1.f - RecordedShare[Happy] - RecordedShare[Angry] - RecordedShare[Concerned]);
	for (int32 i = 0; i < NumRecorded; ++i)
	{
		Recorded[i] = A->Recorded.IsValidIndex(i) ? A->Recorded[i].Get() : nullptr;
		const float Long = Recorded[i] ? Recorded[i]->GetPlayLength() : 0.f;
		RecordedAt[i] = Long > 0.1f ? FMath::Fmod(RecordedAt[i] + Dt * RecordedRate, Long) : 0.f;
	}

	// the eyes on who they look at (as long as it is in front of them), from the head as it is now
	bool bLooks = false;
	if (Act && Act->bLooks && bHead && Face)
	{
		const FVector At = (FaceSpace * Face->GetComponentTransform()).InverseTransformPosition(Act->LooksAt);
		bLooks = At.Z > 12.0 && FMath::Abs(At.X) < At.Z * 2.2;
		if (bLooks)
		{
			// (the jumps are in centimetres on a face at arm's length; a glance away is as wide an angle at any distance)
			const float Far = Gaze.bAway ? FMath::Max(1.f, float(At.Size()) / 120.f) : 1.f;
			SunsetFace::LookAt(float(At.X) + Gaze.X * Far, float(At.Y) + Gaze.Y * Far, float(At.Z), 0.5f * float(EyeL.X - EyeR.X), float(EyeL.Y), float(EyeL.Z), Eyes);
		}
	}
	GazeAlpha = FMath::FInterpTo(GazeAlpha, bLooks ? 1.f : 0.f, Dt, 12.f);
	const bool bSays = Act && Act->Words.IsValid();
	Gaze.Update(Dt, bSays, bLooks, []() { return FMath::FRand(); });

	// the mouth on what they say
	Says = FMath::FInterpTo(Says, bSays ? 1.f : 0.f, Dt, 14.f);
	if (bSays) SunsetFace::Mouth(*Act->Words, Act->WordsAt, Act->Speaking, Words);

	SunsetFace::FFace Own;
	for (int32 C = 0; C < SunsetFace::NumControls; ++C)
	{
		float Moody = 0.f;
		for (int32 m = 0; m < SunsetFace::NumMoods; ++m) Moody += MoodShare[m] * SunsetFace::MoodOf(m, C);
		if (SunsetFace::IsMouth(C)) Own[C] = Words[C] * Says + Moody * (1.f - 0.6f * Says);
		else if (SunsetFace::IsGaze(C)) Own[C] = Eyes[C] * GazeAlpha;
		else Own[C] = Moody;
	}
	Own[SunsetFace::Blink] = FMath::Max(Own[SunsetFace::Blink], Gaze.Lids() * GazeAlpha);
	for (int32 i = 0; i < SunsetFace::NumCurves; ++i)
	{
		const int32 C = SunsetFace::Curves[i].Control;
		Keep[i] = SunsetFace::IsMouth(C) ? 1.f - 0.85f * Says : SunsetFace::IsGaze(C) ? 1.f - GazeAlpha : 1.f;
		Add[i] = Own[C];
	}
}

bool FSunsetFaceProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	FCompactPose& OutPose = Output.Pose;
	const FBoneContainer& Bones = OutPose.GetBoneContainer();
	if (Local.Num() > 0)
	{
		for (const FCompactPoseBoneIndex I : OutPose.ForEachBoneIndex())
		{
			const int32 B = Bones.MakeMeshPoseIndex(I).GetInt();
			const int32 In = SharedIn.IsValidIndex(B) ? SharedIn[B] : INDEX_NONE;
			if (Local.IsValidIndex(In)) OutPose[I] = Local[In];
		}
	}

	for (int32 i = 0; i < NumRecorded; ++i)
	{
		if (!Recorded[i] || RecordedShare[i] < 0.01f) continue;
		FBlendedCurve One;
		One.InitFrom(Output.Curve);
		Recorded[i]->EvaluateCurveData(One, FAnimExtractContext(double(RecordedAt[i])));
		Output.Curve.Accumulate(One, RecordedShare[i]);
	}
	UE::Anim::FNamedValueArrayUtils::Union(Output.Curve, Which, [this](UE::Anim::FCurveElement& Out, const UE::Anim::FCurveElementIndexed& One, UE::Anim::ENamedValueUnionFlags Flags)
	{
		if (EnumHasAnyFlags(Flags, UE::Anim::ENamedValueUnionFlags::ValidArg1) && One.Index >= 0 && One.Index < SunsetFace::NumCurves)
		{
			Out.Value = FMath::Clamp(Out.Value * Keep[One.Index] + Add[One.Index], 0.f, 1.f);
		}
	});
	return true;
}
