#include "SunsetCityBodyAnim.h"

#include "Animation/AnimSequenceBase.h"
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
	if (const TSharedPtr<const SunsetMoves::FRig>* Had = Rigs.Find(TWeakObjectPtr<const USkeletalMesh>(SkelMesh))) return *Had;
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
	// (bodies come and go: forget the ones whose mesh has gone)
	for (auto It = Rigs.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
	TSharedPtr<SunsetMoves::FRig> Made = MakeShared<SunsetMoves::FRig>();
	std::string Why;
	if (!Made->Build(Names, Parents, RefLocal, Why))
	{
		RigWhy = UTF8_TO_TCHAR(Why.c_str());
		UE_LOG(LogTemp, Warning, TEXT("Sunset City: the moves do not fit %s: %s."), *SkelMesh->GetName(), *RigWhy);
		Rigs.Add(TWeakObjectPtr<const USkeletalMesh>(SkelMesh), TSharedPtr<const SunsetMoves::FRig>());
		return TSharedPtr<const SunsetMoves::FRig>();
	}
	Rigs.Add(TWeakObjectPtr<const USkeletalMesh>(SkelMesh), Made);
	UE_LOG(LogTemp, Log, TEXT("Sunset City: the moves fit %s (%d bones, legs %.0f cm)."), *SkelMesh->GetName(), Num, Made->LegLength);
	return Made;
}

// ------------------------------------------------------------------------------------------------------------------------ in a conversation

float FSunsetActingPose::Weight() const
{
	if (!Now.IsValid()) return 0.f;
	const float In = FMath::SmoothStep(0.f, 0.3f, Time), Out = FMath::SmoothStep(0.f, 0.45f, (float(Now->Length()) - Time) / FMath::Max(0.1f, Rate));
	return FMath::Min(In, Out);
}

void FSunsetActingPose::Update(FSunsetActing& From, const AActor* Who, float Dt)
{
	// a gesture: eased in over the one before
	if (From.PendingGesture.IsValid())
	{
		if (Now.IsValid()) { Before = Now; BeforeTime = Time; BeforeRate = Rate; BeforeWeight = Weight(); }
		Now = From.PendingGesture;
		Rate = FMath::Clamp(From.PendingRate, 0.4f, 2.5f);
		From.PendingGesture.Reset();
		Time = 0.f;
	}
	else if (Now.IsValid())
	{
		Time += Dt * Rate;
		if (Time >= float(Now->Length())) Now.Reset();
	}
	if (Before.IsValid())
	{
		BeforeTime = FMath::Min(BeforeTime + Dt * BeforeRate, float(Before->Length()));
		BeforeWeight -= Dt / 0.3f;
		if (BeforeWeight <= 0.f) Before.Reset();
	}

	// looking at someone: no further round than a head goes, and not at someone behind them
	bool bLook = false;
	if (From.bLooks && Who)
	{
		const FVector To = Who->GetActorRotation().UnrotateVector(From.LooksAt - (Who->GetActorLocation() + FVector(0, 0, From.EyeUp)));
		const float Aside = float(FMath::Atan2(To.Y, To.X)), Up = float(FMath::Atan2(To.Z, To.Size2D()));
		bLook = FMath::Abs(Aside) < 1.75f && To.Size2D() > 25.0;
		if (bLook)
		{
			LookYaw = FMath::FInterpTo(LookYaw, FMath::Clamp(Aside, -1.15f, 1.15f), Dt, LookAlpha > 0.05f ? 5.f : 1000.f);
			LookPitch = FMath::FInterpTo(LookPitch, FMath::Clamp(Up, -0.6f, 0.5f), Dt, LookAlpha > 0.05f ? 5.f : 1000.f);
		}
	}
	LookAlpha = FMath::FInterpTo(LookAlpha, bLook ? 1.f : 0.f, Dt, 3.5f);

	// the head goes with the words, a little even when they only listen (no one holds it still), and nods and shakes when told to
	Clock += Dt;
	Speak = FMath::FInterpTo(Speak, From.Speaking, Dt, 6.f);
	const float Live = 0.22f + 0.78f * Speak;
	AddPitch = Live * 0.085f * FMath::PerlinNoise1D(Clock * (0.6f + 1.4f * Speak));
	AddYaw = Live * 0.11f * FMath::PerlinNoise1D(Clock * (0.45f + 0.8f * Speak) + 31.7f);
	AddRoll = Live * 0.09f * FMath::PerlinNoise1D(Clock * (0.35f + 0.6f * Speak) + 77.1f);
	if (From.PendingNod > 0.f) { NodTime = 0.f; NodPower = From.PendingNod; From.PendingNod = 0.f; }
	if (From.PendingShake > 0.f) { ShakeTime = 0.f; ShakePower = From.PendingShake; From.PendingShake = 0.f; }
	if (NodTime >= 0.f)
	{
		NodTime += Dt;
		const float X = NodTime / 0.95f, S = FMath::Sin(2.f * PI * FMath::Min(X, 1.f));
		AddPitch -= 0.19f * NodPower * S * S * (1.f - 0.5f * X);
		if (X >= 1.f) NodTime = -1.f;
	}
	if (ShakeTime >= 0.f)
	{
		ShakeTime += Dt;
		const float X = ShakeTime / 1.15f;
		AddYaw += 0.24f * ShakePower * FMath::Sin(4.f * PI * FMath::Min(X, 1.f)) * (1.f - 0.6f * X);
		if (X >= 1.f) ShakeTime = -1.f;
	}
}

