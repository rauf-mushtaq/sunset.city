// Jumping (Space, or Cross), falling and coming down again: straight up, on the run, off an edge; over a low wall, a fence, a bench or a car's bonnet
// with a hand on it, or up onto it if it is wide; and, on the move while aiming or ducking, a roll along the ground (from a run, a dive into one;
// harder to hit while it lasts).
//
// The jumps are Epic's own recordings, from the free Game Animation Sample: SunsetCityJumpLogic.h says which one, from where in it, and how to land.
// The character's own movement does the going. The key starts the recording, and its feet leaving the ground is the moment the character is
// launched; on the way down, how long it is until the ground is worked out along the curve they fly, and the landing begins so that its feet touch
// when these do. From higher up it goes deeper into the knees, or over the shoulder, or they do not stay on their feet. Without those recordings a
// jump is City Sample's own. Going over something is a curve from here to the other side, worked out first (how high it is, how wide, whether there
// is room to land).
#include "SunsetCityJump.h"
#include "SunsetCityBlast.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityDirector.h"
#include "SunsetCityHurtLogic.h"

#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace SunsetJumping
{
	// how long the way over something is off the floor, in the recording (seconds)
	constexpr float VaultAir = 0.55f;
	// what can be gone over: how high its top is above the feet (cm)
	constexpr float LowestTop = 38.f, HighestTop = 135.f;
	// how far ahead a fall is followed (seconds)
	constexpr float Farthest = 1.6f;

	double FeetOf(const ACharacter* C) { return C->GetActorLocation().Z - (C->GetCapsuleComponent() ? C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.0); }

	// How long until the feet touch the ground, going on as they do now (Farthest: not within that), and how fast it is going down then.
	float UntilGround(const ACharacter* C, float& Down)
	{
		Down = 0.f;
		const UCapsuleComponent* Cap = C->GetCapsuleComponent();
		const UCharacterMovementComponent* CM = C->GetCharacterMovement();
		const UWorld* W = C->GetWorld();
		if (!Cap || !CM || !W) return 0.f;
		if (CM->IsMovingOnGround()) return 0.f;
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius() * 0.9f, Cap->GetScaledCapsuleHalfHeight());
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetFalling), false, C);
		FVector At = C->GetActorLocation(), Goes = CM->Velocity;
		const double G = -FMath::Max(100.0, double(FMath::Abs(CM->GetGravityZ())));
		constexpr float Step = 0.05f;
		for (float T = 0.f; T < Farthest; T += Step)
		{
			const FVector Next = At + Goes * Step + FVector(0.0, 0.0, 0.5 * G * Step * Step);
			FHitResult Hit;
			if (Goes.Z < 0.0 && W->SweepSingleByChannel(Hit, At, Next, FQuat::Identity, ECC_Pawn, Shape, Q))
			{
				if (Hit.bStartPenetrating || Hit.ImpactNormal.Z > 0.6)
				{
					Down = float(-(Goes.Z + G * Step * Hit.Time));
					return T + Step * Hit.Time;
				}
				Goes.X = Goes.Y = 0.0;          // (a wall: down along it)
				Goes.Z += G * Step;
				At.Z = Next.Z;
				continue;
			}
			At = Next;
			Goes.Z += G * Step;
		}
		Down = float(-Goes.Z);
		return Farthest;
	}

	// The recordings of a kind: off, or onto, the left foot and the right one (or the one there is).
	void Kinds(const FSunsetMoveBook& Book, const FString& Group, TArray<TSharedPtr<const SunsetMoves::FMove>>& Out)
	{
		for (const TCHAR* Foot : { TEXT("_L"), TEXT("_R"), TEXT("_A") })
		{
			if (TSharedPtr<const SunsetMoves::FMove> M = Book.Find(Group + Foot); M.IsValid()) Out.Add(M);
		}
	}
	std::vector<const SunsetMoves::FMove*> Bare(const TArray<TSharedPtr<const SunsetMoves::FMove>>& From)
	{
		std::vector<const SunsetMoves::FMove*> Out;
		for (const TSharedPtr<const SunsetMoves::FMove>& M : From) Out.push_back(M.Get());
		return Out;
	}
	FString Text(const std::string& S) { return UTF8_TO_TCHAR(S.c_str()); }
}

