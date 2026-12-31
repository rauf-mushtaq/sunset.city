// Fights: your punches and kicks, and what the people you pick on do about it. Some put their fists up, come at you, block and dodge and hit back;
// some run; some are too frightened to do anything but cower; about one in nine has a pistol. Who does what is theirs, always the same
// (SunsetCityHurtLogic.h). Every blow is one a real person was recorded throwing, with its own steps, and lands when and where the fist or the foot
// is in that recording (SunsetMoves::StrikesOf), not at the press of the button.
#include "SunsetCityDirector.h"
#include "SunsetCityBlast.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityGunModel.h"
#include "SunsetCityHurt.h"
#include "SunsetCitySynth.h"

#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "ProceduralMeshComponent.h"

static TAutoConsoleVariable<float> CVarScFistHurts(TEXT("sc.FistHurts"), 1.f, TEXT("How hard the people you fight with hit you (0: not at all)."));

namespace SunsetFight
{
	// A blow: the recording, how far into it it begins (so that it is there soon after the button), how fast it goes, and how much it hurts.
	struct FBlow { const TCHAR* Move; float From, Rate, Hurts; };
	static const FBlow Yours[] = {          // (one after the other, as long as you keep on)
		{ TEXT("Swing_Jab"), 0.14f, 1.35f, 0.85f }, { TEXT("Swing_Cross"), 0.06f, 1.3f, 1.15f }, { TEXT("Swing_Body"), 0.16f, 1.35f, 1.f }, { TEXT("Swing_Cross2"), 0.04f, 1.3f, 1.2f },
		{ TEXT("Swing_JabRight"), 0.1f, 1.35f, 0.95f }, { TEXT("Swing_Combo"), 0.12f, 1.35f, 0.9f }, { TEXT("Swing_Duck"), 0.f, 1.2f, 1.1f } };
	static const FBlow YourFeet[] = {
		{ TEXT("Boot_Front"), 0.1f, 1.35f, 1.f }, { TEXT("Boot_Round"), 0.08f, 1.3f, 1.2f }, { TEXT("Boot_Side"), 0.2f, 1.4f, 1.15f }, { TEXT("Boot_Left"), 0.12f, 1.35f, 1.f },
		{ TEXT("Boot_Snap"), 0.1f, 1.35f, 1.05f } };
	static const FBlow Theirs[] = {          // (theirs are to be seen coming; what each takes off you)
		{ TEXT("Swing_Jab"), 0.05f, 1.12f, 5.f }, { TEXT("Swing_Cross"), 0.f, 1.05f, 8.f }, { TEXT("Swing_Cross2"), 0.f, 1.05f, 8.f }, { TEXT("Swing_JabRight"), 0.f, 1.1f, 6.f },
		{ TEXT("Swing_Body"), 0.05f, 1.1f, 5.f }, { TEXT("Swing_Combo"), 0.05f, 1.15f, 5.f }, { TEXT("Swing_Duck"), 0.f, 1.f, 8.f },
		{ TEXT("Boot_Front"), 0.f, 1.1f, 9.f }, { TEXT("Boot_Left"), 0.f, 1.1f, 9.f }, { TEXT("Boot_Round"), 0.f, 1.1f, 11.f } };
	static constexpr int32 FirstFoot = 7;
	static constexpr double Keeps = 106.0;          // (how near they come, middle to middle, cm)

	const std::vector<SunsetMoves::FStrike>& StrikesFor(FSunsetBodies& In, const SunsetMoves::FMove& Move, const SunsetMoves::FRig& Rig, bool bFeet)
	{
		const FName Key(*FString::Printf(TEXT("%s %d"), UTF8_TO_TCHAR(Move.Name.c_str()), int32(FMath::RoundToInt(Rig.LegLength))));
		if (const std::vector<SunsetMoves::FStrike>* Had = In.Strikes.Find(Key)) return *Had;
		return In.Strikes.Add(Key, SunsetMoves::StrikesOf(Rig, Move, bFeet));
	}

	// How far the hips have gone by a time in the move (cm).
	double Gone(const SunsetMoves::FMove& Move, const SunsetMoves::FRig& Rig, double At) { return SunsetMoves::PathAt(Move, At).X * Rig.LegLength; }

	double FlatAway(const FVector& A, const FVector& B) { return FVector::Dist2D(A, B); }
	double TurnedFrom(const ACharacter* C, const FVector& To) { return FMath::FindDeltaAngleDegrees(C->GetActorRotation().Yaw, (To - C->GetActorLocation()).Rotation().Yaw); }
	void TurnTo(ACharacter* C, const FVector& To, float Dt, float Fast)
	{
		const FRotator Is = C->GetActorRotation(), Want(0.0, (To - C->GetActorLocation()).Rotation().Yaw, 0.0);
		C->SetActorRotation(FMath::RInterpConstantTo(Is, Want, Dt, Fast));
	}
}

// ------------------------------------------------------------------------------------------------------------------------ yours

