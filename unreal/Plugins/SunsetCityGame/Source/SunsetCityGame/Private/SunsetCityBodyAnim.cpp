#include "SunsetCityBodyAnim.h"

#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"

namespace SunsetBody
{
	static SunsetMoves::FXf ToXf(const FTransform& T)
	{
		const FQuat Q = T.GetRotation();
		const FVector P = T.GetTranslation(), S = T.GetScale3D();
		SunsetMoves::FXf X;
		X.R = SunsetMoves::MakeRot(Q.X, Q.Y, Q.Z, Q.W);
		X.T = SunsetMoves::Make(P.X, P.Y, P.Z);
		X.S = SunsetMoves::Make(S.X, S.Y, S.Z);
		return X;
	}

	static FTransform ToUe(const SunsetMoves::FXf& X)
	{
		FQuat Q(X.R.X, X.R.Y, X.R.Z, X.R.W);
		Q.Normalize();
		return FTransform(Q, FVector(X.T.X, X.T.Y, X.T.Z), FVector(X.S.X, X.S.Y, X.S.Z));
	}

	// a pose given in the mesh's space, as each bone in its parent's space
	static void Locals(const FReferenceSkeleton& RefSkel, const TArray<FTransform>& InSpace, std::vector<SunsetMoves::FXf>& Out)
	{
		const int32 Num = RefSkel.GetNum();
		Out.resize(size_t(Num));
		for (int32 B = 0; B < Num; ++B)
		{
			const int32 Pa = RefSkel.GetParentIndex(B);
			Out[size_t(B)] = ToXf(Pa == INDEX_NONE ? InSpace[B] : InSpace[B].GetRelativeTransform(InSpace[Pa]));
		}
	}
}

// ------------------------------------------------------------------------------------------------------------------------ the moves

TSharedPtr<const SunsetMoves::FMove> FSunsetMoveBook::Find(const FString& MoveName) const
{
	const TSharedPtr<const SunsetMoves::FMove>* Found = ByName.Find(MoveName);
	return Found ? *Found : TSharedPtr<const SunsetMoves::FMove>();
}

TSharedPtr<const SunsetMoves::FRig> FSunsetMoveBook::RigFor(const USkeletalMesh* SkelMesh)
{
	if (!SkelMesh) return TSharedPtr<const SunsetMoves::FRig>();
	if (RigMesh.Get() == SkelMesh) return Rig;
	RigMesh = SkelMesh;
	Rig.Reset();
	RigWhy.Reset();
	const FReferenceSkeleton& RefSkel = SkelMesh->GetRefSkeleton();
	const int32 Num = RefSkel.GetNum();
	std::vector<std::string> Names(static_cast<size_t>(Num));
	std::vector<int> Parents(static_cast<size_t>(Num));
	std::vector<SunsetMoves::FXf> RefLocal(static_cast<size_t>(Num));
	for (int32 B = 0; B < Num; ++B)
	{
		Names[size_t(B)] = TCHAR_TO_UTF8(*RefSkel.GetBoneName(B).ToString());
		Parents[size_t(B)] = RefSkel.GetParentIndex(B);
		RefLocal[size_t(B)] = SunsetBody::ToXf(RefSkel.GetRefBonePose()[B]);
	}
	TSharedPtr<SunsetMoves::FRig> Made = MakeShared<SunsetMoves::FRig>();
	std::string Why;
	if (!Made->Build(Names, Parents, RefLocal, Why))
	{
		RigWhy = UTF8_TO_TCHAR(Why.c_str());
		UE_LOG(LogTemp, Warning, TEXT("Sunset City: the moves do not fit %s: %s."), *SkelMesh->GetName(), *RigWhy);
		return Rig;
	}
	Rig = Made;
	UE_LOG(LogTemp, Log, TEXT("Sunset City: the moves fit %s (%d bones, legs %.0f cm)."), *SkelMesh->GetName(), Num, Made->LegLength);
	return Rig;
}

// ------------------------------------------------------------------------------------------------------------------------ the game thread