// Where the player's feet are, each from its hip, and how fast they go: looked at every frame, to tell which recording fits them.
void FSunsetJumping::Look(const ACharacter* C, const SunsetMoves::FRig* Rig, float Dt)
{
	const USkeletalMeshComponent* M = C ? C->GetMesh() : nullptr;
	if (!M || !Rig || Dt <= 0.f) { bFeet = false; return; }
	const TArray<FTransform>& Bones = M->GetComponentSpaceTransforms();
	SunsetJump::FFeet Now;
	for (int32 K = 0; K < 2; ++K)
	{
		const int32 Foot = Rig->Bone[K ? SunsetMoves::FootR : SunsetMoves::FootL], Thigh = Rig->Bone[K ? SunsetMoves::ThighR : SunsetMoves::ThighL];
		if (!Bones.IsValidIndex(Foot) || !Bones.IsValidIndex(Thigh)) { bFeet = false; return; }
		const FVector P = (Bones[Foot].GetLocation() - Bones[Thigh].GetLocation()) / FMath::Max(10.0, Rig->LegLength);
		const SunsetMoves::FVec V = SunsetMoves::Make(P.X, P.Y, P.Z);
		Now.At[K] = SunsetMoves::Make(SunsetMoves::Dot(V, Rig->Fwd), SunsetMoves::Dot(V, Rig->Right), SunsetMoves::Dot(V, Rig->Up));
		if (bFeet) Now.Goes[K] = Feet.Goes[K] * 0.5 + (Now.At[K] - Feet.At[K]) * (0.5 / double(Dt));
	}
	Feet = Now;
	bFeet = true;
}

// One of the moves above, by its name. bUnder: the weapon's hold goes on over it (a gun stays up in a jump). True if it plays.
bool ASunsetCityDirector::PlayByName(const TCHAR* MoveName, float Rate, bool bUnder)
{
	if (!MoveBook.IsValid() || !bOnFoot) return false;
	const TSharedPtr<const SunsetMoves::FMove> Found = MoveBook->Find(MoveName);
	if (!Found.IsValid()) return false;
	USunsetBodyAnim* A = StartBody();
	if (!A) return false;
	A->PlayMove(Found, Rate, bUnder);
	return true;
}

void ASunsetCityDirector::JumpKey(APlayerController* PC)
{
	ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	UCharacterMovementComponent* CM = C ? C->GetCharacterMovement() : nullptr;
	if (!PC || !CM || !CM->IsMovingOnGround() || VaultTime >= 0.f || bBodyStill || Hostage.IsValid() || !Jumping.IsValid() || !MoveBook.IsValid()) return;
	FSunsetJumping& J = *Jumping;
	if (const USunsetBodyAnim* Now = BodyAnim())
	{
		if (Now->bWholeBody) return;          // (a kick: finished first)
		if (Now->Does() && !(J.Phase == FSunsetJumping::Down && J.bTouched && J.How != SunsetJump::Rolls && J.For > 0.15f)) return;
	}

	// which way: the way you are going, or are pushing the stick, else the way you face
	const FVector Vel = C->GetVelocity();
	const float Fast = float(Vel.Size2D());
	const FVector Pushed = CM->GetCurrentAcceleration().GetSafeNormal2D();
	const bool bGoing = Fast > 60.f || !Pushed.IsNearlyZero();
	FVector Way = Fast > 60.f ? Vel.GetSafeNormal2D() : !Pushed.IsNearlyZero() ? Pushed : C->GetActorForwardVector().GetSafeNormal2D();
	if (Way.IsNearlyZero()) Way = FVector(1.0, 0.0, 0.0);

	if ((bAiming || bDucking) && bGoing) { StartRoll(C, Way, Fast > 430.f && !bDucking); return; }
	if (bDucking) return;
	if (StartVault(PC, C, Way)) return;

	// a jump: with the feet as they are, off whichever fits; the character leaves the ground when the recording does (UpdateJump)
	const float Speed = bGoing ? FMath::Max(Fast, 160.f) : 0.f;
	const SunsetJump::EGo Go = SunsetJump::GoOf(Speed);
	TArray<TSharedPtr<const SunsetMoves::FMove>> Some;
	SunsetJumping::Kinds(*MoveBook, FString(TEXT("Leap_")) + UTF8_TO_TCHAR(SunsetJump::NameOf(Go)), Some);
	USunsetBodyAnim* A = Some.Num() > 0 ? StartBody() : nullptr;
	const double High = SunsetJump::HighOf(Speed);
	J.Reset();
	J.Way = Way;
	J.Push = float(SunsetJump::PushFor(High, FMath::Abs(CM->GetGravityZ())));
	J.Along = Speed;
	J.Rate = float(SunsetJump::RateFor(High));
	const SunsetJump::FEntry E = A && J.bFeet ? SunsetJump::Begin(SunsetJumping::Bare(Some), J.Feet) : SunsetJump::FEntry();
	if (E.Which < 0)
	{
		C->LaunchCharacter(FVector(Way.X * J.Along, Way.Y * J.Along, J.Push), true, true);          // (City Sample's own way through the air)
		return;
	}
	J.Phase = FSunsetJumping::Pushes;
	J.Go = Go;
	J.Off = float(Some[E.Which]->Blows.empty() ? 0.0 : Some[E.Which]->Blows.front());
	A->Do(Some[E.Which], 0.1f, float(E.At), 1.15f, true, 0.25f, Weapon == 0);          // (with something in hand, the arms keep it as they do)
	if (Effects.IsValid()) Effects->Play(FSunsetBlasts::Swish, C->GetActorLocation(), 0.12f, 0.8f);
}