// A punch or a kick (the next of the row, if the last was only just now), at whoever is in front of you, with a longer or shorter step to get there.
// False: it cannot be done this way (no such moves, or someone is held).
bool ASunsetCityDirector::SwingAt(bool bFoot)
{
	if (!Bodies.IsValid() || !MoveBook.IsValid() || !bOnFoot || Hostage.IsValid() || PlayerDown()) return false;
	FSunsetSwing& S = Bodies->Mine;
	if (S.Move.IsValid()) { S.bAgain = true; S.bAgainFoot = bFoot; return true; }          // (as soon as this one has landed)
	ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	UCharacterMovementComponent* CM = C ? C->GetCharacterMovement() : nullptr;
	if (!CM || CM->IsFalling() || bRolling || !GoingName.IsEmpty()) return CM != nullptr;
	const int32 Num = bFoot ? int32(UE_ARRAY_COUNT(SunsetFight::YourFeet)) : int32(UE_ARRAY_COUNT(SunsetFight::Yours));
	S.Chain = S.bFoot == bFoot && S.Since < 0.9f ? S.Chain + 1 : bFoot ? FMath::RandRange(0, Num - 1) : FMath::RandRange(0, 1);
	const SunsetFight::FBlow& Blow = bFoot ? SunsetFight::YourFeet[S.Chain % Num] : SunsetFight::Yours[S.Chain % Num];
	const TSharedPtr<const SunsetMoves::FMove> Move = MoveBook->Find(Blow.Move);
	USunsetBodyAnim* A = Move.IsValid() ? StartBody() : nullptr;
	if (!A || !A->Rig.IsValid()) return false;
	S.Strikes = SunsetFight::StrikesFor(*Bodies, *Move, *A->Rig, bFoot);
	if (S.Strikes.empty()) return false;

	// who it is for: near, and about where you look or go
	const FVector L = C->GetActorLocation();
	FVector Want = C->GetLastMovementInputVector().GetSafeNormal2D();
	if (Want.IsNearlyZero() || bAiming) Want = FRotator(0.0, CamRot.Yaw, 0.0).Vector();
	ACharacter* Best = nullptr;
	double BestBy = 1.e30;
	TArray<FOverlapResult> Near;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetSwing), false, C);
	GetWorld()->OverlapMultiByObjectType(Near, L, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(280.f), Q);
	for (const FOverlapResult& R : Near)
	{
		ACharacter* Who = Cast<ACharacter>(R.GetActor());
		if (!Who || !IsPerson(Who) || IsDown(Who) || Who->IsHidden() || FMath::Abs(Who->GetActorLocation().Z - L.Z) > 110.0) continue;
		const FVector To = (Who->GetActorLocation() - L).GetSafeNormal2D();
		const double Turned = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(To, Want), -1.0, 1.0)));
		const double Away = SunsetFight::FlatAway(Who->GetActorLocation(), L);
		if (Turned > (Away < 130.0 ? 100.0 : 65.0)) continue;
		if (const double By = Away + Turned * 1.3; By < BestBy) { BestBy = By; Best = Who; }
	}

	// turned that way at once, and off
	const double Yaw = Best ? (Best->GetActorLocation() - L).Rotation().Yaw : Want.Rotation().Yaw;
	CM->StopMovementImmediately();
	TArray<FTransform> Bones = C->GetMesh()->GetComponentSpaceTransforms();
	const FTransform Was = C->GetMesh()->GetComponentTransform();
	C->SetActorRotation(FRotator(0.0, Yaw, 0.0), ETeleportType::TeleportPhysics);
	const FTransform Now = C->GetMesh()->GetComponentTransform();
	for (FTransform& T : Bones) T = (T * Was).GetRelativeTransform(Now);
	A->Take(MoveTemp(Bones), 0.1f);
	A->Do(Move, 0.1f, Blow.From, Blow.Rate, false, 0.28f);
	S.Move = Move;
	S.Next = 0;
	S.At = Best;
	S.bFoot = bFoot;
	S.bHeard = false;
	S.bAgain = false;
	S.Rate = Blow.Rate;
	S.Hurts = Blow.Hurts;
	S.Stop = 0.f;
	S.Pull = 0.f;
	S.Answer = SunsetHurt::Takes;
	const double First = S.Strikes.front().At, Reach = S.Strikes.front().Ahead - SunsetFight::Gone(*Move, *A->Rig, Blow.From);
	if (Best) S.Pull = float(FMath::Clamp(SunsetFight::FlatAway(Best->GetActorLocation(), L) - 22.0 - Reach, -40.0, 125.0));
	MeleeCooldown = 0.25f;
	StillMe(true);

	// someone with their fists up may see it coming
	FSunsetBody* B = Best ? BodyFor(Best) : nullptr;
	USunsetPersonAnim* TheirAnim = B ? PersonAnim(Best) : nullptr;
	if (B && TheirAnim && B->Mind == SunsetHurt::Fights && !B->Pistol.IsValid() && B->State == FSunsetBody::Up && !B->Swing.IsValid())
	{
		float TheirHealth = 100.f;
		for (const FSunsetPerson& P : People) if (P.Actor.Get() == Best) TheirHealth = P.Health;
		const bool bReady = B->MindFor > 0.8f && FMath::Abs(SunsetFight::TurnedFrom(Best, L)) < 60.0;
		const SunsetHurt::EAnswer Does = SunsetHurt::AnswerTo(B->Own + uint32(++B->Throws), bReady, TheirHealth, bFoot);
		static const TCHAR* Blocks[2] = { TEXT("Block_Left"), TEXT("Block_Right") };
		static const TCHAR* Dodges[3] = { TEXT("Dodge_Lean"), TEXT("Dodge_Slip"), TEXT("Dodge_Duck") };
		const TSharedPtr<const SunsetMoves::FMove> Answer = Does == SunsetHurt::Blocks ? MoveBook->Find(Blocks[FMath::RandRange(0, 1)])
			: Does == SunsetHurt::Dodges ? MoveBook->Find(Dodges[FMath::RandRange(0, 2)]) : nullptr;
		if (Answer.IsValid())
		{
			// (their arms are up, or they are furthest out of the way, four tenths of a second in: just as it gets there)
			const float In = float(First - double(Blow.From)) / Blow.Rate;
			TheirAnim->Do(Answer, 0.1f, FMath::Max(0.f, 0.44f - In * 1.15f), 1.15f, false, 0.25f);
			B->bGuard = false;
			B->SwingIn = FMath::Max(B->SwingIn, 0.7f);
			S.Answer = Does;
		}
	}
	return true;
}