void USunsetBodyAnim::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	// the pose the character has now (from the animation this one takes over from): blended away over the first moments
	if (const USkeletalMeshComponent* Mesh = GetSkelMeshComponent()) TakeOver = Mesh->GetComponentSpaceTransforms();
}

void USunsetBodyAnim::PlayMove(const TSharedPtr<const SunsetMoves::FMove>& NewMove, float Speed)
{
	PendingMove = NewMove;
	PendingSpeed = FMath::Clamp(Speed, 0.25f, 4.f);
	// (said at once: the proxy says so itself from the next frame)
	bMoving = NewMove.IsValid();
	bWholeBody = NewMove.IsValid() && NewMove->Mode == SunsetMoves::EMode::Full;
	MoveLeft = NewMove.IsValid() ? float(NewMove->Length()) / PendingSpeed : 0.f;
}

void USunsetBodyAnim::Recoil(float Strength)
{
	PendingRecoil += Strength;
}

void FSunsetBodyProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	USunsetBodyAnim* A = CastChecked<USunsetBodyAnim>(InAnimInstance);
	BodyRig = A->Rig;
	Driven.Reset();
	if (const USkeletalMeshComponent* D = A->Driver.Get()) Driven = D->GetComponentSpaceTransforms();

	// the pose taken over from: held until the driver has a pose, then blended away
	if (A->TakeOver.Num() > 0)
	{
		TakeOverPose = MoveTemp(A->TakeOver);
		A->TakeOver.Reset();
		TakeOverAlpha = 1.f;
	}
	else if (Driven.Num() > 0)
	{
		TakeOverAlpha = FMath::Max(0.f, TakeOverAlpha - DeltaSeconds / 0.2f);
		if (TakeOverAlpha <= 0.f) TakeOverPose.Reset();
	}

	// the move playing, and the one before it (blended away quickly when a new one starts)
	if (A->PendingMove.IsValid())
	{
		if (PlayingMove.IsValid())
		{
			FadingMove = PlayingMove;
			OldTime = MoveTime;
			OldSpeed = MoveSpeed;
			OldWeight = MoveWeight();
		}
		PlayingMove = A->PendingMove;
		A->PendingMove.Reset();
		MoveTime = 0.f;
		MoveSpeed = A->PendingSpeed;
	}
	else if (PlayingMove.IsValid())
	{
		MoveTime += DeltaSeconds * MoveSpeed;
		if (MoveTime >= float(PlayingMove->Length())) PlayingMove.Reset();
	}
	if (FadingMove.IsValid())
	{
		OldTime += DeltaSeconds * OldSpeed;
		OldWeight -= DeltaSeconds / 0.15f;
		if (OldWeight <= 0.f) FadingMove.Reset();
	}
	A->bMoving = PlayingMove.IsValid();
	A->bWholeBody = PlayingMove.IsValid() && PlayingMove->Mode == SunsetMoves::EMode::Full;
	A->MoveLeft = PlayingMove.IsValid() ? (float(PlayingMove->Length()) - MoveTime) / FMath::Max(0.05f, MoveSpeed) : 0.f;

	// the weapon: held ready, or aimed (another weapon's hold: the one before blended away as this one comes in)
	if (A->HoldPose != HoldMove)
	{
		if (HoldMove.IsValid() && HoldAlpha > OldHoldAlpha) { OldHold = HoldMove; OldHoldAlpha = HoldAlpha; }
		HoldMove = A->HoldPose;
		HoldAlpha = 0.f;
	}
	HoldAlpha = FMath::FInterpConstantTo(HoldAlpha, (A->bHolding && HoldMove.IsValid()) ? 1.f : 0.f, DeltaSeconds, 4.f);
	if (OldHold.IsValid())
	{
		OldHoldAlpha -= DeltaSeconds / 0.25f;
		if (OldHoldAlpha <= 0.f) { OldHold.Reset(); OldHoldAlpha = 0.f; }
	}
	AimAlpha = FMath::FInterpConstantTo(AimAlpha, A->bAimed ? 1.f : 0.f, DeltaSeconds, 7.f);
	Pitch = A->AimPitch;
	Yaw = A->AimYaw;
	A->bHoldShown = HoldAlpha > 0.f || OldHold.IsValid();

	// the kick of a shot: at once, gone in a moment
	Kick = FMath::Min(1.5f, FMath::Max(0.f, Kick - DeltaSeconds * 6.f) + A->PendingRecoil);
	A->PendingRecoil = 0.f;
}