// Down over the shoulder and up again, along Way; at a run, a dive into it.
void ASunsetCityDirector::StartRoll(ACharacter* C, const FVector& Way, bool bDive)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	UCharacterMovementComponent* CM = C->GetCharacterMovement();
	TArray<TSharedPtr<const SunsetMoves::FMove>> Some;
	SunsetJumping::Kinds(*MoveBook, TEXT("LandRoll"), Some);
	USunsetBodyAnim* A = Some.Num() > 0 ? StartBody() : nullptr;
	if (!A || !Jumping.IsValid() || !Jumping->bFeet)
	{
		// (without Epic's recordings: the plugin's own)
		const TCHAR* Which = bDive ? TEXT("Dive_Roll") : TEXT("Roll_Front");
		if (!PlayByName(Which, 1.f, false)) return;
		const TSharedPtr<const SunsetMoves::FMove> Roll = MoveBook->Find(Which);
		const float Lasts = Roll.IsValid() ? float(Roll->Length()) : 1.f, Fast = float(C->GetVelocity().Size2D());
		GoingName = Which;
		GoingTime = 0.f;
		GoingWay = Way;
		GoingKeep = bDive ? FMath::Min(Fast, 620.f) : 0.f;
		bRolling = true;
		Cooldown = FMath::Max(Cooldown, Lasts * 0.85f);
		MeleeCooldown = FMath::Max(MeleeCooldown, Lasts * 0.85f);
		PC->SetIgnoreMoveInput(true);          // (UpdateBody gives it back when the move is over)
		bBodyStill = true;
		if (bDive) C->LaunchCharacter(Way * GoingKeep + FVector(0.0, 0.0, FMath::Abs(CM->GetGravityZ()) * 0.385), true, true);
		return;
	}
	FSunsetJumping& J = *Jumping;
	const SunsetJump::FEntry E = SunsetJump::Meet(SunsetJumping::Bare(Some), J.Feet, bDive ? 0.26 : 0.05);
	const TSharedPtr<const SunsetMoves::FMove> Roll = Some[FMath::Max(0, E.Which)];
	J.Reset();
	J.Phase = FSunsetJumping::Down;
	J.How = SunsetJump::Rolls;
	J.Go = SunsetJump::Run;
	J.Way = Way;
	J.Along = FMath::Max(float(C->GetVelocity().Size2D()), 320.f);
	J.Touch = float(Roll->Blows.empty() ? 0.3 : Roll->Blows.front());
	J.bAsked = true;
	A->Do(Roll, bDive ? 0.12f : 0.15f, float(E.At), 1.1f, false, 0.3f, true);
	bRolling = true;
	Cooldown = FMath::Max(Cooldown, 0.9f);
	MeleeCooldown = FMath::Max(MeleeCooldown, 0.9f);
	if (bDive)
	{
		C->LaunchCharacter(Way * J.Along + FVector(0.0, 0.0, FMath::Abs(CM->GetGravityZ()) * 0.15), true, true);
		J.Launched = 0.f;
	}
	else J.bTouched = true;
	if (Effects.IsValid()) Effects->Play(FSunsetBlasts::Swish, C->GetActorLocation(), 0.2f, 0.7f);
}