void ASunsetCityDirector::UpdateSwing(float Dt)
{
	FSunsetSwing& S = Bodies->Mine;
	S.Since += Dt;
	if (!S.Move.IsValid()) return;
	ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	USunsetBodyAnim* A = BodyAnim();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!C || !A || !PC || A->Doing != S.Move || PlayerDown()) { S.Move.Reset(); S.Since = 0.f; S.bAgain = false; return; }
	S.Stop = FMath::Max(0.f, S.Stop - Dt);
	A->DoingRate = S.Rate * (S.Stop > 0.f ? 0.12f : 1.f);
	const double At = A->DoingAt, First = S.Strikes.front().At;
	ACharacter* Who = S.At.Get();
	if (S.Next == 0 && At < First)
	{
		// (as much further, or less far, as it takes to get there)
		const float Left = FMath::Max(0.02f, float(First - At) / S.Rate), Step = S.Pull * FMath::Clamp(Dt / Left, 0.f, 1.f);
		S.Pull -= Step;
		FHitResult Hit;
		if (UCharacterMovementComponent* CM = C->GetCharacterMovement(); CM && FMath::Abs(Step) > 0.01f) CM->SafeMoveUpdatedComponent(C->GetActorForwardVector() * double(Step), C->GetActorQuat(), true, Hit);
	}
	if (Who && !IsDown(Who) && S.Next < int32(S.Strikes.size())) SunsetFight::TurnTo(C, Who->GetActorLocation(), Dt, 420.f);
	if (S.Next < int32(S.Strikes.size()) && !S.bHeard && At > S.Strikes[size_t(S.Next)].At - 0.09)
	{
		S.bHeard = true;
		if (Effects.IsValid()) Effects->Play(FSunsetBlasts::Swish, PlayerLoc + FVector(0, 0, S.bFoot ? 0 : 50) + C->GetActorForwardVector() * 40.0, S.bFoot ? 0.7f : 0.5f, FMath::FRandRange(0.92f, 1.1f));
	}
	while (S.Move.IsValid() && S.Next < int32(S.Strikes.size()) && At >= S.Strikes[size_t(S.Next)].At)
	{
		const double Reach = S.Strikes[size_t(S.Next)].Ahead - SunsetFight::Gone(*S.Move, *A->Rig, S.Strikes[size_t(S.Next)].At);
		const double High = S.Strikes[size_t(S.Next)].High;
		++S.Next;
		S.bHeard = false;
		LandBlow(Reach, High);
	}
	if (!S.Move.IsValid() || S.Next < int32(S.Strikes.size())) return;
	const double After = (At - S.Strikes.back().At) / double(S.Rate);
	if (S.bAgain && After > 0.1)
	{
		const bool bFoot = S.bAgainFoot;
		S.Move.Reset();
		S.Since = 0.f;
		S.bAgain = false;
		SwingAt(bFoot);
		return;
	}
	const bool bGoes = PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::D)
		|| FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX)) > 0.4f || FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)) > 0.4f;
	if (After > 0.55 || (bGoes && After > 0.2)) { A->Undo(0.28f); S.Move.Reset(); S.Since = 0.f; }
}