float FSunsetBodyProxy::MoveWeight() const
{
	if (!PlayingMove.IsValid()) return 0.f;
	const float In = FMath::Clamp(MoveTime / 0.12f, 0.f, 1.f);
	const float Out = FMath::Clamp((float(PlayingMove->Length()) - MoveTime) / 0.25f, 0.f, 1.f);
	return FMath::Min(In, Out);
}

// ------------------------------------------------------------------------------------------------------------------------ the pose

bool FSunsetBodyProxy::Evaluate(FPoseContext& Output)
{
	FCompactPose& OutPose = Output.Pose;
	const FBoneContainer& Bones = OutPose.GetBoneContainer();
	const FReferenceSkeleton& RefSkel = Bones.GetReferenceSkeleton();
	const int32 Num = RefSkel.GetNum();

	// City Sample's own pose, from the driver (blended from the pose taken over at first; that alone until the driver has one)
	std::vector<SunsetMoves::FXf> Base;
	const bool bDriven = Driven.Num() == Num;
	const bool bWas = TakeOverPose.Num() == Num && TakeOverAlpha > 0.f;
	if (!bDriven && !bWas)
	{
		Output.ResetToRefPose();
		return true;
	}
	SunsetBody::Locals(RefSkel, bDriven ? Driven : TakeOverPose, Base);
	if (bDriven && bWas)
	{
		std::vector<SunsetMoves::FXf> Was;
		SunsetBody::Locals(RefSkel, TakeOverPose, Was);
		const std::vector<char> Every(size_t(Num), 1);
		SunsetMoves::Blend(Base, Was, double(TakeOverAlpha), Every);
	}

	if (BodyRig.IsValid() && BodyRig->Num() == Num)
	{
		const SunsetMoves::FRig& R = *BodyRig;
		SunsetMoves::FPose Posed;
		std::vector<char> Mask;
		// a move put on over the pose so far, by Weight (0..1), for the bones it moves
		auto Layer = [&](const SunsetMoves::FFrame& Frame, SunsetMoves::EMode LayerMode, const SunsetMoves::FHow& LayerHow, float Weight)
		{
			if (Weight <= 0.001f) return;
			Posed.From(R, Base);
			SunsetMoves::Apply(R, Posed, Frame, LayerMode, LayerHow);
			SunsetMoves::Changes(R, LayerMode, Mask, LayerHow);
			SunsetMoves::Blend(Base, Posed.Local, double(FMath::Min(Weight, 1.f)), Mask);
		};

		// the weapon: low and ready (the right arm, or both), or aimed with the arms, the chest and the head where the camera looks (as far
		// as the hold says: a hostage's hold stays level)
		auto HoldWeapon = [&](const SunsetMoves::FMove& H, float HoldShare)
		{
			if (HoldShare <= 0.001f) return;
			const SunsetMoves::FFrame& AimedFrame = H.Frames.front();
			const SunsetMoves::FFrame& ReadyFrame = H.Frames.size() > 1 ? H.Frames[1] : H.Frames.front();
			const float ReadyWeight = HoldShare * (1.f - AimAlpha);
			SunsetMoves::FHow ReadyHow;
			switch (H.Ready)
			{
			case SunsetMoves::EReady::Turned:          // (a hold of one frame, as PistolAim: it turned down, the right arm only)
				ReadyHow.bOnlyRightArm = true;
				ReadyHow.Pitch = -0.85;
				Layer(AimedFrame, SunsetMoves::EMode::Hold, ReadyHow, ReadyWeight);
				break;
			case SunsetMoves::EReady::Right:
				ReadyHow.bOnlyRightArm = true;
				Layer(ReadyFrame, SunsetMoves::EMode::Hold, ReadyHow, ReadyWeight);
				break;
			case SunsetMoves::EReady::Arms:
				ReadyHow.bArmsOnly = true;
				Layer(ReadyFrame, SunsetMoves::EMode::Hold, ReadyHow, ReadyWeight);
				break;
			case SunsetMoves::EReady::None:
				break;
			}
			SunsetMoves::FHow AimHow;
			AimHow.Pitch = double(Pitch) * H.Aim;
			AimHow.Yaw = double(Yaw) * H.Aim;
			Layer(AimedFrame, SunsetMoves::EMode::Hold, AimHow, HoldShare * AimAlpha);
		};
		if (OldHold.IsValid()) HoldWeapon(*OldHold, OldHoldAlpha);
		if (HoldMove.IsValid()) HoldWeapon(*HoldMove, HoldAlpha);

		// the kick of a shot: the muzzle up, the arm and the chest a little with it
		if (Kick > 0.01f)
		{
			Posed.From(R, Base);
			const SunsetMoves::FVec Side = SunsetMoves::Turn(SunsetMoves::AxisAngle(R.Up, double(Yaw * AimAlpha)), R.Right);
			const double K = double(Kick);
			Posed.TurnBone(R, R.Spine.back(), SunsetMoves::AxisAngle(Side, -0.03 * K));
			Posed.TurnBone(R, R.Bone[SunsetMoves::UpperArmR], SunsetMoves::AxisAngle(Side, -0.09 * K));
			Posed.TurnBone(R, R.Bone[SunsetMoves::HandR], SunsetMoves::AxisAngle(Side, -0.32 * K));
			Base = Posed.Local;
		}

		// the left hand on the gun (where the hold says), wherever the aim and the kick have put it: while aimed, and while ready too if both
		// hands hold it then; not while a move has the arms (a reload, a throw: the move's own left hand)
		const auto HasArms = [](const TSharedPtr<const SunsetMoves::FMove>& M) { return M.IsValid() && M->Mode != SunsetMoves::EMode::Torso; };
		const float MoveBusy = FMath::Max(HasArms(PlayingMove) ? MoveWeight() : 0.f, HasArms(FadingMove) ? OldWeight : 0.f);
		if (HoldMove.IsValid() && HoldMove->bLeftHand)
		{
			const float HandsShare = HoldMove->Ready == SunsetMoves::EReady::Arms ? 1.f : AimAlpha;
			const float SupportWeight = HoldAlpha * HandsShare * (1.f - FMath::Clamp(MoveBusy, 0.f, 1.f));
			if (SupportWeight > 0.001f)
			{
				Posed.From(R, Base);
				if (SunsetMoves::ReachLeftHand(R, Posed, HoldMove->LeftSpot, HoldMove->LeftKnuckles, HoldMove->LeftSide))
				{
					Mask.assign(size_t(Num), 0);
					SunsetMoves::MarkFrom(R, R.Bone[SunsetMoves::UpperArmL], Mask);
					SunsetMoves::Blend(Base, Posed.Local, double(FMath::Min(SupportWeight, 1.f)), Mask);
				}
			}
		}

		// a punch, a kick, the knife, a reload, a throw, a flinch (turned where the camera looks as far as the move says: a shot, a throw)
		const auto TurnedBy = [&](const SunsetMoves::FMove& M)
		{
			SunsetMoves::FHow How;
			How.Pitch = double(Pitch) * M.Aim;
			How.Yaw = double(Yaw) * M.Aim;
			return How;
		};
		if (FadingMove.IsValid()) Layer(SunsetMoves::Sample(*FadingMove, double(OldTime)), FadingMove->Mode, TurnedBy(*FadingMove), OldWeight);
		if (PlayingMove.IsValid()) Layer(SunsetMoves::Sample(*PlayingMove, double(MoveTime)), PlayingMove->Mode, TurnedBy(*PlayingMove), MoveWeight());
	}

	for (FCompactPoseBoneIndex I : OutPose.ForEachBoneIndex())
	{
		const int32 B = Bones.MakeMeshPoseIndex(I).GetInt();
		if (B >= 0 && B < Num) OutPose[I] = SunsetBody::ToUe(Base[size_t(B)]);
	}
	return true;
}