// Every frame: off the ground when the recording is, through the air, and down again.
void ASunsetCityDirector::UpdateJump(float Dt)
{
	if (!Jumping.IsValid()) Jumping = MakeShared<FSunsetJumping>();
	FSunsetJumping& J = *Jumping;
	ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	UCharacterMovementComponent* CM = C ? C->GetCharacterMovement() : nullptr;
	if (!CM || !bOnFoot || bOtherPawn || !MoveBook.IsValid() || CustodyKind != 0 || VaultTime >= 0.f || PlayerDown() || TravelPhase != 0)
	{
		if (J.Phase != FSunsetJumping::Nothing) { J.Reset(); bRolling = false; }
		J.bFeet = false;
		return;
	}
	const TSharedPtr<const SunsetMoves::FRig> Rig = MoveBook->RigFor(C->GetMesh() ? C->GetMesh()->GetSkeletalMeshAsset() : nullptr);
	J.Look(C, Rig.Get(), Dt);
	J.For += Dt;
	J.Launched += Dt;
	const double Feet = SunsetJumping::FeetOf(C);
	const float Speed = float(CM->Velocity.Size2D());
	const FVector Pushed = CM->GetCurrentAcceleration().GetSafeNormal2D();
	USunsetBodyAnim* A = BodyAnim();
	// (something else has the body now: a blow, a fall)
	if (J.Phase != FSunsetJumping::Nothing && J.Phase != FSunsetJumping::Falls && (!A || !(A->Does(TEXT("Leap")) || A->Does(TEXT("Off")) || A->Does(TEXT("Falling"))
		|| (A->Does() && FString(UTF8_TO_TCHAR(A->Doing->Name.c_str())).StartsWith(TEXT("Land"))))))
	{
		const bool bInAir = CM->IsFalling();
		const double Highest = J.Highest;
		J.Reset();
		bRolling = false;
		if (bInAir) { J.Phase = FSunsetJumping::Falls; J.Highest = Highest; }
	}

	if (J.Phase == FSunsetJumping::Nothing)
	{
		J.Highest = Feet;
		if (!CM->IsFalling()) return;
		// off an edge (or put somewhere in the air): nothing for a kerb
		float Down = 0.f;
		const float In = SunsetJumping::UntilGround(C, Down);
		J.Reset();
		J.Highest = Feet;
		J.Phase = FSunsetJumping::Falls;
		if (In < 0.3f || (A && (A->bWholeBody || A->Does()))) return;
		TArray<TSharedPtr<const SunsetMoves::FMove>> Some;
		if (Speed > 90.f && CM->Velocity.Z < 60.0) SunsetJumping::Kinds(*MoveBook, Speed > 300.f ? TEXT("Off_Run") : TEXT("Off_Walk"), Some);
		if (Some.Num() == 0) if (const TSharedPtr<const SunsetMoves::FMove> Loop = MoveBook->Find(TEXT("Falling_Loop")); Loop.IsValid()) Some.Add(Loop);
		if (Some.Num() == 0 || !J.bFeet || !(A = StartBody())) return;
		const SunsetJump::FEntry E = SunsetJump::Meet(SunsetJumping::Bare(Some), J.Feet, 0.0);
		A->Do(Some[FMath::Max(0, E.Which)], 0.2f, Some[0]->bLoop ? 0.f : 0.05f, 1.f, true, 0.25f, Weapon == 0);
		J.Phase = FSunsetJumping::Flies;
		J.Way = Speed > 60.f ? CM->Velocity.GetSafeNormal2D() : C->GetActorForwardVector();
		return;
	}

	if (J.Phase == FSunsetJumping::Pushes)
	{
		J.Highest = Feet;
		if (A->DoingAt < J.Off && !CM->IsFalling()) return;
		// now
		const FVector Goes = Speed > 60.f ? CM->Velocity.GetSafeNormal2D() * FMath::Max(Speed, J.Along * 0.9f) : J.Way * J.Along;
		C->LaunchCharacter(FVector(Goes.X, Goes.Y, J.Push), true, true);
		J.Launched = 0.f;
		A->DoingRate = J.Rate;
		J.Phase = FSunsetJumping::Flies;
		J.For = 0.f;
		if (Effects.IsValid()) Effects->Play(FSunsetBlasts::Landed, C->GetActorLocation() - FVector(0, 0, 85), 0.16f, 1.25f);
		return;
	}

	J.Highest = FMath::Max(J.Highest, Feet);
	if (!J.bTouched && CM->IsMovingOnGround() && J.Launched < 0.07f) return;          // (sent off, but not off yet)
	float DownBy = 0.f;
	const bool bOnIt = CM->IsMovingOnGround();
	const float In = bOnIt ? 0.f : J.bTouched ? 1.f : SunsetJumping::UntilGround(C, DownBy);
	if (!bOnIt && In < SunsetJumping::Farthest) J.DownBy = DownBy;

	if (J.Phase == FSunsetJumping::Falls)
	{
		// (nothing of ours on the body: only how high it was, for when it ends)
		if (bOnIt) { const double High = J.Highest - Feet; J.Reset(); ComeDown(C, High, false); return; }
		if (In > 0.45f && J.For > 0.15f && !(A && (A->bWholeBody || A->Does())))
		{
			if (const TSharedPtr<const SunsetMoves::FMove> Loop = MoveBook->Find(TEXT("Falling_Loop")); Loop.IsValid() && (A = StartBody()) != nullptr)
			{
				A->Do(Loop, 0.3f, 0.f, 1.f, true, 0.25f, Weapon == 0);
				J.Phase = FSunsetJumping::Flies;
				J.Way = C->GetActorForwardVector();
			}
		}
		return;
	}

	if (J.Phase == FSunsetJumping::Flies)
	{
		if (In > float(SunsetJump::Before) && !bOnIt)
		{
			// (a long way down: the jump's own recording is over)
			if (!A->Doing->bLoop && A->DoingLeft() < 0.12f)
			{
				if (const TSharedPtr<const SunsetMoves::FMove> Loop = MoveBook->Find(TEXT("Falling_Loop")); Loop.IsValid()) A->Do(Loop, 0.3f, 0.f, 1.f, true, 0.25f, Weapon == 0);
			}
			return;
		}
		// down: how, and with which foot
		J.How = SunsetJump::LandsHow(J.DownBy, Speed, FVector::DotProduct(Pushed, J.Way) > 0.4, unsigned(FMath::Rand()));
		J.Go = SunsetJump::GoOf(Speed);
		TArray<TSharedPtr<const SunsetMoves::FMove>> Some;
		if (J.How != SunsetJump::Drops)
		{
			for (const std::string& Name : SunsetJump::LandNames(J.How, Speed))
			{
				SunsetJumping::Kinds(*MoveBook, SunsetJumping::Text(Name), Some);
				if (Some.Num() > 0) break;
			}
		}
		J.Phase = FSunsetJumping::Down;
		J.For = 0.f;
		if (const SunsetJump::FEntry E = J.bFeet ? SunsetJump::Meet(SunsetJumping::Bare(Some), J.Feet, In) : SunsetJump::FEntry(); E.Which >= 0)
		{
			const TSharedPtr<const SunsetMoves::FMove> Land = Some[E.Which];
			J.Touch = float(Land->Blows.empty() ? 0.0 : Land->Blows.front());
			const bool bRolls = J.How == SunsetJump::Rolls;
			A->Do(Land, bOnIt ? 0.08f : 0.12f, float(E.At), float(SunsetJump::MeetRate(J.Touch - E.At, In)), false, 0.3f, bRolls || Weapon == 0);
			if (bRolls) { bRolling = true; Cooldown = FMath::Max(Cooldown, 0.9f); MeleeCooldown = FMath::Max(MeleeCooldown, 0.9f); }
		}
	}

	// coming down
	if (!J.bTouched)
	{
		if (!bOnIt)
		{
			A->DoingRate = float(SunsetJump::MeetRate(J.Touch - A->DoingAt, In));
			return;
		}
		J.bTouched = true;
		J.For = 0.f;
		A->DoingAt = FMath::Max(A->DoingAt, J.Touch - 0.02f);
		A->DoingRate = J.How == SunsetJump::Rolls ? 1.05f : float(SunsetJump::GoOnRate(J.Go, Speed));
		if (!J.bAsked && !ComeDown(C, J.Highest - Feet, J.How == SunsetJump::Rolls)) { J.Reset(); bRolling = false; return; }
	}
	const float Since = A->DoingAt - J.Touch;
	const bool bPushing = !Pushed.IsNearlyZero();
	if (J.How == SunsetJump::Rolls)
	{
		// along with it
		const double Goes = FMath::Max(SunsetMoves::TravelRate(*A->Doing, A->DoingAt) * (Rig.IsValid() ? Rig->LegLength : 85.0) * A->DoingRate, 60.0) * 1.08;
		CM->Velocity.X = J.Way.X * Goes;
		CM->Velocity.Y = J.Way.Y * Goes;
		C->SetActorRotation(FMath::RInterpTo(C->GetActorRotation(), FRotator(0.0, J.Way.Rotation().Yaw, 0.0), Dt, 14.f));
		bRolling = Since < 0.75f;
	}
	else if (J.How == SunsetJump::Hard && J.Go == SunsetJump::Stand && Since < 0.42f) CM->Velocity *= FMath::Exp(-14.f * Dt);          // (deep in the knees: no going anywhere yet)
	if (CM->IsFalling() && Since > 0.12f && !bRolling) { A->Undo(0.2f); J.Reset(); return; }          // (straight off the next edge)
	if (Since >= float(SunsetJump::KeepsFor(J.How, J.Go, bPushing)))
	{
		A->Undo(J.How == SunsetJump::Rolls || J.How == SunsetJump::Trips ? 0.35f : bPushing && J.Go == SunsetJump::Stand ? 0.18f : 0.28f);
		J.Reset();
		bRolling = false;
	}
}