void FSunsetActingPose::TurnHead(const SunsetMoves::FRig& Rig, SunsetMoves::FPose& Posed, std::vector<SunsetMoves::FXf>& Base) const
{
	if (LookAlpha <= 0.004f || Rig.Neck.empty()) return;
	Posed.From(Rig, Base);
	const SunsetMoves::FRot Aim = SunsetMoves::AxisAngle(Rig.Up, double(LookYaw + AddYaw)) * SunsetMoves::AxisAngle(Rig.Right, -double(LookPitch + AddPitch));
	const SunsetMoves::FVec Tip = SunsetMoves::Turn(SunsetMoves::AxisAngle(Rig.Fwd, double(AddRoll)), Rig.Up);
	const SunsetMoves::FRot Q = SunsetMoves::ToWanted(Rig, Posed, SunsetMoves::Head, SunsetMoves::Turn(Aim, Rig.Fwd), SunsetMoves::Turn(Aim, Tip));
	const double Each = double(FMath::SmoothStep(0.f, 1.f, LookAlpha)) * 0.9 / double(Rig.Neck.size());
	for (int B : Rig.Neck) Posed.TurnBone(Rig, B, SunsetMoves::Part(Q, Each));
	Base = Posed.Local;
}

// ------------------------------------------------------------------------------------------------------------------------ the game thread

void USunsetBodyAnim::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	// the pose the character has now (from the animation this one takes over from): blended away over the first moments
	if (const USkeletalMeshComponent* Mesh = GetSkelMeshComponent()) TakeOver = Mesh->GetComponentSpaceTransforms();
}

