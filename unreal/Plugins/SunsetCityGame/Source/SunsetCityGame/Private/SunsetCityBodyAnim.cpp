#include "SunsetCityBodyAnim.h"

#include "Animation/AnimSequenceBase.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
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

TSharedPtr<const FSunsetWay> FSunsetMoveBook::WayOf(const FString& Who, const TArray<FString>& With)
{
	const FString Key = Who + TEXT("+") + FString::Join(With, TEXT("+"));
	if (const TSharedPtr<const FSunsetWay>* Had = Ways.Find(Key)) return *Had;
	TSharedPtr<FSunsetWay> Made = MakeShared<FSunsetWay>();
	Made->Name = Who;
	TArray<FString> From;
	for (const TCHAR* What : { TEXT("Stand"), TEXT("Walk"), TEXT("Run"), TEXT("Sprint"), TEXT("Shift") }) From.Add(Who + What);
	From.Append(With);
	std::vector<const SunsetMoves::FMove*> Bare;
	for (const FString& Begins : From)
	{
		int32 Cut = INDEX_NONE;
		const TArray<TSharedPtr<const SunsetMoves::FMove>>* List = Groups.Find(Begins.FindChar(TEXT('_'), Cut) ? Begins.Left(Cut) : Begins);
		if (!List) continue;
		for (const TSharedPtr<const SunsetMoves::FMove>& Each : *List)
		{
			if (Cut != INDEX_NONE && !FString(UTF8_TO_TCHAR(Each->Name.c_str())).StartsWith(Begins)) continue;
			TSharedPtr<const SunsetMoves::FMove> Take = Each;
			if (Each->Root.empty())
			{
				// (a way of standing that does not say so: on the spot)
				if (!Each->bLoop || Each->Stride > 0.0) continue;
				TSharedPtr<SunsetMoves::FMove> Stands = MakeShared<SunsetMoves::FMove>(*Each);
				Stands->Root.assign(Stands->Frames.size() * 3, 0.0);
				Take = Stands;
			}
			Made->Moves.Add(Take);
			Bare.push_back(Take.Get());
		}
	}
	const std::string Name = TCHAR_TO_UTF8(*Who);
	// (nobody stands about in none of the recordings: the one way of standing that everybody has)
	if (Made->Moves.Num() > 0 && !Made->Moves.ContainsByPredicate([](const TSharedPtr<const SunsetMoves::FMove>& M) { return M->bLoop && M->Root.back() == 0.0 && M->Root[M->Root.size() - 3] < 0.1; }))
		if (const TSharedPtr<const SunsetMoves::FMove> Any = Find(TEXT("Idle_Stand")); Any.IsValid())
		{
			TSharedPtr<SunsetMoves::FMove> Stands = MakeShared<SunsetMoves::FMove>(*Any);
			Stands->Root.assign(Stands->Frames.size() * 3, 0.0);
			Stands->Stride = 0.0;
			Made->Moves.Add(Stands);
			Bare.push_back(Stands.Get());
		}
	if (Made->Steps.Build(Bare, Who == TEXT("Ace") ? std::string() : Name))
	{
		Made->Walk = Made->Steps.PaceOf(Name + "Walk");
		Made->Run = Made->Steps.PaceOf(Name + "Run_L");
		if (Made->Run <= 0.0) Made->Run = Made->Steps.PaceOf(Name + "Run");
		Made->Sprint = Made->Steps.PaceOf(Name + "Sprint_L");
		for (size_t K = 0; K < Made->Steps.Clips.size(); ++K)
		{
			const SunsetGait::FClip& C = Made->Steps.Clips[K];
			if (C.bAsked || (C.Move->bLoop && Made->Steps.SpeedAt(int(K), 0.5) < 0.1)) Made->Asides.Add(int32(K));
		}
	}
	if (Made->Walk <= 0.0) Made.Reset();
	else UE_LOG(LogTemp, Log, TEXT("Sunset City: %s has %d recordings of their own (%d moments; walks at %.2f, runs at %.2f, flat out %.2f leg lengths a second)."),
		*Who, Made->Moves.Num(), Made->Steps.Num(), Made->Walk, Made->Run, Made->Sprint);
	Ways.Add(Key, Made);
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
	if ((From.bLooks || From.bGlances) && Who)
	{
		const FVector To = Who->GetActorRotation().UnrotateVector(From.LooksAt - (Who->GetActorLocation() + FVector(0, 0, From.EyeUp)));
		const float Aside = float(FMath::Atan2(To.Y, To.X)), Up = float(FMath::Atan2(To.Z, To.Size2D()));
		bLook = FMath::Abs(Aside) < (From.bLooks ? 1.75f : 1.35f) && To.Size2D() > 25.0;
		if (bLook)
		{
			LookYaw = FMath::FInterpTo(LookYaw, FMath::Clamp(Aside, -1.15f, 1.15f), Dt, LookAlpha > 0.05f ? 5.f : 1000.f);
			LookPitch = FMath::FInterpTo(LookPitch, FMath::Clamp(Up, -0.6f, 0.5f), Dt, LookAlpha > 0.05f ? 5.f : 1000.f);
		}
	}
	LookAlpha = FMath::FInterpTo(LookAlpha, bLook ? 1.f : 0.f, Dt, 3.5f);
	LookShare = FMath::FInterpTo(LookShare, From.bLooks || !bLook ? 1.f : 0.5f, Dt, 3.f);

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
	const double Each = double(FMath::SmoothStep(0.f, 1.f, LookAlpha) * LookShare) * 0.9 / double(Rig.Neck.size());
	for (int B : Rig.Neck) Posed.TurnBone(Rig, B, SunsetMoves::Part(Q, Each));
	Base = Posed.Local;
}