// Your fist or foot is there: whoever is there too is hurt by it. Reach: how far ahead of you it is now, High: over the ground (cm).
void ASunsetCityDirector::LandBlow(double Reach, double High)
{
	FSunsetSwing& S = Bodies->Mine;
	ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	USunsetBodyAnim* A = BodyAnim();
	if (!C || !A) return;
	const FVector L = C->GetActorLocation(), F = C->GetActorForwardVector();
	const double Half = C->GetCapsuleComponent() ? double(C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : 96.0;
	ACharacter* Who = S.At.Get();
	const auto There = [&](const ACharacter* X) { return X && SunsetHurt::Lands(Reach, SunsetFight::FlatAway(X->GetActorLocation(), L), SunsetFight::TurnedFrom(C, X->GetActorLocation()), 40.0); };
	if (!There(Who) || IsDown(Who))
	{
		// (whoever else is in the way of it)
		Who = nullptr;
		double Nearest = 1.e30;
		TArray<FOverlapResult> Near;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetLand), false, C);
		GetWorld()->OverlapMultiByObjectType(Near, L, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(230.f), Q);
		for (const FOverlapResult& R : Near)
		{
			ACharacter* X = Cast<ACharacter>(R.GetActor());
			if (!X || !IsPerson(X) || IsDown(X) || X->IsHidden() || !There(X) || FMath::Abs(X->GetActorLocation().Z - L.Z) > 110.0) continue;
			if (const double Away = SunsetFight::FlatAway(X->GetActorLocation(), L); Away < Nearest) { Nearest = Away; Who = X; }
		}
	}
	const FVector Fist = L + F * Reach + FVector(0, 0, High - Half);
	if (Who && !(S.Answer == SunsetHurt::Dodges && Who == S.At.Get()))
	{
		const bool bBlocked = S.Answer == SunsetHurt::Blocks && Who == S.At.Get();
		const float Share = S.Strikes.size() > 1 ? 0.7f : 1.f;
		const float Hurts = (S.bFoot ? 36.f : 22.f) * S.Hurts * Share * (1.f + 0.08f * float(GymStrength)) * (bBlocked ? 0.15f : 1.f);          // (stronger from the gym)
		const FVector To = (Who->GetActorLocation() - L).GetSafeNormal2D();
		HurtPerson(Who, Hurts, To * (S.bFoot ? 330.0 : 210.0) * (bBlocked ? 0.4 : 1.0) + FVector(0, 0, S.bFoot ? 60.0 : 25.0), Fist, true, S.bFoot ? SunsetHurt::Foot : SunsetHurt::Fist);
		if (Effects.IsValid()) Effects->Play(FSunsetBlasts::Thump, Fist, bBlocked ? 0.55f : S.bFoot ? 1.1f : 0.9f, bBlocked ? 1.25f : FMath::FRandRange(0.9f, 1.08f));
		else if (PlayerGun) PlayerGun->Bang(0.15f);
		Rumble(bBlocked ? 0.25f : S.bFoot ? 0.6f : 0.4f, 0.1f, S.bFoot);
		S.Stop = bBlocked ? 0.03f : 0.055f;
		FightNear = GetWorld()->GetTimeSeconds();
		FightAt = L;
		return;
	}
	// nobody: something loose is knocked away
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetKnock), false, C);
	Q.AddIgnoredActor(this);
	FCollisionObjectQueryParams O;
	O.AddObjectTypesToQuery(ECC_PhysicsBody);
	O.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (GetWorld()->SweepSingleByObjectType(H, L + FVector(0, 0, High - Half), Fist + F * 15.0, FQuat::Identity, O, FCollisionShape::MakeSphere(20.f), Q))
		if (UPrimitiveComponent* Prim = H.GetComponent(); Prim && Prim->IsSimulatingPhysics())
		{
			Prim->AddImpulseAtLocation(F * (S.bFoot ? 60000.0 : 25000.0), H.ImpactPoint);
			if (Effects.IsValid()) Effects->Play(FSunsetBlasts::Thump, Fist, 0.6f, 1.1f);
		}
}

// ------------------------------------------------------------------------------------------------------------------------ theirs

// Walks toward To at Speed (cm a second), round what is in the way at knee height, sidestepping when stuck. Returns how far it is (flat).
float ASunsetCityDirector::WalkOn(ACharacter* Who, FSunsetSteps& Steps, const FVector& Target, float Speed, float Dt)
{
	const FVector L = Who->GetActorLocation();
	FVector To = Target - L;
	To.Z = 0.0;
	const float D = float(To.Size());
	if (D < 60.f || Speed <= 0.f) { Steps.Stuck = 0.f; return D; }
	FVector Dir = To / D;
	const FVector Rt = FVector::CrossProduct(FVector::UpVector, Dir);
	const FVector Knee = L - FVector(0, 0, 45);
	auto Free = [&](const FVector& Way)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetOfficerFeeler), false, Who);
		Q.AddIgnoredActor(this);
		if (PlayerPawn.Get()) Q.AddIgnoredActor(PlayerPawn.Get());
		FHitResult H;
		return GetWorld()->LineTraceSingleByChannel(H, Knee, Knee + Way * 180.f, ECC_Visibility, Q) ? H.Distance / 180.f : 1.f;
	};
	const float F0 = Free(Dir);
	if (F0 < 1.f)
	{
		const float FL = Free((Dir - Rt).GetSafeNormal()), FR = Free((Dir + Rt).GetSafeNormal());
		Dir = (Dir + Rt * (FR >= FL ? 1.f : -1.f) * (1.f - F0) * 1.6f).GetSafeNormal();
	}
	// stuck (against a wall, a car, a crowd): a step to one side for a second
	if (Who->GetVelocity().Size2D() < 40.f) Steps.Stuck += Dt; else Steps.Stuck = FMath::Max(0.f, Steps.Stuck - Dt);
	if (Steps.Stuck > 1.2f) { Steps.Stuck = 0.f; Steps.Aside = FMath::RandBool() ? 1.f : -1.f; Steps.AsideFor = 1.f; }
	if (Steps.AsideFor > 0.f) Dir = (Dir * 0.3f + Rt * Steps.Aside).GetSafeNormal();
	if (UCharacterMovementComponent* CM = Who->GetCharacterMovement()) CM->MaxWalkSpeed = PaceOf(Who, Speed);
	Who->AddMovementInput(Dir, 1.f);
	return D;
}