void USunsetBodyAnim::PlayMove(const TSharedPtr<const SunsetMoves::FMove>& NewMove, float Speed, bool bUnder)
{
	PendingMove = NewMove;
	bPendingUnder = bUnder;
	bUnderHold = bUnder && NewMove.IsValid();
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
			bFadingUnder = bPlayingUnder;
		}
		PlayingMove = A->PendingMove;
		bPlayingUnder = A->bPendingUnder;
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
	A->bUnderHold = PlayingMove.IsValid() && bPlayingUnder;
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

	// running flat out, or on the move with a gun aimed: round its cycle as far as the body has gone over the stride (never slower than such
	// legs go)
	if (A->Sprint.IsValid() && A->Sprint != SprintMove)
	{
		if (SprintMove.IsValid() && SprintAlpha > 0.f) { OldSprint = SprintMove; OldSprintShare = 1.f; }
		SprintMove = A->Sprint;
	}
	if (OldSprint.IsValid())
	{
		OldSprintShare -= DeltaSeconds / 0.25f;
		if (OldSprintShare <= 0.f || SprintAlpha <= 0.f) { OldSprint.Reset(); OldSprintShare = 0.f; }
	}
	// (which way the legs go: forward, or to a side by up to 70 degrees, or back, the cycle played backwards with the legs turned the other way)
	float Way = A->GoingWay;
	const bool bBackwards = FMath::Abs(Way) > 1.92f;
	if (bBackwards) Way -= FMath::Sign(Way) * PI;
	LegsYaw = FMath::FInterpTo(LegsYaw, FMath::Clamp(Way, -1.22f, 1.22f), FMath::Min(DeltaSeconds, 0.1f), 8.f);
	const bool bRun = A->bSprinting && SprintMove.IsValid() && SprintMove->Stride > 0.0 && BodyRig.IsValid();
	if (bRun && SprintAlpha <= 0.f) SprintPhase = 0.f;
	SprintAlpha = FMath::FInterpConstantTo(SprintAlpha, bRun ? 1.f : 0.f, DeltaSeconds, 4.f);
	if (SprintAlpha > 0.f && SprintMove.IsValid() && BodyRig.IsValid())
	{
		const float Around = FMath::Max(1.f, float(SprintMove->Stride * BodyRig->LegLength));
		const float Rate = FMath::Clamp(A->GroundSpeed / Around, A->SlowestRound, A->FastestRound);
		SprintPhase = FMath::Fmod(SprintPhase + (bBackwards ? -1.f : 1.f) * FMath::Min(DeltaSeconds, 0.1f) * Rate + 1.f, 1.f);
	}
	A->bSprintShown = SprintAlpha > 0.f;

	// the kick of a shot: at once, gone in a moment
	Kick = FMath::Min(1.5f, FMath::Max(0.f, Kick - DeltaSeconds * 6.f) + A->PendingRecoil);
	A->PendingRecoil = 0.f;

	// in a conversation
	Acting.Update(*A, A->GetOwningActor(), FMath::Min(DeltaSeconds, 0.1f));
	A->bActing = Acting.IsBusy();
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

		// a move, turned where the camera looks as far as the move says (a shot, a throw)
		const auto TurnedBy = [&](const SunsetMoves::FMove& M)
		{
			SunsetMoves::FHow How;
			How.Pitch = double(Pitch) * M.Aim;
			How.Yaw = double(Yaw) * M.Aim;
			return How;
		};

		// running flat out, or on the move with a gun aimed, over City Sample's own legs (a weapon's hold goes on over it)
		if (SprintMove.IsValid() && SprintAlpha > 0.f)
		{
			SunsetMoves::FHow Going;
			Going.LegsYaw = double(LegsYaw);
			SunsetMoves::FFrame Round = SunsetMoves::SampleRound(*SprintMove, double(SprintPhase));
			if (OldSprint.IsValid()) Round = SunsetMoves::Mix(Round, SunsetMoves::SampleRound(*OldSprint, double(SprintPhase)), double(OldSprintShare));
			Layer(Round, SunsetMoves::EMode::Full, Going, FMath::SmoothStep(0.f, 1.f, SprintAlpha));
		}

		// a jump, under the weapon's hold
		if (FadingMove.IsValid() && bFadingUnder) Layer(SunsetMoves::Sample(*FadingMove, double(OldTime)), FadingMove->Mode, TurnedBy(*FadingMove), OldWeight);
		if (PlayingMove.IsValid() && bPlayingUnder) Layer(SunsetMoves::Sample(*PlayingMove, double(MoveTime)), PlayingMove->Mode, TurnedBy(*PlayingMove), MoveWeight());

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
		const float MoveBusy = FMath::Max(HasArms(PlayingMove) && !bPlayingUnder ? MoveWeight() : 0.f, HasArms(FadingMove) && !bFadingUnder ? OldWeight : 0.f);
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

		// a punch, a kick, the knife, a reload, a throw, a flinch, a roll
		if (FadingMove.IsValid() && !bFadingUnder) Layer(SunsetMoves::Sample(*FadingMove, double(OldTime)), FadingMove->Mode, TurnedBy(*FadingMove), OldWeight);
		if (PlayingMove.IsValid() && !bPlayingUnder) Layer(SunsetMoves::Sample(*PlayingMove, double(MoveTime)), PlayingMove->Mode, TurnedBy(*PlayingMove), MoveWeight());

		// in a conversation: the gestures, and the head turned to who you talk with
		if (Acting.Before.IsValid()) Layer(SunsetMoves::Sample(*Acting.Before, double(Acting.BeforeTime)), Acting.Before->Mode, SunsetMoves::FHow(), Acting.BeforeWeight);
		if (Acting.Now.IsValid()) Layer(SunsetMoves::Sample(*Acting.Now, double(Acting.Time)), Acting.Now->Mode, SunsetMoves::FHow(), Acting.Weight());
		Acting.TurnHead(R, Posed, Base);
	}

	for (FCompactPoseBoneIndex I : OutPose.ForEachBoneIndex())
	{
		const int32 B = Bones.MakeMeshPoseIndex(I).GetInt();
		if (B >= 0 && B < Num) OutPose[I] = SunsetBody::ToUe(Base[size_t(B)]);
	}
	return true;
}

