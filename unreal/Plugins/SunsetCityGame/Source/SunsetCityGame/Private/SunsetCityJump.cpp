// Jumping (Space, or Cross): straight up, on the run, over a low wall, a fence, a bench or a car's bonnet with a hand on it, or up onto it if it
// is wide; and, on the move while aiming or ducking, a roll along the floor, or a dive into a roll when running (harder to hit while it lasts).
//
// The moves are motion-captured clips (unreal/tools/clip_to_move.py): Leap_Up, Leap_Run, Vault_Over, Roll_Front, Dive_Roll. The character's own
// movement does the going: a jump is a launch as strong as the clip's time in the air needs, a roll goes along as fast as the clip did, and going
// over something is a curve from here to the other side, worked out first (how high it is, how wide, whether there is room to land).
#include "SunsetCityDirector.h"
#include "SunsetCityBodyAnim.h"

#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace SunsetJump
{
	// how long each clip is off the floor, in seconds (as cut for the game)
	constexpr float LeapAir = 0.71f, DiveAir = 0.77f, VaultAir = 0.55f;
	// what can be gone over: how high its top is above the feet (cm)
	constexpr float LowestTop = 38.f, HighestTop = 135.f;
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
	if (!PC || !CM || !CM->IsMovingOnGround() || VaultTime >= 0.f || bBodyStill || Hostage.IsValid()) return;
	if (const USunsetBodyAnim* Now = BodyAnim()) if (Now->bWholeBody) return;          // (a kick, a landing: finished first)

	// which way: the way you are going, or are pushing the stick, else the way you face
	const FVector Vel = C->GetVelocity();
	const float Fast = float(Vel.Size2D());
	const FVector Pushed = CM->GetCurrentAcceleration().GetSafeNormal2D();
	const bool bGoing = Fast > 60.f || !Pushed.IsNearlyZero();
	FVector Way = Fast > 60.f ? Vel.GetSafeNormal2D() : !Pushed.IsNearlyZero() ? Pushed : C->GetActorForwardVector().GetSafeNormal2D();
	if (Way.IsNearlyZero()) Way = FVector(1.0, 0.0, 0.0);

	const float Gravity = FMath::Max(100.f, FMath::Abs(CM->GetGravityZ()));
	if ((bAiming || bDucking) && bGoing)
	{
		// away: a roll, or running, a dive into one
		const bool bDive = Fast > 430.f && !bDucking;
		const TCHAR* Which = bDive ? TEXT("Dive_Roll") : TEXT("Roll_Front");
		if (!PlayByName(Which, 1.f, false)) return;
		const TSharedPtr<const SunsetMoves::FMove> Roll = MoveBook->Find(Which);
		const float Lasts = Roll.IsValid() ? float(Roll->Length()) : 1.f;
		GoingName = Which;
		GoingTime = 0.f;
		GoingWay = Way;
		GoingKeep = bDive ? FMath::Min(Fast, 620.f) : 0.f;
		bRolling = true;
		Cooldown = FMath::Max(Cooldown, Lasts * 0.85f);
		MeleeCooldown = FMath::Max(MeleeCooldown, Lasts * 0.85f);
		PC->SetIgnoreMoveInput(true);          // (UpdateBody gives it back when the move is over)
		bBodyStill = true;
		if (bDive) C->LaunchCharacter(Way * GoingKeep + FVector(0.0, 0.0, Gravity * SunsetJump::DiveAir * 0.5f), true, true);
		return;
	}
	if (bDucking) return;
	if (StartVault(PC, C, Way)) return;

	// a jump: as strong as the clip's time in the air needs
	C->LaunchCharacter(FVector(Vel.X, Vel.Y, Gravity * SunsetJump::LeapAir * 0.5f), true, true);
	PlayByName(Fast > 250.f ? TEXT("Leap_Run") : TEXT("Leap_Up"), 1.f, true);
}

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
	if (Over.bStartPenetrating || Top < SunsetJump::LowestTop || Top > SunsetJump::HighestTop) return false;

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
	if (PlayByName(TEXT("Vault_Over"), SunsetJump::VaultAir / VaultLong, false)) { PC->SetIgnoreMoveInput(true); bBodyStill = true; }
	Cooldown = FMath::Max(Cooldown, VaultLong);
	Rumble(0.2f, 0.08f, false);
	return true;
}

// Every frame: over the thing, or along with the roll.
void ASunsetCityDirector::UpdateGoing(float Dt)
{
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
	if (GoingName.IsEmpty()) { bRolling = false; return; }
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