// On the ground again, from High cm: the sound of it, and what it does to you. False if you do not stay on your feet.
bool ASunsetCityDirector::ComeDown(ACharacter* C, double High, bool bRolled)
{
	if (High < 25.0) return true;
	const float Hard = FMath::Clamp(float(High) / 450.f, 0.08f, 1.f);
	if (Effects.IsValid()) Effects->Play(FSunsetBlasts::Landed, C->GetActorLocation() - FVector(0, 0, 85), 0.22f + 0.5f * Hard, FMath::FRandRange(1.05f, 1.15f) - 0.25f * Hard);
	Rumble(0.12f + 0.6f * Hard, 0.08f + 0.12f * Hard, High > 200.0);
	const float Hurts = float(SunsetHurt::DropHurts(High)) * (bRolled ? 0.4f : 1.f);
	if (Hurts < 1.f) return true;
	const FVector Goes = C->GetVelocity();
	HurtMe(Hurts, Goes.Size2D() > 60.0 ? FVector(Goes.X, Goes.Y, 0.0) * 0.7 : C->GetActorForwardVector() * 60.0, C->GetActorLocation() - FVector(0, 0, 80), SunsetHurt::Drop);
	return Hurts < 20.f && Health > 0.f;
}

// Whether a jump, a fall or a landing has the body (it still turns to where the camera looks, with a gun aimed; not in a roll).
bool ASunsetCityDirector::InJump() const { return Jumping.IsValid() && Jumping->Phase != FSunsetJumping::Nothing && Jumping->Phase != FSunsetJumping::Falls && !bRolling; }