// ------------------------------------------------------------------------------------------------------------------------ people the game puts out

void FSunsetPersonProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	USunsetPersonAnim* A = CastChecked<USunsetPersonAnim>(InAnimInstance);
	BodyRig = A->Rig;
	Moves = A->Moves;
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);

	// how fast, and which way, from where the body faces: forward, or to a side (the legs turned that way, up to 70 degrees), or back (the
	// cycle played backwards, the legs turned as far the other way)
	FVector Vel = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	if (const AActor* Mover = A->GetOwningActor())
	{
		Vel = Mover->GetVelocity();
		Facing = Mover->GetActorRotation();
	}
	const FVector Rel = Facing.UnrotateVector(FVector(Vel.X, Vel.Y, 0.0));
	const float Ground = float(Rel.Size2D());
	Speed = FMath::FInterpTo(Speed, Ground, Dt, 10.f);
	float Way = Ground > 20.f ? float(FMath::Atan2(Rel.Y, Rel.X)) : 0.f;
	const bool bBack = FMath::Abs(Way) > 1.92f;
	if (bBack) Way -= FMath::Sign(Way) * PI;
	LegsYaw = FMath::FInterpTo(LegsYaw, FMath::Clamp(Way, -1.22f, 1.22f), Dt, 6.f);
	WalkShare = FMath::SmoothStep(15.f, 80.f, Speed);
	RunShare = FMath::SmoothStep(190.f, 300.f, Speed);
	SprintShare = Moves.Sprint.IsValid() && !bBack ? FMath::SmoothStep(400.f, 620.f, Speed) : 0.f;

	// round the cycles: the walk, the run and the sprint together (each starts as the right foot comes down), as far as the body has gone over the stride
	if (BodyRig.IsValid())
	{
		const double Leg = BodyRig->LegLength;
		const double WalkStride = Moves.Walk.IsValid() ? Moves.Walk->Stride : 0.0, RunStride = Moves.Run.IsValid() ? Moves.Run->Stride : 0.0;
		double Stride = FMath::Lerp(WalkStride > 0.0 ? WalkStride : RunStride, RunStride > 0.0 ? RunStride : WalkStride, double(RunShare)) * Leg;
		if (SprintShare > 0.f && Moves.Sprint->Stride > 0.0) Stride = FMath::Lerp(Stride, Moves.Sprint->Stride * Leg, double(SprintShare));
		if (Stride > 1.0) Phase = FMath::Fmod(Phase + (bBack ? -1.f : 1.f) * Dt * Speed / float(Stride) + 1.f, 1.f);
	}
	if (A->StartAt >= 0.f) { IdlePhase = FMath::Frac(A->StartAt); A->StartAt = -1.f; }
	if (Moves.Idle.IsValid() && Moves.Idle->Length() > 0.0) IdlePhase = FMath::Fmod(IdlePhase + Dt / float(Moves.Idle->Length()), 1.f);
	if (Moves.Raise.IsValid() && Moves.Raise->Length() > 0.0) RaisePhase = FMath::Fmod(RaisePhase + Dt / float(Moves.Raise->Length()), 1.f);

	// a pistol held ready, aimed, or the hands up
	HoldAlpha = FMath::FInterpConstantTo(HoldAlpha, (A->bArmed && Moves.Hold.IsValid() && !A->bHandsUp) ? 1.f : 0.f, Dt, 4.f);
	AimAlpha = FMath::FInterpConstantTo(AimAlpha, A->bAiming ? 1.f : 0.f, Dt, 6.f);
	RaiseAlpha = FMath::FInterpConstantTo(RaiseAlpha, (A->bHandsUp && Moves.Raise.IsValid()) ? 1.f : 0.f, Dt, 4.f);
	Pitch = A->AimPitch;
	Yaw = A->AimYaw;
	Kick = FMath::Min(1.5f, FMath::Max(0.f, Kick - Dt * 6.f) + A->PendingKick);
	A->PendingKick = 0.f;

	// who they look at, what they do as they talk
	Acting.Update(*A, A->GetOwningActor(), Dt);

	// a move played once (a flinch)
	if (A->PendingOnce.IsValid())
	{
		Once = A->PendingOnce;
		A->PendingOnce.Reset();
		OnceTime = 0.f;
	}
	else if (Once.IsValid())
	{
		OnceTime += Dt;
		if (OnceTime >= float(Once->Length())) Once.Reset();
	}
}

