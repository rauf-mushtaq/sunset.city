#include "SunsetCityArmedAnim.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimationPoseData.h"
#include "BonePose.h"
#include "GameFramework/Pawn.h"

void USunsetArmedAnim::PlayAction(UAnimSequenceBase* Anim)
{
	if (!Anim || Anim->IsValidAdditive()) return;          // (an added-on movement needs a pose under it made for that: not used)
	PendingAction = Anim;
	Keep.AddUnique(Anim);
}

void FSunsetArmedProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	USunsetArmedAnim* A = CastChecked<USunsetArmedAnim>(InAnimInstance);
	Anims = A->Anims;
	if (A->PendingAction)
	{
		Action = A->PendingAction;
		A->PendingAction = nullptr;
		ActionTime = 0.f;
		ActionLength = FMath::Max(0.05f, Action->GetPlayLength());
	}
	else if (Action)
	{
		ActionTime += DeltaSeconds;
		if (ActionTime >= ActionLength) Action = nullptr;
	}
	AimAlpha = FMath::FInterpTo(AimAlpha, A->bAiming ? 1.f : 0.f, DeltaSeconds, 12.f);
	IdleTime += DeltaSeconds;

	// how fast and which way the player moves, against the way they face
	const APawn* P = A->TryGetPawnOwner();
	FVector V = P ? P->GetVelocity() : FVector::ZeroVector;
	V.Z = 0.0;
	const float Speed = float(V.Size());
	Move = FMath::FInterpTo(Move, FMath::Clamp(Speed / 140.f, 0.f, 1.f), DeltaSeconds, 10.f);
	if (P && Speed > 10.f)
	{
		const FVector L = P->GetActorRotation().UnrotateVector(V);
		Heading = FMath::RadiansToDegrees(FMath::Atan2(float(L.Y), float(L.X)));
	}
	// one step pattern shared by all four directions, at a rate that keeps the feet with the ground
	const float Len = Anims.Dir[0] ? FMath::Max(0.1f, Anims.Dir[0]->GetPlayLength()) : 1.f;
	Phase = FMath::Frac(Phase + DeltaSeconds * FMath::Clamp(Speed / 350.f, 0.5f, 2.f) / Len);
}

namespace SunsetArmed
{
	static void Sample(const UAnimSequenceBase* A, float Time, FPoseContext& Out)
	{
		if (!A) { Out.ResetToRefPose(); return; }
		FAnimationPoseData Data(Out);
		const FAnimExtractContext Ctx(static_cast<double>(Time));          // (not Ctx(double(Time)): C++ would read that as a function)
		if (const UAnimMontage* M = Cast<UAnimMontage>(A))
		{
			if (M->SlotAnimTracks.Num() > 0) M->SlotAnimTracks[0].AnimTrack.GetAnimationPose(Data, Ctx);
			else Out.ResetToRefPose();
			return;
		}
		A->GetAnimationPose(Data, Ctx);
	}

	static float Looped(const UAnimSequenceBase* A, float Time)
	{
		const float L = A ? FMath::Max(0.05f, A->GetPlayLength()) : 1.f;
		return FMath::Fmod(Time, L);
	}

	// Into = Into blended towards From by W (only the bones in Mask, if given).
	static void Mix(FCompactPose& Into, const FCompactPose& From, float W, const TArray<bool>* Mask = nullptr)
	{
		if (W <= 0.001f) return;
		for (FCompactPoseBoneIndex I : Into.ForEachBoneIndex())
		{
			if (Mask && !(*Mask)[I.GetInt()]) continue;
			if (W >= 0.999f) { Into[I] = From[I]; continue; }
			Into[I].BlendWith(From[I], W);
			Into[I].NormalizeRotation();
		}
	}
}

bool FSunsetArmedProxy::Evaluate(FPoseContext& Output)
{
	using namespace SunsetArmed;
	if (!Anims.Idle && !Anims.Dir[0]) return false;

	// standing
	Sample(Anims.Idle ? Anims.Idle : Anims.Dir[0], Looped(Anims.Idle ? Anims.Idle : Anims.Dir[0], IdleTime), Output);

	// moving: forward or back, blended with left or right
	if (Move > 0.01f && Anims.Dir[0])
	{
		const float Rad = FMath::DegreesToRadians(Heading);
		const float C = FMath::Cos(Rad), S = FMath::Sin(Rad);
		const UAnimSequenceBase* X = C >= 0.f ? Anims.Dir[0] : (Anims.Dir[1] ? Anims.Dir[1] : Anims.Dir[0]);
		const UAnimSequenceBase* Y = S >= 0.f ? (Anims.Dir[3] ? Anims.Dir[3] : Anims.Dir[0]) : (Anims.Dir[2] ? Anims.Dir[2] : Anims.Dir[0]);
		FPoseContext Walk(this), Side(this);
		Sample(X, Phase * FMath::Max(0.05f, X->GetPlayLength()), Walk);
		const float Wy = FMath::Abs(S) / FMath::Max(0.001f, FMath::Abs(C) + FMath::Abs(S));
		if (Wy > 0.01f)
		{
			Sample(Y, Phase * FMath::Max(0.05f, Y->GetPlayLength()), Side);
			Mix(Walk.Pose, Side.Pose, Wy);
		}
		Mix(Output.Pose, Walk.Pose, Move);
	}

	// the upper body: spine_01 and everything above it
	TArray<bool> Upper;
	if (AimAlpha > 0.01f || Action)
	{
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const int32 MeshIndex = Bones.GetReferenceSkeleton().FindBoneIndex(TEXT("spine_01"));
		const FCompactPoseBoneIndex Spine = MeshIndex != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
		Upper.SetNumZeroed(Output.Pose.GetNumBones());
		for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
		{
			if (Spine.GetInt() == INDEX_NONE) { Upper[I.GetInt()] = true; continue; }
			const FCompactPoseBoneIndex Parent = Output.Pose.GetParentBoneIndex(I);
			Upper[I.GetInt()] = I == Spine || (Parent.GetInt() != INDEX_NONE && Upper[Parent.GetInt()]);
		}
	}

	// aiming down the sights
	if (AimAlpha > 0.01f && Anims.Aim)
	{
		FPoseContext Aim(this);
		Sample(Anims.Aim, Looped(Anims.Aim, IdleTime), Aim);
		Mix(Output.Pose, Aim.Pose, AimAlpha, &Upper);
	}

	// a shot, a reload, drawing the gun, a punch, a throw
	if (Action)
	{
		const float In = FMath::Clamp(ActionTime / 0.06f, 0.f, 1.f);
		const float Out = FMath::Clamp((ActionLength - ActionTime) / 0.15f, 0.f, 1.f);
		FPoseContext Act(this);
		Sample(Action, ActionTime, Act);
		Mix(Output.Pose, Act.Pose, FMath::Min(In, Out), &Upper);
	}
	return true;
}