// Something low in the way: over it, or up onto it if it is wide. False if there is nothing to go over (or no room to land).
bool ASunsetCityDirector::StartVault(APlayerController* PC, ACharacter* C, const FVector& Way)
{
	const UCapsuleComponent* Cap = C->GetCapsuleComponent();
	UCharacterMovementComponent* CM = C->GetCharacterMovement();
	if (!Cap || !CM) return false;
	const float Half = Cap->GetScaledCapsuleHalfHeight(), Round = Cap->GetScaledCapsuleRadius();
	const FVector Here = C->GetActorLocation();
	const double Feet = Here.Z - Half;
	const float Fast = float(C->GetVelocity().Size2D());
	const float Reach = Round + 60.f + FMath::Min(90.f, Fast * 0.2f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetVault), false, C);
	Q.AddIgnoredActor(this);
	const UWorld* W = GetWorld();
	auto Out = [&](double Along, double Up) { return FVector(Here.X + Way.X * Along, Here.Y + Way.Y * Along, Feet + Up); };

	// its face: the nearest thing at the shins, the knees or the hips; nothing at the head
	FHitResult Face;
	bool bFace = false;
	for (const double Up : { 35.0, 60.0, 90.0 })
	{
		FHitResult H;
		if (W->LineTraceSingleByChannel(H, Out(0.0, Up), Out(Reach, Up), ECC_Pawn, Q) && (!bFace || H.Distance < Face.Distance)) { Face = H; bFace = true; }
	}
	if (!bFace || Face.bStartPenetrating || Face.ImpactNormal.Z > 0.5) return false;          // (nothing, or a slope)
	if (FVector::DotProduct(Face.ImpactNormal.GetSafeNormal2D(), Way) > -0.5) return false;          // (only brushed past)
	const AActor* Thing = Face.GetActor();
	if (Thing && (IsPerson(Thing) || Thing->GetVelocity().Size() > 100.0)) return false;          // (a person, or a car on the move)
	FHitResult Head;
	if (W->LineTraceSingleByChannel(Head, Out(0.0, 155.0), Out(Reach + 40.0, 155.0), ECC_Pawn, Q)) return false;          // (too high: a wall)

	// how high its top is, just past its face
	FHitResult Over;
	if (!W->LineTraceSingleByChannel(Over, Out(Face.Distance + 12.0, 155.0), Out(Face.Distance + 12.0, 20.0), ECC_Pawn, Q)) return false;
	const double Top = Over.ImpactPoint.Z - Feet;
	if (Over.bStartPenetrating || Top < SunsetJumping::LowestTop || Top > SunsetJumping::HighestTop) return false;

	// the other side: where the ground falls away again; none within a metre and a half, up onto it
	double Far = -1.0, Land = Top;
	for (double Past = 30.0; Past <= 150.0; Past += 20.0)
	{
		FHitResult H;
		const bool bGround = W->LineTraceSingleByChannel(H, Out(Face.Distance + Past, Top + 60.0), Out(Face.Distance + Past, -300.0), ECC_Pawn, Q);
		if (bGround && H.bStartPenetrating) return false;          // (something else behind it)
		if (bGround && H.ImpactPoint.Z - Feet > Top - 30.0) continue;
		if (!bGround) return false;          // (nothing at all to come down on)
		Far = Past;
		Land = H.ImpactPoint.Z - Feet;
		break;
	}
	const double LandAt = Face.Distance + (Far > 0.0 ? Far + Round + 15.0 : Round + 25.0);
	if (Far > 0.0)
	{
		FHitResult H;
		if (!W->LineTraceSingleByChannel(H, Out(LandAt, Top + 60.0), Out(LandAt, -300.0), ECC_Pawn, Q) || H.bStartPenetrating) return false;
		Land = H.ImpactPoint.Z - Feet;
	}
	Land = FMath::Max(Land, -40.0);          // (further down than that: let go there, and fall the rest)
	const FVector To = Out(LandAt, Land + Half + 4.0);
	if (W->OverlapBlockingTestByChannel(To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Round * 0.9f, FMath::Max(Round, Half - 4.f)), Q)) return false;
	// and nothing over it on the way
	FHitResult Between;
	if (W->SweepSingleByChannel(Between, Out(0.0, Top + 60.0), Out(LandAt, Top + 60.0), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(20.f), Q)) return false;

	// the curve: high enough for the drawn-up feet to clear its front and back edges
	double Rise = 15.0;
	for (const double Edge : { double(Face.Distance), double(Face.Distance) + FMath::Max(Far, 20.0) })
	{
		const double A = FMath::Clamp(Edge / LandAt, 0.2, 0.8);
		Rise = FMath::Max(Rise, (Top - 40.0 - Land * A) / (4.0 * A * (1.0 - A)));
	}
	VaultFrom = Here;
	VaultTo = To;
	VaultRise = float(FMath::Min(Rise, 140.0));
	VaultLong = FMath::Clamp(float(LandAt) / 340.f, 0.5f, 0.8f);
	VaultTime = 0.f;
	VaultWho = C;
	GoingWay = Way;
	CM->StopMovementImmediately();
	CM->SetMovementMode(MOVE_None);
	if (PlayByName(TEXT("Vault_Over"), SunsetJumping::VaultAir / VaultLong, false)) { PC->SetIgnoreMoveInput(true); bBodyStill = true; }
	Cooldown = FMath::Max(Cooldown, VaultLong);
	Rumble(0.2f, 0.08f, false);
	return true;
}