// A pistol in someone's right hand (held as their hand closes), and the way someone stands, walks and runs with one. OutMuzzle: where a shot leaves it,
// in its own space.
void ASunsetCityDirector::GivePistol(ACharacter* Who, USceneComponent*& OutGun, FVector& OutMuzzle, TSharedPtr<FSunsetGunModel>& OutPistol)
{
	OutPistol.Reset();
	OutGun = nullptr;
	OutMuzzle = FVector::ZeroVector;
	if (USunsetPersonAnim* Anim = PersonAnim(Who))
	{
		Anim->Moves.Hold = MoveBook->Find(TEXT("Hold_Pistol"));
		static const TCHAR* Quarters[4] = { TEXT("Fwd_Pistol"), TEXT("Right_Pistol"), TEXT("Bwd_Pistol"), TEXT("Left_Pistol") };
		for (int32 q = 0; q < 4; ++q)
		{
			Anim->Moves.Walks[q] = MoveBook->Find(FString(TEXT("Walk")) + Quarters[q]);
			Anim->Moves.Runs[q] = MoveBook->Find(FString(TEXT("Jog")) + Quarters[q]);
		}
		if (const TSharedPtr<const SunsetMoves::FMove> Stands = MoveBook->Find(TEXT("Stand_Pistol")); Stands.IsValid()) Anim->Moves.Idle = Stands;
		Anim->bArmed = true;
	}
	USkeletalMeshComponent* M = Who->GetMesh();
	if (!M->DoesSocketExist(TEXT("hand_r"))) return;
	if (const TSharedPtr<const SunsetMoves::FRig> Fitted = MoveBook->RigFor(M->GetSkeletalMeshAsset()); Fitted.IsValid() && !NoParts.Contains(1))
	{
		TSharedPtr<FSunsetGunModel> Real = MakeShared<FSunsetGunModel>();
		if (Real->Build(Who, M, *Fitted, 1, [this](const char* Token) { return RoomMesh(Token); }))
		{
			OutPistol = Real;
			OutGun = Real->Root.Get();
			OutMuzzle = FVector(Real->Kit->Muzzle[0], Real->Kit->Muzzle[1], Real->Kit->Muzzle[2]);
			return;
		}
	}
	UProceduralMeshComponent* G = NewObject<UProceduralMeshComponent>(Who);
	G->SetMobility(EComponentMobility::Movable);
	G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	G->SetCastShadow(true);
	G->SetupAttachment(M, TEXT("hand_r"));
	G->RegisterComponent();
	FTransform Grip;
	G->SetRelativeTransform(GunGrip(M, 1, Grip) ? Grip : FTransform::Identity);
	if (!FillWeaponMesh(G, 1, nullptr, OutMuzzle)) { G->DestroyComponent(); return; }
	OutGun = G;
}

// Someone with a pistol turns on you. Returns who that is from now on (someone of the crowd is taken over by the game); null: it cannot be done.
ACharacter* ASunsetCityDirector::DrawOn(ACharacter* Who)
{
	ACharacter* Ours = StandIn(Who);
	FSunsetBody* B = Ours ? BodyFor(Ours, true) : nullptr;
	if (!B || B->IsDown() || !B->bRises) return Ours;
	if (B->Mind != SunsetHurt::Fights) { B->Mind = SunsetHurt::Fights; B->MindFor = 0.f; B->ShotIn = FMath::FRandRange(0.7f, 1.5f); }
	if (!B->Gun.IsValid())
	{
		USceneComponent* Gun = nullptr;
		GivePistol(Ours, Gun, B->Muzzle, B->Pistol);
		B->Gun = Gun;
	}
	return Ours;
}

// One shot of someone's pistol at you: seen and heard, and it hits or it does not. Chance: that it does, Hurts: how much.
void ASunsetCityDirector::ShotAtYou(ACharacter* Who, USceneComponent* Gun, const FVector& At, FSunsetGunModel* Pistol, float Chance, float Hurts)
{
	const FVector L = Who->GetActorLocation();
	const float Dist = float(FVector::Dist(L, PlayerLoc));
	FVector From = L + FVector(0, 0, 50);
	if (Gun) From = Gun->GetComponentTransform().TransformPosition(At);          // (the pistol's muzzle)
	else From = SunsetCombat::HandOf(Who, From) + (PlayerEye - From).GetSafeNormal() * 25.0;
	const FVector Aim = PlayerEye - FVector(0, 0, 25);
	if (!Clear(From, Aim, Who, PlayerPawn.Get())) return;          // never through a wall
	const bool bHits = FMath::FRand() < Chance;
	FVector End = Aim;
	if (!bHits)
	{
		End = Aim + FMath::VRand() * FMath::FRandRange(100.f, 220.f);
		End = From + (End - From).GetSafeNormal() * (Dist + 2500.f);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetOfficerMiss), false, Who);
		Q.AddIgnoredActor(this);
		Q.bReturnPhysicalMaterial = true;
		FHitResult H;
		if (GetWorld()->LineTraceSingleByChannel(H, From, End, ECC_Visibility, Q)) { End = H.ImpactPoint; HitMark(H); }
	}
	Tracer(From, End, false);
	MuzzleFlash(1, Pistol ? Pistol->Root.Get() : nullptr, From, (End - From).Rotation());
	if (!GunSound(1, From) && PlayerGun) PlayerGun->Bang(FMath::Clamp(0.8f - Dist / 6000.f, 0.2f, 0.8f));
	if (USunsetPersonAnim* Anim = PersonAnim(Who))          // (the kick of the shot)
	{
		Anim->Shot();
		if (const TArray<TSharedPtr<const SunsetMoves::FMove>>* Fires = MoveBook->Groups.Find(TEXT("FirePistol")); Fires && Fires->Num() > 0
			&& (*Fires)[0]->Mode == SunsetMoves::EMode::Added) Anim->PlayOnce((*Fires)[0]);
	}
	if (Pistol && Pistol->Kit && Dist < 3000.f)          // (the slide, and the case that comes out)
	{
		const FRotationMatrix Ways(Pistol->Turned());
		DropPiece(RoomMesh("SCM_g_case_case_X"), FTransform(Pistol->Turned(), Pistol->Place(Pistol->Kit->Port)),
			Ways.GetUnitAxis(EAxis::Y) * FMath::FRandRange(150.f, 230.f) + Ways.GetUnitAxis(EAxis::Z) * FMath::FRandRange(90.f, 170.f), 8.f);
	}
	Panic(L, 1500.f, 8.f);
	if (bHits) HurtMe(Hurts * (bDucking || bRolling ? 0.5f : 1.f), (Aim - From).GetSafeNormal() * 300.0, Aim, SunsetHurt::Shot);
}