bool FSunsetPersonProxy::Evaluate(FPoseContext& Output)
{
	FCompactPose& OutPose = Output.Pose;
	const FBoneContainer& Bones = OutPose.GetBoneContainer();
	const FReferenceSkeleton& RefSkel = Bones.GetReferenceSkeleton();
	const int32 Num = RefSkel.GetNum();
	if (!BodyRig.IsValid() || BodyRig->Num() != Num)
	{
		Output.ResetToRefPose();
		return true;
	}
	const SunsetMoves::FRig& R = *BodyRig;
	std::vector<SunsetMoves::FXf> Base = R.RefLocal;
	SunsetMoves::FPose Posed;
	std::vector<char> Mask;
	auto Layer = [&](const SunsetMoves::FFrame& Frame, SunsetMoves::EMode LayerMode, const SunsetMoves::FHow& LayerHow, float Weight)
	{
		if (Weight <= 0.001f) return;
		Posed.From(R, Base);
		SunsetMoves::Apply(R, Posed, Frame, LayerMode, LayerHow);
		SunsetMoves::Changes(R, LayerMode, Mask, LayerHow);
		SunsetMoves::Blend(Base, Posed.Local, double(FMath::Min(Weight, 1.f)), Mask);
	};

	// standing, then walking, then running over it, as fast as they go (the legs turned the way they go)
	SunsetMoves::FHow Going;
	Going.LegsYaw = double(LegsYaw);
	if (Moves.Idle.IsValid()) Layer(SunsetMoves::SampleRound(*Moves.Idle, double(IdlePhase)), SunsetMoves::EMode::Full, SunsetMoves::FHow(), 1.f);
	if (Moves.Walk.IsValid()) Layer(SunsetMoves::SampleRound(*Moves.Walk, double(Phase)), SunsetMoves::EMode::Full, Going, Moves.Idle.IsValid() ? WalkShare : 1.f);
	if (Moves.Run.IsValid()) Layer(SunsetMoves::SampleRound(*Moves.Run, double(Phase)), SunsetMoves::EMode::Full, Going, RunShare);
	if (Moves.Sprint.IsValid()) Layer(SunsetMoves::SampleRound(*Moves.Sprint, double(Phase)), SunsetMoves::EMode::Full, Going, SprintShare);

	// hands up
	if (Moves.Raise.IsValid()) Layer(SunsetMoves::SampleRound(*Moves.Raise, double(RaisePhase)), Moves.Raise->Mode, SunsetMoves::FHow(), RaiseAlpha);

	// a gesture, and over it the head turned to who they look at
	if (Acting.Before.IsValid()) Layer(SunsetMoves::Sample(*Acting.Before, double(Acting.BeforeTime)), Acting.Before->Mode, SunsetMoves::FHow(), Acting.BeforeWeight * (1.f - RaiseAlpha));
	if (Acting.Now.IsValid()) Layer(SunsetMoves::Sample(*Acting.Now, double(Acting.Time)), Acting.Now->Mode, SunsetMoves::FHow(), Acting.Weight() * (1.f - RaiseAlpha));
	Acting.TurnHead(R, Posed, Base);

	// the pistol: low and ready in the right hand, or aimed where they look with both
	if (Moves.Hold.IsValid() && HoldAlpha > 0.001f && !Moves.Hold->Frames.empty())
	{
		const SunsetMoves::FMove& H = *Moves.Hold;
		const SunsetMoves::FFrame& AimedFrame = H.Frames.front();
		const SunsetMoves::FFrame& ReadyFrame = H.Frames.size() > 1 ? H.Frames[1] : H.Frames.front();
		SunsetMoves::FHow ReadyHow;
		ReadyHow.bOnlyRightArm = H.Ready != SunsetMoves::EReady::Arms;
		ReadyHow.bArmsOnly = H.Ready == SunsetMoves::EReady::Arms;
		if (H.Ready == SunsetMoves::EReady::Turned) ReadyHow.Pitch = -0.85;
		if (H.Ready != SunsetMoves::EReady::None)
			Layer(H.Ready == SunsetMoves::EReady::Turned ? AimedFrame : ReadyFrame, SunsetMoves::EMode::Hold, ReadyHow, HoldAlpha * (1.f - AimAlpha));
		SunsetMoves::FHow AimHow;
		AimHow.Pitch = double(Pitch) * H.Aim;
		AimHow.Yaw = double(Yaw) * H.Aim;
		Layer(AimedFrame, SunsetMoves::EMode::Hold, AimHow, HoldAlpha * AimAlpha);

		// the kick of a shot
		if (Kick > 0.01f)
		{
			Posed.From(R, Base);
			const SunsetMoves::FVec Across = SunsetMoves::Turn(SunsetMoves::AxisAngle(R.Up, double(Yaw * AimAlpha)), R.Right);
			const double K = double(Kick);
			Posed.TurnBone(R, R.Spine.back(), SunsetMoves::AxisAngle(Across, -0.03 * K));
			Posed.TurnBone(R, R.Bone[SunsetMoves::UpperArmR], SunsetMoves::AxisAngle(Across, -0.09 * K));
			Posed.TurnBone(R, R.Bone[SunsetMoves::HandR], SunsetMoves::AxisAngle(Across, -0.32 * K));
			Base = Posed.Local;
		}

		// the left hand on the gun (while aimed, or all the time if both hands hold it)
		const float Both = HoldAlpha * (H.Ready == SunsetMoves::EReady::Arms ? 1.f : AimAlpha);
		if (H.bLeftHand && Both > 0.001f)
		{
			Posed.From(R, Base);
			if (SunsetMoves::ReachLeftHand(R, Posed, H.LeftSpot, H.LeftKnuckles, H.LeftSide))
			{
				Mask.assign(size_t(Num), 0);
				SunsetMoves::MarkFrom(R, R.Bone[SunsetMoves::UpperArmL], Mask);
				SunsetMoves::Blend(Base, Posed.Local, double(FMath::Min(Both, 1.f)), Mask);
			}
		}
	}

	// a flinch
	if (Once.IsValid())
	{
		const float In = FMath::Clamp(OnceTime / 0.06f, 0.f, 1.f), Out = FMath::Clamp((float(Once->Length()) - OnceTime) / 0.2f, 0.f, 1.f);
		Layer(SunsetMoves::Sample(*Once, double(OnceTime)), Once->Mode, SunsetMoves::FHow(), FMath::Min(In, Out));
	}

	for (FCompactPoseBoneIndex I : OutPose.ForEachBoneIndex())
	{
		const int32 B = Bones.MakeMeshPoseIndex(I).GetInt();
		if (B >= 0 && B < Num) OutPose[I] = SunsetBody::ToUe(Base[size_t(B)]);
	}
	return true;
}