// ------------------------------------------------------------------------------------------------------------------------ the game thread

// ------------------------------------------------------------------------------------------------------------------------ the whole body

void FSunsetWhole::Do(const TSharedPtr<const SunsetMoves::FMove>& Move, float InOver, float InAt, float Rate, bool bStay, float Back, bool bWithArms)
{
	if (!Move.IsValid() || Move->Frames.empty()) return;
	Doing = Move;
	DoingAt = FMath::Clamp(InAt, 0.f, float(Move->Length()));
	DoingRate = FMath::Clamp(Rate, 0.05f, 4.f);
	DoingOver = InOver;
	DoingBack = Back;
	bDoingStays = bStay;
	bDoingArms = bWithArms;
	++Asked;
}

void FSunsetWhole::Undo(float InOver)
{
	if (!Doing.IsValid()) return;
	Doing.Reset();
	DoingAt = 0.f;
	DoingOver = InOver;
	++Asked;
}

bool FSunsetWhole::Does(const TCHAR* Group) const
{
	if (!Doing.IsValid()) return false;
	const FString Name = UTF8_TO_TCHAR(Doing->Name.c_str());
	return Name.StartsWith(Group) && Name.Mid(FCString::Strlen(Group)).StartsWith(TEXT("_"));
}

FVector FSunsetWhole::StepOn(float Dt, float Yaw, double Leg)
{
	if (!Doing.IsValid() || Dt <= 0.f) return FVector::ZeroVector;
	const float Long = float(Doing->Length()), Was = DoingAt;
	DoingAt += Dt * DoingRate;
	if (Doing->bLoop)
	{
		if (Long > 0.f) DoingAt = FMath::Fmod(DoingAt, Long);
		return FVector::ZeroVector;
	}
	const SunsetMoves::FVec Gone = SunsetMoves::PathAt(*Doing, double(FMath::Min(DoingAt, Long))) - SunsetMoves::PathAt(*Doing, double(FMath::Min(Was, Long)));
	if (DoingAt >= Long)
	{
		DoingAt = Long;
		if (!bDoingStays) Undo(DoingBack);
	}
	return FRotator(0.0, double(Yaw), 0.0).RotateVector(FVector(Gone.X * Leg, Gone.Y * Leg, 0.0));
}

void FSunsetWholePose::Update(FSunsetWhole& Of, float Dt)
{
	Since += Dt;
	if (Of.Asked != Seen)
	{
		Seen = Of.Asked;
		bChanged = true;
		Over = Of.DoingOver;
		From = MoveTemp(Of.ComeFrom);
		Of.ComeFrom.Reset();
	}
	Now = Of.Doing;
	At = Of.DoingAt;
	bArms = Of.bDoingArms;
	Arms = FMath::FInterpConstantTo(Arms, Now.IsValid() && bArms ? 1.f : 0.f, Dt, Now.IsValid() ? 7.f : 4.f);
}

void FSunsetWholePose::Put(const SunsetMoves::FRig& Rig, const FReferenceSkeleton& RefSkel, SunsetMoves::FPose& Posed, std::vector<SunsetMoves::FXf>& Base)
{
	if (Now.IsValid())
	{
		const double Long = Now->Length();
		const SunsetMoves::FFrame F = Now->bLoop && Long > 0.0 ? SunsetMoves::SampleRound(*Now, double(At) / Long) : SunsetMoves::Sample(*Now, double(At));
		Posed.From(Rig, Base);
		SunsetMoves::Apply(Rig, Posed, F, SunsetMoves::EMode::Full);
		Base = Posed.Local;
	}
	if (bChanged)
	{
		if (From.Num() == RefSkel.GetNum()) SunsetBody::Locals(RefSkel, From, Ease.Last);
		From.Reset();
		Ease.Begin(Rig, Base, double(Over));
		bChanged = false;
	}
	Ease.Go(Rig, Base, double(Since));
	Since = 0.f;
}

// ------------------------------------------------------------------------------------------------------------------------ the player

void USunsetBodyAnim::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	// the pose the character has now (from the animation this one takes over from): blended away over the first moments
	if (const USkeletalMeshComponent* Mesh = GetSkelMeshComponent()) TakeOver = Mesh->GetComponentSpaceTransforms();
}