// Every frame: over the thing, or along with the roll.
void ASunsetCityDirector::UpdateGoing(float Dt)
{
	UpdateJump(Dt);
	if (VaultTime >= 0.f)
	{
		ACharacter* V = VaultWho.Get();
		UCharacterMovementComponent* CM = V ? V->GetCharacterMovement() : nullptr;
		if (!CM || V != PlayerPawn.Get() || !bOnFoot || CustodyKind != 0)
		{
			if (CM && CM->MovementMode == MOVE_None && CustodyKind == 0) CM->SetMovementMode(MOVE_Falling);
			VaultTime = -1.f;
		}
		else
		{
			VaultTime = FMath::Min(VaultTime + Dt, VaultLong);
			const float A = VaultTime / FMath::Max(0.1f, VaultLong);
			FVector At = FMath::Lerp(VaultFrom, VaultTo, double(A));
			At.Z += double(VaultRise * 4.f * A * (1.f - A));
			V->SetActorLocation(At, false);
			V->SetActorRotation(FRotator(0.0, GoingWay.Rotation().Yaw, 0.0));
			if (A >= 1.f)
			{
				CM->SetMovementMode(MOVE_Falling);          // (it finds the floor under its feet itself, or falls to it)
				CM->Velocity = GoingWay * 260.0;
				VaultTime = -1.f;
			}
		}
	}
	if (GoingName.IsEmpty()) return;
	GoingTime += Dt;
	ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	UCharacterMovementComponent* CM = C ? C->GetCharacterMovement() : nullptr;
	const USunsetBodyAnim* A = BodyAnim();
	const TSharedPtr<const SunsetMoves::FMove> Roll = MoveBook.IsValid() ? MoveBook->Find(GoingName) : TSharedPtr<const SunsetMoves::FMove>();
	if (!CM || !A || !A->bWholeBody || !A->Rig.IsValid() || !Roll.IsValid() || CustodyKind != 0 || GoingTime >= float(Roll->Length()))
	{
		GoingName.Empty();
		bRolling = false;
		return;
	}
	bRolling = GoingTime < float(Roll->Length()) * 0.75f;
	// as fast as the clip went (a little more on the floor, for what the floor takes off each frame); a dive keeps the speed it left the floor with
	float Along = float(SunsetMoves::TravelRate(*Roll, double(GoingTime)) * A->Rig->LegLength);
	Along = CM->IsFalling() ? FMath::Max(Along, GoingKeep) : Along * 1.2f;
	CM->Velocity.X = GoingWay.X * Along;
	CM->Velocity.Y = GoingWay.Y * Along;
	C->SetActorRotation(FRotator(0.0, GoingWay.Rotation().Yaw, 0.0));
}