// What someone who has been hurt, or set upon, or seen it happen does next. (Someone on their feet.)
void ASunsetCityDirector::UpdateMind(FSunsetBody& B, float Dt)
{
	ACharacter* C = B.Who.Get();
	USunsetPersonAnim* A = PersonAnim(C);
	UCharacterMovementComponent* CM = C ? C->GetCharacterMovement() : nullptr;
	if (!A || !CM || Hostage.Get() == C || OfficerOf(C) || (B.Mind == SunsetHurt::Calm && !B.bStandIn)) return;
	B.MindFor += Dt;
	B.SinceShot = FMath::Min(100.f, B.SinceShot + Dt);
	if (B.Pistol.IsValid()) B.Pistol->Pose(SunsetGunParts::LookOf(1, double(B.SinceShot), -1.0, 1));
	if (CM->MovementMode == MOVE_None) CM->SetMovementMode(MOVE_Walking);
	const FVector L = C->GetActorLocation();
	const double Away = SunsetFight::FlatAway(L, PlayerLoc);
	const bool bYouUp = bOnFoot && !bOtherPawn && SlowMo <= 0.f && CustodyKind == 0 && !PlayerDown();
	const bool bArmedNow = B.Pistol.IsValid() || B.Gun.IsValid();

	const auto GuardDown = [&]()
	{
		if (A->Does(TEXT("Guard"))) A->Undo(0.22f);
		B.bGuard = false;
		A->bAiming = false;
		if (!bArmedNow) A->bArmed = false;
		CM->bOrientRotationToMovement = true;
	};

	switch (B.Mind)
	{
	case SunsetHurt::Runs:
	{
		GuardDown();
		if (A->Does()) break;          // (still flinching out of something)
		if (InRoom >= 0) { B.Mind = SunsetHurt::Cowers; B.MindFor = 0.f; B.Cowered = 0.f; break; }          // (nowhere to run to)
		const FVector From = GetWorld()->GetTimeSeconds() - FightNear < 20.0 && FVector::Dist2D(FightAt, L) < 4000.0 && FVector::Dist2D(FightAt, L) > 60.0 ? FightAt : PlayerLoc;
		FVector Way = (L - From).GetSafeNormal2D();
		if (Way.IsNearlyZero()) Way = C->GetActorForwardVector();
		const float Fast = 430.f + float(B.Own % 7u) * 22.f;
		WalkOn(C, B.Steps, L + Way * 900.0, B.MindFor > 14.f && Away > 3000.0 ? 170.f : Fast, Dt);
		if (B.Steps.AsideFor > 0.f) B.Steps.AsideFor -= Dt;
		if (B.MindFor > 22.f && Away > 3500.0) { B.Mind = SunsetHurt::Calm; B.MindFor = 0.f; }
		break;
	}
	case SunsetHurt::Cowers:
	{
		// down on their knees, arms over their head, shaking; then up, and away
		GuardDown();
		const TSharedPtr<const SunsetMoves::FMove> Low = MoveBook->Find(TEXT("Cower_Low"));
		if (!Low.IsValid()) { B.Mind = SunsetHurt::Runs; break; }
		if (!A->Does(TEXT("Cower")))
		{
			if (A->Does()) break;
			if (B.Cowered > 0.f) { B.Cowered = 0.f; B.Mind = SunsetHurt::Runs; B.MindFor = 0.f; break; }
			CM->StopMovementImmediately();
			A->Do(Low, 0.25f, 0.f, 1.1f, false, 0.3f);
		}
		B.Cowered += Dt;
		const float Stays = 5.f + float(B.Own % 5u) * 1.6f;
		const bool bLow = B.Cowered < Stays || (Away < 600.0 && B.Cowered < Stays * 3.f && Weapon != 0);
		if (bLow && A->DoingAt > 1.35f)
		{
			// (held there: a little up and down, as someone breathes who is afraid)
			A->DoingRate = 0.05f;
			A->DoingAt = 1.55f + 0.16f * FMath::Sin(B.Cowered * 2.7f) + 0.05f * FMath::Sin(B.Cowered * 9.1f);
		}
		else A->DoingRate = 1.f;
		break;
	}
	case SunsetHurt::Fights:
	{
		if (Away > 4500.0 || Wanted >= 4 || CustodyKind != 0 || (!bArmedNow && Away > 2200.0)) { GuardDown(); B.Mind = SunsetHurt::Runs; B.MindFor = 8.f; break; }
		if (bArmedNow)
		{
			// with a pistol: at a distance, side on, a step to one side now and then; and only when they can see you
			A->bArmed = true;
			const bool bSees = Clear(L + FVector(0, 0, 60), PlayerEye, C, PlayerPawn.Get());
			B.SwingIn -= Dt;
			if (B.SwingIn <= 0.f) { B.SwingIn = FMath::FRandRange(2.2f, 4.5f); B.Steps.Aside = FMath::RandBool() ? 1.f : -1.f; B.Steps.AsideFor = 0.9f; }
			if (B.Steps.AsideFor > 0.f) B.Steps.AsideFor -= Dt;
			if (!bSees || Away > 2000.0) { A->bAiming = false; CM->bOrientRotationToMovement = true; WalkOn(C, B.Steps, PlayerLoc, 330.f, Dt); break; }
			CM->bOrientRotationToMovement = false;
			SunsetFight::TurnTo(C, PlayerLoc, Dt, 300.f);
			const FVector Side = FVector::CrossProduct(FVector::UpVector, (PlayerLoc - L).GetSafeNormal2D());
			if (B.Steps.AsideFor > 0.f || Away < 450.0)
			{
				CM->MaxWalkSpeed = 170.f;
				C->AddMovementInput((Side * (B.Steps.AsideFor > 0.f ? B.Steps.Aside : 0.f) - (Away < 450.0 ? (PlayerLoc - L).GetSafeNormal2D() : FVector::ZeroVector)).GetSafeNormal(), 1.f);
			}
			const FRotator To = (PlayerEye - (L + FVector(0, 0, 60))).Rotation();
			A->bAiming = true;
			A->AimPitch = FMath::DegreesToRadians(FMath::Clamp(float(To.Pitch), -60.f, 60.f));
			A->AimYaw = FMath::DegreesToRadians(FMath::Clamp(float(FMath::FindDeltaAngleDegrees(C->GetActorRotation().Yaw, To.Yaw)), -60.f, 60.f));
			B.ShotIn -= Dt;
			if (B.ShotIn > 0.f || !(bYouUp || (bInCar && SlowMo <= 0.f)) || FMath::Abs(SunsetFight::TurnedFrom(C, PlayerLoc)) > 35.0) break;
			B.ShotIn = FMath::FRandRange(0.8f, 1.6f);
			float Chance = 0.32f * (1.f - FMath::Clamp(float(Away) / 4500.f, 0.f, 0.8f));
			if (bDucking || bRolling) Chance *= 0.5f;
			if (PlayerVel.Size() > 400.f) Chance *= 0.7f;
			B.SinceShot = 0.f;
			ShotAtYou(C, B.Gun.Get(), B.Muzzle, B.Pistol.Get(), Chance, bInCar ? 3.f : 6.f);
			break;
		}

		// with their fists: they come at you with them up, and swing when you are in reach
		A->Moves.Hold = MoveBook->Find(TEXT("Hold_Fists"));
		A->bArmed = A->Moves.Hold.IsValid();
		A->AimPitch = 0.f;
		A->AimYaw = 0.f;
		if (B.Swing.IsValid())
		{
			const TSharedPtr<const SunsetMoves::FRig> Rig = A->Rig;
			if (A->Doing != B.Swing || !Rig.IsValid()) { B.Swing.Reset(); break; }
			const std::vector<SunsetMoves::FStrike>& Strikes = SunsetFight::StrikesFor(*Bodies, *B.Swing, *Rig, B.bSwingFoot);
			if (B.Strike < int32(Strikes.size()))
			{
				SunsetFight::TurnTo(C, PlayerLoc, Dt, 200.f);
				const SunsetMoves::FStrike& Its = Strikes[size_t(B.Strike)];
				if (double(A->DoingAt) >= Its.At)
				{
					++B.Strike;
					TheirBlow(B, Its.Ahead - SunsetFight::Gone(*B.Swing, *Rig, Its.At), Its.High);
				}
			}
			break;
		}
		if (A->Does() && !A->Does(TEXT("Guard"))) break;          // (blocking, dodging)
		if (!bYouUp)
		{
			// (they wait for you to get up; or watch you drive off)
			GuardDown();
			if (B.MindFor > 12.f && !bOnFoot) { B.Mind = SunsetHurt::Calm; B.MindFor = 0.f; }
			SunsetFight::TurnTo(C, PlayerLoc, Dt, 200.f);
			break;
		}
		if (Away > SunsetFight::Keeps + (B.bGuard ? 55.0 : 12.0))
		{
			if (A->Does(TEXT("Guard"))) A->Undo(0.2f);
			B.bGuard = false;
			A->bAiming = Away < 300.0;          // (from further away they only come at you)
			CM->bOrientRotationToMovement = true;
			WalkOn(C, B.Steps, PlayerLoc, Away > 650.0 ? 430.f : Away > 260.0 ? 300.f : 165.f, Dt);
			if (B.Steps.AsideFor > 0.f) B.Steps.AsideFor -= Dt;
			break;
		}
		CM->bOrientRotationToMovement = false;
		SunsetFight::TurnTo(C, PlayerLoc, Dt, 280.f);
		A->bAiming = true;
		if (!B.bGuard)
		{
			B.bGuard = true;
			if (const TSharedPtr<const SunsetMoves::FMove> Guard = MoveBook->Find(TEXT("Guard_Fists")); Guard.IsValid()) A->Do(Guard, 0.25f, FMath::FRand() * 0.9f, FMath::FRandRange(0.9f, 1.1f), false, 0.25f);
			B.SwingIn = FMath::Min(B.SwingIn, FMath::FRandRange(0.25f, 0.8f));
		}
		B.SwingIn -= Dt;
		if (B.SwingIn > 0.f) break;
		int32 AtIt = 0;
		for (const FSunsetBody& Other : Bodies->All) AtIt += Other.Swing.IsValid() ? 1 : 0;
		if (AtIt >= 2) { B.SwingIn = 0.4f; break; }          // (two at once are enough for anyone)
		float TheirHealth = 100.f;
		for (const FSunsetPerson& P : People) if (P.Actor.Get() == C) TheirHealth = P.Health;
		B.SwingIn = float(SunsetHurt::NextSwing(B.Own + uint32(++B.Throws), TheirHealth));
		const bool bFoot = FMath::FRand() < 0.22f;
		std::vector<double> Reaches;
		TArray<int32> Which;
		for (int32 i = bFoot ? SunsetFight::FirstFoot : 0; i < (bFoot ? int32(UE_ARRAY_COUNT(SunsetFight::Theirs)) : SunsetFight::FirstFoot); ++i)
		{
			const TSharedPtr<const SunsetMoves::FMove> Each = MoveBook->Find(SunsetFight::Theirs[i].Move);
			if (!Each.IsValid() || !A->Rig.IsValid()) continue;
			const std::vector<SunsetMoves::FStrike>& Its = SunsetFight::StrikesFor(*Bodies, *Each, *A->Rig, bFoot);
			if (Its.empty()) continue;
			Reaches.push_back(Its.front().Ahead);
			Which.Add(i);
		}
		const int32 Pick = SunsetHurt::PickBlow(Reaches, Away - 20.0, Which.IndexOfByKey(B.LastBlow), B.Own * 7u + uint32(B.Throws));
		if (!Which.IsValidIndex(Pick)) break;
		B.LastBlow = Which[Pick];
		const SunsetFight::FBlow& Blow = SunsetFight::Theirs[B.LastBlow];
		B.Swing = MoveBook->Find(Blow.Move);
		B.Strike = 0;
		B.bSwingFoot = bFoot;
		B.bGuard = false;
		A->Do(B.Swing, 0.14f, Blow.From, Blow.Rate, false, 0.22f);
		if (Effects.IsValid()) Effects->Play(FSunsetBlasts::Swish, L + FVector(0, 0, 45), 0.4f, FMath::FRandRange(0.9f, 1.1f), FSunsetBlasts::NearHeard, 0.22f);
		break;
	}
	default:
		// it is over: they walk away
		GuardDown();
		if (A->Does()) break;
		{
			FVector Way = (L - PlayerLoc).GetSafeNormal2D();
			if (Way.IsNearlyZero()) Way = C->GetActorForwardVector();
			WalkOn(C, B.Steps, L + Way * 900.0, 145.f, Dt);
			if (B.Steps.AsideFor > 0.f) B.Steps.AsideFor -= Dt;
		}
		break;
	}
}