void USunsetBodyAnim::PlayMove(const TSharedPtr<const SunsetMoves::FMove>& NewMove, float Speed, bool bUnder)
{
	// a shot, a flinch: over whatever else goes on
	if (NewMove.IsValid() && (NewMove->Mode == SunsetMoves::EMode::Added || NewMove->Mode == SunsetMoves::EMode::Torso))
	{
		PendingJolt = NewMove;
		PendingJoltSpeed = FMath::Clamp(Speed, 0.25f, 4.f);
		bJolting = true;
		return;
	}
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

// City Sample's own one-offs (getting into a car, out of one) go on over all this, in the slot they are made for.
static const FName SunsetOneOffs(TEXT("DefaultSlot"));

void FSunsetBodyProxy::Initialize(UAnimInstance* InAnimInstance)
{
	FAnimInstanceProxy::Initialize(InAnimInstance);
	bSlot = false;
}

void FSunsetBodyProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	USunsetBodyAnim* A = CastChecked<USunsetBodyAnim>(InAnimInstance);
	if (!bSlot) { bSlot = true; RegisterSlotNodeWithAnimInstance(SunsetOneOffs); }
	A->bOneOff = A->IsAnyMontagePlaying();
	{
		// (said each frame how much of it shows: it moves the character by as much)
		float Shows = 0.f, Rest = 1.f, Whole1 = 0.f;
		GetSlotWeight(SunsetOneOffs, Shows, Rest, Whole1);
		UpdateSlotNodeWeight(SunsetOneOffs, A->bOneOff ? FMath::Max(Shows, 0.001f) : Shows, 1.f);
	}
	BodyRig = A->Rig;
	Driven.Reset();
	if (const USkeletalMeshComponent* D = A->Driver.Get()) Driven = D->GetComponentSpaceTransforms();
	Steps.Update(A->Driver.IsValid() ? TSharedPtr<const FSunsetWay>() : A->Way, BodyRig, A->GetSkelMeshComponent(), FMath::Min(DeltaSeconds, 0.1f),
		A->Does() || A->bWholeBody || A->bSprinting || A->bOneOff);

	// the pose taken over from: held until the driver has a pose, then blended away
	if (A->TakeOver.Num() > 0)
	{
		TakeOverPose = MoveTemp(A->TakeOver);
		A->TakeOver.Reset();
		TakeOverAlpha = 1.f;
	}
	else if (Driven.Num() > 0 || Steps.IsOn())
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
	// the shots and the flinches over them (another of the same kind: the one before fades at once)
	for (int32 i = Jolts.Num() - 1; i >= 0; --i)
	{
		FSunsetJolt& J = Jolts[i];
		J.Time += DeltaSeconds * J.Speed;
		if (J.bGoing) J.Weight -= DeltaSeconds / 0.07f;
		if (J.Weight <= 0.f || J.Time >= float(J.Move->Length())) Jolts.RemoveAt(i);
	}
	if (A->PendingJolt.IsValid())
	{
		const bool bShot = A->PendingJolt->Name.compare(0, 4, "Fire") == 0;
		for (FSunsetJolt& J : Jolts) if ((J.Move->Name.compare(0, 4, "Fire") == 0) == bShot) J.bGoing = true;
		FSunsetJolt& New = Jolts.AddDefaulted_GetRef();
		New.Move = A->PendingJolt;
		New.Speed = A->PendingJoltSpeed;
		A->PendingJolt.Reset();
	}
	A->bJolting = Jolts.Num() > 0;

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
	Kit = A->Kit;
	SlidBack = A->SlidBack;
	SwayClock = FMath::Fmod(SwayClock + FMath::Min(DeltaSeconds, 0.1f), 1000.f);
	SwayPitch = 0.0085f * FMath::Sin(SwayClock * 1.71f) + 0.0040f * FMath::Sin(SwayClock * 1.07f + 1.f);
	SwayYaw = 0.0060f * FMath::Sin(SwayClock * 0.83f + 2.f) + 0.0030f * FMath::Sin(SwayClock * 1.93f);

	// running flat out, or on the move with a gun aimed: round its cycle as far as the body has gone over the stride (never slower than such
	// legs go)
	if (A->Sprint.IsValid() && A->Sprint != SprintMove)
	{
		if (SprintMove.IsValid() && SprintAlpha > 0.f) { OldSprint = SprintMove; OldMate = SprintMate; OldMateShare = MateShare; OldSprintShare = 1.f; }
		SprintMove = A->Sprint;
	}
	SprintMate = A->SprintMate;
	MateShare = A->MateShare;
	bBareArms = A->bBareArms;
	if (OldSprint.IsValid())
	{
		OldSprintShare -= DeltaSeconds / 0.25f;
		if (OldSprintShare <= 0.f || SprintAlpha <= 0.f) { OldSprint.Reset(); OldMate.Reset(); OldSprintShare = 0.f; }
	}
	// (which way the legs go: forward, or to a side by up to 70 degrees, or back, the cycle played backwards with the legs turned the other way)
	float Way = A->GoingWay;
	const bool bBackwards = FMath::Abs(Way) > 1.92f;
	if (bBackwards) Way -= FMath::Sign(Way) * PI;
	LegsYaw = FMath::FInterpTo(LegsYaw, FMath::Clamp(Way, -1.22f, 1.22f), FMath::Min(DeltaSeconds, 0.1f), 8.f);
	const bool bRun = A->bSprinting && SprintMove.IsValid() && (SprintMove->Stride > 0.0 || SprintMove->bLoop) && BodyRig.IsValid();
	if (bRun && SprintAlpha <= 0.f) SprintRound = 0.f;
	SprintAlpha = FMath::FInterpConstantTo(SprintAlpha, bRun ? 1.f : 0.f, DeltaSeconds, 4.f);
	if (SprintAlpha > 0.f && SprintMove.IsValid() && BodyRig.IsValid())
	{
		// (counted in times round, up to twelve: a cycle holds one, two, three or four of them)
		// (one that goes nowhere, standing or crouching, takes its own time)
		const auto Round = [&](const SunsetMoves::FMove& M) { return float(M.Stride * BodyRig->LegLength / double(FMath::Max(1, M.Rounds))); };
		const float Around = FMath::Lerp(Round(*SprintMove), SprintMate.IsValid() ? Round(*SprintMate) : 0.f, SprintMate.IsValid() ? MateShare : 0.f);
		const float Rate = SprintMove->Stride > 0.0 ? FMath::Clamp(A->GroundSpeed / FMath::Max(1.f, Around), A->SlowestRound, A->FastestRound)
			: 1.f / FMath::Max(0.2f, float(SprintMove->Length()));
		SprintRound = FMath::Fmod(SprintRound + (bBackwards ? -1.f : 1.f) * FMath::Min(DeltaSeconds, 0.1f) * Rate + 12.f, 12.f);
	}
	CycleArms = FMath::FInterpConstantTo(CycleArms, bRun && A->bCycleArms ? 1.f : 0.f, DeltaSeconds, 5.f);
	A->bSprintShown = SprintAlpha > 0.f;

	// the kick of a shot: at once, gone in a moment
	Kick = FMath::Min(1.5f, FMath::Max(0.f, Kick - DeltaSeconds * 6.f) + A->PendingRecoil);
	A->PendingRecoil = 0.f;

	// in a conversation
	Acting.Update(*A, A->GetOwningActor(), FMath::Min(DeltaSeconds, 0.1f));
	A->bActing = Acting.IsBusy();

	// a fall, getting up, a blow (a punch or a reload that was going on gives way to it)
	Whole.Update(*A, FMath::Min(DeltaSeconds, 0.1f));
	A->bWholeShown = Whole.IsBusy();
	if (Whole.bChanged && Whole.Now.IsValid() && Whole.bArms && PlayingMove.IsValid())
	{
		FadingMove = PlayingMove;
		OldTime = MoveTime;
		OldSpeed = MoveSpeed;
		OldWeight = MoveWeight();
		bFadingUnder = bPlayingUnder;
		PlayingMove.Reset();
		A->bMoving = A->bWholeBody = A->bUnderHold = false;
		A->MoveLeft = 0.f;
	}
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

	// his own steps; or City Sample's own pose, from the driver (blended from the pose taken over at first; that alone until the driver has one)
	std::vector<SunsetMoves::FXf> Base;
	const bool bStepsOn = Steps.IsOn() && BodyRig.IsValid() && BodyRig->Num() == Num;
	const bool bDriven = bStepsOn || Driven.Num() == Num;
	const bool bWas = TakeOverPose.Num() == Num && TakeOverAlpha > 0.f;
	if (!bDriven && !bWas)
	{
		Output.ResetToRefPose();
		return true;
	}
	if (bStepsOn)
	{
		Base = BodyRig->RefLocal;
		SunsetMoves::FPose Stepping;
		Steps.Put(*BodyRig, Stepping, Base);
	}
	else SunsetBody::Locals(RefSkel, bDriven ? Driven : TakeOverPose, Base);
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

		// one of the cycles, as many times round as the legs have gone
		const auto Cycle = [&](const SunsetMoves::FMove& M, const SunsetMoves::FMove* Mate, float Share)
		{
			const auto Now = [&](const SunsetMoves::FMove& Of)
			{
				const float Times = float(FMath::Max(1, Of.Rounds));
				return SunsetMoves::SampleRound(Of, double(FMath::Fmod(SprintRound, Times) / Times));
			};
			const SunsetMoves::FFrame F = Now(M);
			return Mate && Share > 0.001f ? SunsetMoves::Mix(F, Now(*Mate), double(FMath::Min(Share, 1.f))) : F;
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
			SunsetMoves::FFrame Round = Cycle(*SprintMove, SprintMate.Get(), MateShare);
			if (OldSprint.IsValid()) Round = SunsetMoves::Mix(Round, Cycle(*OldSprint, OldMate.Get(), OldMateShare), double(OldSprintShare));
			Posed.From(R, Base);
			SunsetMoves::Apply(R, Posed, Round, SunsetMoves::EMode::Full, Going);
			SunsetMoves::Changes(R, SunsetMoves::EMode::Full, Mask, Going);
			if (bBareArms)
			{
				std::vector<char> Arms(size_t(Num), 0);
				SunsetMoves::MarkFrom(R, R.Bone[SunsetMoves::UpperArmL], Arms);
				SunsetMoves::MarkFrom(R, R.Bone[SunsetMoves::UpperArmR], Arms);
				for (size_t b = 0; b < Mask.size(); ++b) if (Arms[b]) Mask[b] = 0;
			}
			SunsetMoves::Blend(Base, Posed.Local, double(FMath::SmoothStep(0.f, 1.f, SprintAlpha)), Mask);
		}

		// a fall, lying there, getting up, a blow with a step in it; and back from it
		Whole.Put(R, RefSkel, Posed, Base);
		const float Own = 1.f - FMath::SmoothStep(0.f, 1.f, Whole.Arms);          // (how much of the arms a weapon's hold still has)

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
			// (carried low as they walk or run: the cycle's own arms, which go with the legs)
			const float ReadyWeight = HoldShare * (1.f - AimAlpha) * (1.f - CycleArms * FMath::SmoothStep(0.f, 1.f, SprintAlpha));
			SunsetMoves::FHow ReadyHow;
			ReadyHow.Pitch = double(SwayPitch) * 0.7;
			ReadyHow.Yaw = double(SwayYaw) * 0.7;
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
			AimHow.Pitch = double(Pitch) * H.Aim + double(SwayPitch);
			AimHow.Yaw = double(Yaw) * H.Aim + double(SwayYaw);
			Layer(AimedFrame, SunsetMoves::EMode::Hold, AimHow, HoldShare * AimAlpha);
		};
		if (OldHold.IsValid()) HoldWeapon(*OldHold, OldHoldAlpha * Own);
		if (HoldMove.IsValid()) HoldWeapon(*HoldMove, HoldAlpha * Own);

		// the kick of a shot: the muzzle up, the arm and the chest a little with it (a third of it, where the shot has a move of its own)
		if (Kick > 0.01f)
		{
			Posed.From(R, Base);
			const SunsetMoves::FVec Side = SunsetMoves::Turn(SunsetMoves::AxisAngle(R.Up, double(Yaw * AimAlpha)), R.Right);
			bool bOwn = false;
			for (const FSunsetJolt& J : Jolts) bOwn |= J.Move->Name.compare(0, 4, "Fire") == 0;
			const double K = double(Kick) * (bOwn ? 0.35 : 1.0);
			Posed.TurnBone(R, R.Spine.back(), SunsetMoves::AxisAngle(Side, -0.03 * K));
			Posed.TurnBone(R, R.Bone[SunsetMoves::UpperArmR], SunsetMoves::AxisAngle(Side, -0.09 * K));
			Posed.TurnBone(R, R.Bone[SunsetMoves::HandR], SunsetMoves::AxisAngle(Side, -0.32 * K));
			Base = Posed.Local;
		}

		// a punch, a kick, the knife, a reload, a throw, a roll; and over whatever the body does, a shot or a flinch
		// (the end of a reload is done with the gun held as it is again: the move lets go of the body before the left hand is through)
		const auto Reloads = [](const TSharedPtr<const SunsetMoves::FMove>& M) { return M.IsValid() && M->Name.compare(0, 6, "Reload") == 0 && M->Length() > 0.0; };
		const float OldShown = OldWeight * (Kit && Reloads(FadingMove) ? float(SunsetGunParts::BodyShare(*Kit, double(OldTime) / FadingMove->Length())) : 1.f);
		const float Shown = MoveWeight() * (Kit && Reloads(PlayingMove) ? float(SunsetGunParts::BodyShare(*Kit, double(MoveTime) / PlayingMove->Length())) : 1.f);
		if (FadingMove.IsValid() && !bFadingUnder) Layer(SunsetMoves::Sample(*FadingMove, double(OldTime)), FadingMove->Mode, TurnedBy(*FadingMove), OldShown);
		if (PlayingMove.IsValid() && !bPlayingUnder) Layer(SunsetMoves::Sample(*PlayingMove, double(MoveTime)), PlayingMove->Mode, TurnedBy(*PlayingMove), Shown);
		for (const FSunsetJolt& J : Jolts)
		{
			Posed.From(R, Base);
			SunsetMoves::AddMove(R, Posed, *J.Move, double(J.Time), double(J.Now()), TurnedBy(*J.Move));
			Base = Posed.Local;
		}

		// the left hand on the gun, wherever the aim and the kick have put it: where the hold says, while aimed and (if both hands hold it then
		// too) while ready, but not while a move has the arms; and through a reload from one part of the gun to the next
		SunsetMoves::FLeft Hand;
		float HandWeight = 0.f;
		const auto Reach = [&](const SunsetMoves::FLeft& To, float Weight)
		{
			if (!To.bAny || Weight <= 0.001f) return;
			Hand = HandWeight > 0.f ? SunsetMoves::Mix(Hand, To, double(Weight / (HandWeight + Weight))) : To;
			HandWeight += Weight;
		};
		const auto Busy = [](const TSharedPtr<const SunsetMoves::FMove>& M, bool bUnder)
		{
			return M.IsValid() && !bUnder && M->Name.compare(0, 4, "Butt") != 0;
		};
		const float MoveBusy = FMath::Clamp(FMath::Max(Busy(PlayingMove, bPlayingUnder) ? Shown : 0.f, Busy(FadingMove, bFadingUnder) ? OldShown : 0.f), 0.f, 1.f);
		float Support = HoldMove.IsValid() ? HoldAlpha * Own * (HoldMove->Ready == SunsetMoves::EReady::Arms ? 1.f : AimAlpha) * (1.f - MoveBusy) : 0.f;
		if (HoldMove.IsValid())
		{
			SunsetMoves::FLeft On;
			double Sure = 0.0;
			float KeyWeight = 0.f;
			if (Kit && Reloads(PlayingMove) && SunsetGunParts::ReloadHand(*Kit, double(MoveTime) / PlayingMove->Length(), On, Sure)) KeyWeight = float(Sure) * MoveWeight();
			else if (Kit && Reloads(FadingMove) && SunsetGunParts::ReloadHand(*Kit, double(OldTime) / FadingMove->Length(), On, Sure)) KeyWeight = float(Sure) * OldWeight;
			Reach(On, KeyWeight);
			SunsetMoves::FLeft At = HoldMove->Left;
			At.Spot.X -= double(SlidBack);
			Support *= 1.f - KeyWeight;
			Reach(At, Support);
		}
		if (HandWeight > 0.001f)
		{
			Posed.From(R, Base);
			if (SunsetMoves::ReachLeftHand(R, Posed, Hand.Spot, Hand.Knuckles, Hand.Side, HoldMove.Get()))
			{
				Mask.assign(size_t(Num), 0);
				SunsetMoves::MarkArm(R, 0, Mask);
				SunsetMoves::Blend(Base, Posed.Local, double(FMath::Min(HandWeight, 1.f)), Mask);
			}
		}

		// the fingers: round the gun, the first one pulling the trigger with each shot; or as the move has them (a fist, a magazine in the hand)
		{
			Posed.From(R, Base);
			bool bClosed = false;
			const auto Fingers = [&](int Which, const SunsetMoves::FFingers& F, float Weight)
			{
				if (!F.bAny || Weight <= 0.001f) return;
				SunsetMoves::PoseFingers(R, Posed, Which, F, double(FMath::Min(Weight, 1.f)));
				bClosed = true;
			};
			const auto MoveFingers = [&](const TSharedPtr<const SunsetMoves::FMove>& M, float Time, float Weight, bool bUnder)
			{
				if (!M.IsValid() || bUnder || Weight <= 0.001f) return;
				const SunsetMoves::FFrame Now = SunsetMoves::Sample(*M, double(Time));
				Fingers(0, Now.Fingers[0].bAny ? Now.Fingers[0] : SunsetMoves::FingersFor(M->Name, 0), Weight);
				if (HoldAlpha < 0.5f || !HoldMove.IsValid()) Fingers(1, Now.Fingers[1].bAny ? Now.Fingers[1] : SunsetMoves::FingersFor(M->Name, 1), Weight);
			};
			if (HoldMove.IsValid() && HoldAlpha > 0.f)
			{
				SunsetMoves::FFingers Grip = HoldMove->Fingers[1].bAny ? HoldMove->Fingers[1] : SunsetMoves::FingersFor(HoldMove->Name, 1);
				if (Grip.bAny && Kick > 0.01f && Kit && Kit->Travel > 0.0)
				{
					Grip.Way[4] = SunsetMoves::Unit(Grip.Way[4] + SunsetMoves::Make(0.0, 0.0, 0.16 * double(Kick)));
					Grip.Way[5] = SunsetMoves::Unit(Grip.Way[5] + SunsetMoves::Make(-0.10 * double(Kick), 0.0, 0.24 * double(Kick)));
				}
				Fingers(1, Grip, HoldMove->Ready == SunsetMoves::EReady::None ? HoldAlpha * AimAlpha : HoldAlpha);
				Fingers(0, HoldMove->Fingers[0].bAny ? HoldMove->Fingers[0] : SunsetMoves::FingersFor(HoldMove->Name, 0), HoldMove->Left.bAny ? Support : HoldAlpha * Own * AimAlpha * (1.f - MoveBusy));
			}
			// (fists in a fight, the hands as they are in a fall)
			if (Whole.Now.IsValid() && Whole.Arms > 0.001f)
			{
				Fingers(0, SunsetMoves::FingersFor(Whole.Now->Name, 0), Whole.Arms);
				if (HoldAlpha < 0.5f || !HoldMove.IsValid()) Fingers(1, SunsetMoves::FingersFor(Whole.Now->Name, 1), Whole.Arms);
			}
			MoveFingers(FadingMove, OldTime, OldShown, bFadingUnder);
			MoveFingers(PlayingMove, MoveTime, Shown, bPlayingUnder);
			if (bClosed) Base = Posed.Local;
		}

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

	// one of City Sample's one-offs, over all of it
	float Shows = 0.f, Rest = 1.f, Whole1 = 0.f;
	GetSlotWeight(SunsetOneOffs, Shows, Rest, Whole1);
	if (Shows > 0.001f)
	{
		FPoseContext Under(Output);
		Under.Pose = Output.Pose;
		const FAnimationPoseData UnderData(Under);
		FAnimationPoseData OutData(Output);
		SlotEvaluatePose(SunsetOneOffs, UnderData, Rest, OutData, Shows, Whole1);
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
	// (with a pistol in hand they go as someone does who carries one)
	Steps.Update(Moves.Walks[0].IsValid() && Moves.Runs[0].IsValid() ? TSharedPtr<const FSunsetWay>() : A->Way, BodyRig, A->GetSkelMeshComponent(), Dt, A->Does());
	if (const ACharacter* Walker = Steps.IsOn() && !A->Does() ? Cast<ACharacter>(A->GetOwningActor()) : nullptr; Walker && Walker->GetCharacterMovement())
		SunsetSteps::Weigh(Walker->GetCharacterMovement(), *A->Way, BodyRig->LegLength, Walker->GetCharacterMovement()->MaxWalkSpeed);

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
	// (with a walk and a run for each way, the nearest of the four, kept until it is well past the corner between two)
	const bool bFour = Moves.Walks[0].IsValid() && Moves.Runs[0].IsValid();
	bool bBack = false;
	if (bFour)
	{
		if (Ground > 20.f && FMath::Abs(FMath::UnwindRadians(Way - HALF_PI * float(Quarter))) > 1.f)
		{
			OldQuarter = Quarter;
			OldQuarterShare = 1.f;
			Quarter = (FMath::RoundToInt(Way / HALF_PI) + 4) % 4;
		}
		Way = Ground > 20.f ? FMath::UnwindRadians(Way - HALF_PI * float(Quarter)) : 0.f;
		OldQuarterShare = FMath::Max(0.f, OldQuarterShare - Dt / 0.25f);
	}
	else
	{
		bBack = FMath::Abs(Way) > 1.92f;
		if (bBack) Way -= FMath::Sign(Way) * PI;
	}
	LegsYaw = FMath::FInterpTo(LegsYaw, FMath::Clamp(Way, -1.22f, 1.22f), Dt, 6.f);
	WalkShare = FMath::SmoothStep(15.f, 80.f, Speed);
	PlaceShare = FMath::FInterpConstantTo(PlaceShare, A->bAtPlace && Ground < 20.f && Moves.Idle.IsValid() ? 1.f : 0.f, Dt, 2.2f);
	RunShare = FMath::SmoothStep(190.f, 300.f, Speed);
	SprintShare = Moves.Sprint.IsValid() && !bBack && !bFour ? FMath::SmoothStep(400.f, 620.f, Speed) : 0.f;

	// round the cycles: the walk, the run and the sprint together (each starts as the right foot comes down), as far as the body has gone over the stride
	if (BodyRig.IsValid())
	{
		const double Leg = BodyRig->LegLength;
		const auto Per = [](const TSharedPtr<const SunsetMoves::FMove>& M) { return M.IsValid() ? M->Stride / double(FMath::Max(1, M->Rounds)) : 0.0; };
		const TSharedPtr<const SunsetMoves::FMove>& WalkNow = bFour ? Moves.Walks[Quarter] : Moves.Walk;
		const TSharedPtr<const SunsetMoves::FMove>& RunNow = bFour ? Moves.Runs[Quarter] : Moves.Run;
		const double WalkStride = Per(WalkNow), RunStride = Per(RunNow);
		if (bFour && WalkNow.IsValid() && RunNow.IsValid() && WalkNow->Length() > 0.0 && RunNow->Length() > 0.0)
		{
			// (a walk at its own speed, a run at its own, mixed between; slower than the walk, shorter steps)
			const float WalkSpeed = float(WalkNow->Stride / WalkNow->Length() * Leg), RunSpeed = float(RunNow->Stride / RunNow->Length() * Leg);
			WalkShare = FMath::Clamp(Speed / FMath::Max(60.f, WalkSpeed * 0.8f), 0.f, 1.f);
			RunShare = FMath::Clamp((Speed - WalkSpeed) / FMath::Max(30.f, RunSpeed - WalkSpeed), 0.f, 1.f);
		}
		double Stride = FMath::Lerp(WalkStride > 0.0 ? WalkStride : RunStride, RunStride > 0.0 ? RunStride : WalkStride, double(RunShare)) * Leg;
		if (bFour) Stride *= FMath::Max(0.35, double(WalkShare));
		if (SprintShare > 0.f && Moves.Sprint->Stride > 0.0) Stride = FMath::Lerp(Stride, Per(Moves.Sprint) * Leg, double(SprintShare));
		if (Stride > 1.0) Round = FMath::Fmod(Round + (bBack ? -1.f : 1.f) * Dt * Speed / float(Stride) + 12.f, 12.f);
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

	// a fall, getting up, a blow
	Whole.Update(*A, Dt);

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
	const auto At = [&](const SunsetMoves::FMove& M)
	{
		const float Times = float(FMath::Max(1, M.Rounds));
		return SunsetMoves::SampleRound(M, double(FMath::Fmod(Round, Times) / Times));
	};
	if (Steps.IsOn())
	{
		Steps.Put(R, Posed, Base);
		if (PlaceShare > 0.001f && Moves.Idle.IsValid())
			Layer(SunsetMoves::SampleRound(*Moves.Idle, double(IdlePhase)), SunsetMoves::EMode::Full, SunsetMoves::FHow(), FMath::SmoothStep(0.f, 1.f, PlaceShare));
	}
	else if (Moves.Idle.IsValid()) Layer(SunsetMoves::SampleRound(*Moves.Idle, double(IdlePhase)), SunsetMoves::EMode::Full, SunsetMoves::FHow(), 1.f);
	if (Steps.IsOn()) {}
	else if (Moves.Walks[0].IsValid() && Moves.Runs[0].IsValid())
	{
		const auto Four = [&](int32 Q, SunsetMoves::FFrame& Out)
		{
			const TSharedPtr<const SunsetMoves::FMove>& W = Moves.Walks[Q].IsValid() ? Moves.Walks[Q] : Moves.Walks[0];
			const TSharedPtr<const SunsetMoves::FMove>& J = Moves.Runs[Q].IsValid() ? Moves.Runs[Q] : Moves.Runs[0];
			Out = RunShare <= 0.001f ? At(*W) : SunsetMoves::Mix(At(*W), At(*J), double(RunShare));
		};
		if (WalkShare > 0.001f)
		{
			SunsetMoves::FFrame Now, Was;
			Four(Quarter, Now);
			if (OldQuarterShare > 0.f) { Four(OldQuarter, Was); Now = SunsetMoves::Mix(Now, Was, double(OldQuarterShare)); }
			Layer(Now, SunsetMoves::EMode::Full, Going, Moves.Idle.IsValid() ? WalkShare : 1.f);
		}
	}
	else
	{
		if (Moves.Walk.IsValid()) Layer(At(*Moves.Walk), SunsetMoves::EMode::Full, Going, Moves.Idle.IsValid() ? WalkShare : 1.f);
		if (Moves.Run.IsValid()) Layer(At(*Moves.Run), SunsetMoves::EMode::Full, Going, RunShare);
		if (Moves.Sprint.IsValid()) Layer(At(*Moves.Sprint), SunsetMoves::EMode::Full, Going, SprintShare);
	}

	// a fall, lying there, getting up, a blow with a step in it; and back from it
	Whole.Put(R, RefSkel, Posed, Base);
	const float Own = 1.f - FMath::SmoothStep(0.f, 1.f, Whole.Arms);          // (how much of the arms the rest still has)
	if (Whole.Now.IsValid() && Whole.Arms > 0.001f)
	{
		Posed.From(R, Base);
		SunsetMoves::PoseFingers(R, Posed, 0, SunsetMoves::FingersFor(Whole.Now->Name, 0), double(Whole.Arms));
		if (HoldAlpha < 0.5f) SunsetMoves::PoseFingers(R, Posed, 1, SunsetMoves::FingersFor(Whole.Now->Name, 1), double(Whole.Arms));
		Base = Posed.Local;
	}

	// hands up
	if (Moves.Raise.IsValid()) Layer(SunsetMoves::SampleRound(*Moves.Raise, double(RaisePhase)), Moves.Raise->Mode, SunsetMoves::FHow(), RaiseAlpha * Own);

	// a gesture, and over it the head turned to who they look at
	if (Acting.Before.IsValid()) Layer(SunsetMoves::Sample(*Acting.Before, double(Acting.BeforeTime)), Acting.Before->Mode, SunsetMoves::FHow(), Acting.BeforeWeight * (1.f - RaiseAlpha) * Own);
	if (Acting.Now.IsValid()) Layer(SunsetMoves::Sample(*Acting.Now, double(Acting.Time)), Acting.Now->Mode, SunsetMoves::FHow(), Acting.Weight() * (1.f - RaiseAlpha) * Own);
	if (Own > 0.5f) Acting.TurnHead(R, Posed, Base);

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
			Layer(H.Ready == SunsetMoves::EReady::Turned ? AimedFrame : ReadyFrame, SunsetMoves::EMode::Hold, ReadyHow, HoldAlpha * Own * (1.f - AimAlpha));
		SunsetMoves::FHow AimHow;
		AimHow.Pitch = double(Pitch) * H.Aim;
		AimHow.Yaw = double(Yaw) * H.Aim;
		Layer(AimedFrame, SunsetMoves::EMode::Hold, AimHow, HoldAlpha * Own * AimAlpha);

		// the kick of a shot
		if (Kick > 0.01f && Own > 0.5f)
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
		const float Both = HoldAlpha * Own * (H.Ready == SunsetMoves::EReady::Arms ? 1.f : AimAlpha);
		if (H.Left.bAny && Both > 0.001f)
		{
			Posed.From(R, Base);
			if (SunsetMoves::ReachLeftHand(R, Posed, H.Left.Spot, H.Left.Knuckles, H.Left.Side, &H))
			{
				Mask.assign(size_t(Num), 0);
				SunsetMoves::MarkArm(R, 0, Mask);
				SunsetMoves::Blend(Base, Posed.Local, double(FMath::Min(Both, 1.f)), Mask);
			}
		}

		// the fingers round it
		Posed.From(R, Base);
		SunsetMoves::PoseFingers(R, Posed, 1, H.Fingers[1].bAny ? H.Fingers[1] : SunsetMoves::FingersFor(H.Name, 1), double(HoldAlpha));
		SunsetMoves::PoseFingers(R, Posed, 0, H.Fingers[0].bAny ? H.Fingers[0] : SunsetMoves::FingersFor(H.Name, 0), double(Both));
		Base = Posed.Local;
	}

	// a flinch
	if (Once.IsValid())
	{
		const bool bAdded = Once->Mode == SunsetMoves::EMode::Added || Once->Mode == SunsetMoves::EMode::Torso;
		const float In = bAdded ? 1.f : FMath::Clamp(OnceTime / 0.06f, 0.f, 1.f), Out = FMath::Clamp((float(Once->Length()) - OnceTime) / 0.2f, 0.f, 1.f);
		if (bAdded)
		{
			Posed.From(R, Base);
			SunsetMoves::AddMove(R, Posed, *Once, double(OnceTime), double(FMath::Min(In, Out)));
			Base = Posed.Local;
		}
		else Layer(SunsetMoves::Sample(*Once, double(OnceTime)), Once->Mode, SunsetMoves::FHow(), FMath::Min(In, Out));
	}

	for (FCompactPoseBoneIndex I : OutPose.ForEachBoneIndex())
	{
		const int32 B = Bones.MakeMeshPoseIndex(I).GetInt();
		if (B >= 0 && B < Num) OutPose[I] = SunsetBody::ToUe(Base[size_t(B)]);
	}
	return true;
}