// Someone's fist or foot gets to where you are, or were. Reach: how far ahead of them it is now (cm), High: over the ground.
void ASunsetCityDirector::TheirBlow(FSunsetBody& B, double Reach, double High)
{
	ACharacter* C = B.Who.Get();
	ACharacter* Me = Cast<ACharacter>(PlayerPawn.Get());
	if (!C || !Me || !bOnFoot || PlayerDown() || SlowMo > 0.f || !B.Swing.IsValid()) return;
	const FVector L = C->GetActorLocation();
	const double Away = SunsetFight::FlatAway(L, PlayerLoc);
	if (bRolling || FMath::Abs(PlayerLoc.Z - L.Z) > 110.0 || !SunsetHurt::Lands(Reach, Away, SunsetFight::TurnedFrom(C, PlayerLoc))) return;
	float Hurts = SunsetFight::Theirs[FMath::Clamp(B.LastBlow, 0, int32(UE_ARRAY_COUNT(SunsetFight::Theirs)) - 1)].Hurts * CVarScFistHurts.GetValueOnGameThread();
	const FVector To = (PlayerLoc - L).GetSafeNormal2D();
	const double Half = C->GetCapsuleComponent() ? double(C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : 90.0;
	const FVector At = L + To * Reach + FVector(0, 0, High - Half);
	// your fists up (aiming, with nothing in them), and turned to them: it lands on your arms
	const bool bGuards = Weapon == 0 && bAiming && !Bodies->Mine.Move.IsValid() && FMath::Abs(SunsetFight::TurnedFrom(Me, L)) < 75.0;
	if (bGuards)
	{
		Hurts *= 0.15f;
		if (USunsetBodyAnim* Mine = StartBody())
			if (const TSharedPtr<const SunsetMoves::FMove> Parry = MoveBook->Find(FMath::RandBool() ? TEXT("Block_Left") : TEXT("Block_Right")); Parry.IsValid() && !Mine->Does()) Mine->Do(Parry, 0.07f, 0.4f, 1.3f, false, 0.2f);
	}
	if (Effects.IsValid()) Effects->Play(FSunsetBlasts::Thump, At, bGuards ? 0.55f : B.bSwingFoot ? 1.1f : 0.9f, bGuards ? 1.25f : FMath::FRandRange(0.88f, 1.05f));
	HurtMe(Hurts, To * (B.bSwingFoot ? 330.0 : 210.0), At, B.bSwingFoot ? SunsetHurt::Foot : SunsetHurt::Fist);
}
