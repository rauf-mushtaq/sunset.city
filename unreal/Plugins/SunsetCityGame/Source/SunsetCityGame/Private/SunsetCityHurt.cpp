// Being hurt: a jolt, a fall, a body that goes limp and is thrown, lying there, and getting up again; for you, the police, the people in the rooms and
// everyone in the street. What happens is decided in SunsetCityHurtLogic.h, by what hit them, how hard and from which side.
//
// The jolts and the falls are recorded from real people (the plugin's Moves folder; Saved\SunsetCity\Moves for Epic's). A body that goes limp is
// handed to the engine's physics with the speed each part of it had, so a fall runs on into the road without a break; when it lies still, it is
// taken back from exactly how it lies: off their back or off their face, by the recording that fits.
#include "SunsetCityHurt.h"
#include "SunsetCityDirector.h"
#include "SunsetCityBlast.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityGunModel.h"
#include "SunsetCityMass.h"
#include "SunsetCityPeople.h"

#include "Animation/AnimInstance.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"

static TAutoConsoleVariable<int32> CVarScStandIns(TEXT("sc.StandIns"), 16, TEXT("The most people of the street the game takes over at once, once they are hurt or in a fight (0: none, they only fall)."));
static TAutoConsoleVariable<int32> CVarScPanic(TEXT("sc.Panic"), 1, TEXT("The people in the street run from shots and explosions (1), or not (0)."));

namespace SunsetHurtGame
{
	using SunsetHurt::EHow;

	// The first of these that is there: a move by its name, or any one of a group.
	TSharedPtr<const SunsetMoves::FMove> Among(const FSunsetMoveBook& Book, const std::vector<std::string>& Names)
	{
		for (const std::string& Each : Names)
		{
			const FString Name = UTF8_TO_TCHAR(Each.c_str());
			if (const TSharedPtr<const SunsetMoves::FMove> One = Book.Find(Name); One.IsValid()) return One;
			if (const TArray<TSharedPtr<const SunsetMoves::FMove>>* Some = Book.Groups.Find(Name); Some && Some->Num() > 0) return (*Some)[FMath::RandRange(0, Some->Num() - 1)];
		}
		return nullptr;
	}

	FQuat Turn(const SunsetMoves::FRot& Q) { return FQuat(Q.X, Q.Y, Q.Z, Q.W); }
	FVector Point(const SunsetMoves::FVec& V) { return FVector(V.X, V.Y, V.Z); }

	// Turned (and moved) at once, with nothing to be seen of it: the body starts from where it was, and goes over into what comes next from there.
	void PutAt(ACharacter* C, FSunsetWhole* Whole, const FVector& To, double Yaw, float Over)
	{
		USkeletalMeshComponent* M = C->GetMesh();
		TArray<FTransform> Bones = M->GetComponentSpaceTransforms();
		const FTransform Was = M->GetComponentTransform();
		C->SetActorLocationAndRotation(To, FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
		if (!Whole) return;
		const FTransform Now = M->GetComponentTransform();
		for (FTransform& T : Bones) T = (T * Was).GetRelativeTransform(Now);
		Whole->Take(MoveTemp(Bones), Over);
	}

	// Along the ground by By, sliding along what is in the way.
	void Carry(ACharacter* C, const FVector& By)
	{
		UCharacterMovementComponent* CM = C->GetCharacterMovement();
		if (!CM || By.IsNearlyZero(0.001)) return;
		FHitResult Hit;
		CM->SafeMoveUpdatedComponent(By, C->GetActorQuat(), true, Hit);
		UMovementComponent* Slides = CM;          // (a character's own version of it is not open to others; the general one is, and calls it)
		if (Hit.IsValidBlockingHit()) Slides->SlideAlongSurface(By, 1.f - Hit.Time, Hit.Normal, Hit, false);
	}

	// How much of a push the whole body takes, and how much more the part that is hit.
	void Shares(int32 How, float& All, float& One)
	{
		switch (How)
		{
		case SunsetHurt::Shot: All = 0.3f; One = 0.9f; break;
		case SunsetHurt::Fist: All = 0.45f; One = 0.7f; break;
		case SunsetHurt::Foot: All = 0.55f; One = 0.7f; break;
		case SunsetHurt::Blade: All = 0.25f; One = 0.4f; break;
		default: All = 1.f; One = 0.f; break;
		}
	}

	// A limp body is pushed: all of it a little, where it is hit most; by a car, the legs from under it; by an explosion, over and over.
	void Shove(USkeletalMeshComponent* M, const FVector& Push, const FVector& At, int32 How)
	{
		float All = 1.f, One = 0.f;
		Shares(How, All, One);
		FBodyInstance* Nearest = nullptr;
		double Away = 1.e30, Low = 1.e30, High = -1.e30;
		for (FBodyInstance* Part : M->Bodies)
		{
			if (!Part || !Part->IsValidBodyInstance()) continue;
			const FVector Here = Part->GetUnrealWorldTransform().GetLocation();
			Low = FMath::Min(Low, Here.Z);
			High = FMath::Max(High, Here.Z);
			if (const double D = FVector::DistSquared(Here, At); D < Away) { Away = D; Nearest = Part; }
		}
		const FVector Axis = FVector::CrossProduct(FVector::UpVector, Push.GetSafeNormal2D()) + FMath::VRand() * 0.6;
		const float Tumble = How == SunsetHurt::Blast ? FMath::FRandRange(1.f, 3.5f) : How == SunsetHurt::Car ? FMath::FRandRange(-1.5f, 1.f) : 0.f;
		for (FBodyInstance* Part : M->Bodies)
		{
			if (!Part || !Part->IsValidBodyInstance()) continue;
			float Share = All + (Part == Nearest ? One : 0.f);
			if (How == SunsetHurt::Car && High - Low > 60.0)
			{
				const double Up = (Part->GetUnrealWorldTransform().GetLocation().Z - Low) / (High - Low);
				Share *= FMath::Lerp(1.12f, 0.82f, float(Up));
			}
			Part->AddImpulse(Push * Share, true);
			if (Tumble != 0.f) Part->SetAngularVelocityInRadians(Axis.GetSafeNormal() * Tumble, true);
		}
	}

	// Where the hips are, how far the belly points up (1 on their back, -1 on their face), and which way the head lies from them.
	bool HowTheyLie(const USkeletalMeshComponent* M, const SunsetMoves::FRig& Rig, FVector& Hips, double& BellyUp, FVector& ToHead)
	{
		const int32 P = Rig.Bone[SunsetMoves::Pelvis], C = Rig.Bone[SunsetMoves::Chest], H = Rig.Bone[SunsetMoves::Head];
		if (P < 0 || C < 0 || H < 0) return false;
		const auto Faces = [&](int32 Bone)
		{
			return M->GetBoneTransform(Bone).GetRotation().RotateVector(Turn(Rig.RefSpace[size_t(Bone)].R).UnrotateVector(Point(Rig.Fwd)));
		};
		Hips = M->GetBoneTransform(P).GetLocation();
		BellyUp = (Faces(P).Z + Faces(C).Z) * 0.5;
		ToHead = (M->GetBoneTransform(H).GetLocation() - Hips).GetSafeNormal2D();
		return true;
	}

	// The body taken back from the physics (as it lies), whoever it is stood at To, turned to Yaw.
	void TakeBack(FSunsetBody& B, ACharacter* C, USkeletalMeshComponent* M, FSunsetWhole* Whole, const FVector& To, double Yaw, float Over)
	{
		TArray<FTransform> Bones = M->GetComponentSpaceTransforms();
		const FTransform Was = M->GetComponentTransform();
		if (B.State == FSunsetBody::Limp)
		{
			M->SetAllBodiesSimulatePhysics(false);
			M->SetSimulatePhysics(false);
			M->SetAllBodiesPhysicsBlendWeight(0.f, false);
			M->SetCollisionProfileName(B.Profile);
			M->SetCollisionEnabled(ECollisionEnabled::Type(B.Touch));
			if (UCapsuleComponent* Cap = C->GetCapsuleComponent()) Cap->SetCollisionEnabled(ECollisionEnabled::Type(B.CapTouch));
		}
		C->SetActorLocationAndRotation(To, FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
		if (B.State == FSunsetBody::Limp)
		{
			if (M == C->GetMesh())
			{
				M->AttachToComponent(C->GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
				M->SetRelativeTransform(B.MeshPlace, false, nullptr, ETeleportType::TeleportPhysics);
			}
			if (UCharacterMovementComponent* CM = C->GetCharacterMovement()) { CM->StopMovementImmediately(); CM->SetMovementMode(MOVE_Walking); }
		}
		if (!Whole || Over <= 0.f) return;
		const FTransform Now = M->GetComponentTransform();
		for (FTransform& T : Bones) T = (T * Was).GetRelativeTransform(Now);
		Whole->Take(MoveTemp(Bones), Over);
	}
}

// ------------------------------------------------------------------------------------------------------------------------ whose body

FSunsetBody* ASunsetCityDirector::BodyFor(const AActor* Who, bool bMake)
{
	if (!Who || !Bodies.IsValid()) return nullptr;
	for (FSunsetBody& B : Bodies->All) if (B.Who.Get() == Who) return &B;
	ACharacter* C = bMake ? const_cast<ACharacter*>(Cast<ACharacter>(Who)) : nullptr;
	if (!C || !C->GetMesh()) return nullptr;
	FSunsetBody& B = Bodies->All.AddDefaulted_GetRef();
	B.Who = C;
	B.Own = GetTypeHash(C->GetFName());
	C->GetMesh()->AddTickPrerequisiteActor(this);          // (whatever is done to it here shows in the same frame)
	return &B;
}

FSunsetWhole* ASunsetCityDirector::WholeOf(const AActor* Who) const
{
	if (!Who) return nullptr;
	if (Who == PlayerPawn.Get()) return BodyAnim();
	return PersonAnim(Who);
}

bool ASunsetCityDirector::IsDown(const AActor* Who) const
{
	if (!Bodies.IsValid() || !Who) return false;
	for (const FSunsetBody& B : Bodies->All) if (B.Who.Get() == Who) return B.IsDown();
	return false;
}

// Someone of the crowd's place is taken by someone of ours who looks the same, in the same pose; from now on the game moves them. Whoever is ours
// already stays who they are. Null: it cannot be done (their looks do not fit the moves, or there are too many already).
ACharacter* ASunsetCityDirector::StandIn(ACharacter* Who)
{
	if (!Who || PersonAnim(Who) || Who == PlayerPawn.Get()) return Who;
	if (Who->IsHidden() || !Bodies.IsValid() || CVarScStandIns.GetValueOnGameThread() <= 0) return nullptr;
	USkeletalMeshComponent* Theirs = Who->GetMesh();
	USunsetLook* Look = Theirs ? CaptureLook(Who) : nullptr;
	if (!Look || !Look->bFits) return nullptr;
	TArray<FTransform> Pose = Theirs->GetComponentSpaceTransforms();
	const FTransform Was = Theirs->GetComponentTransform();
	const FVector Here = Who->GetActorLocation(), Going = Who->GetVelocity();
	const float Half = Who->GetCapsuleComponent() ? Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const uint32 Own = GetTypeHash(Who->GetFName());

	Who->SetActorEnableCollision(false);
	ACharacter* B = SpawnPerson(Here - FVector(0, 0, Half), float(Who->GetActorRotation().Yaw), Look, TEXT("SunsetStandIn"), true);
	if (!B) { Who->SetActorEnableCollision(true); return nullptr; }
	B->SetActorLocation(Here, false, nullptr, ETeleportType::TeleportPhysics);
	USkeletalMeshComponent* M = B->GetMesh();
	if (USunsetPersonAnim* Anim = PersonAnim(B))
	{
		Anim->StartAt = FMath::FRand();
		if (Pose.Num() == M->GetComponentSpaceTransforms().Num())
		{
			const FTransform Now = M->GetComponentTransform();
			for (FTransform& T : Pose) T = (T * Was).GetRelativeTransform(Now);
			Anim->Take(MoveTemp(Pose), 0.3f);
		}
	}
	if (UCharacterMovementComponent* CM = B->GetCharacterMovement()) { CM->Velocity = Going; CM->MaxWalkSpeed = FMath::Max(150.f, float(Going.Size2D())); }
	M->TickAnimation(0.f, false);          // (in that pose at once, its physics body too: they may go limp in this very frame)
	M->RefreshBoneTransforms();

	// the one of the crowd is gone
	Who->SetActorHiddenInGame(true);
	SunsetMass::LetGo(GetWorld(), Who);
	bool bKnown = false;
	for (FSunsetPerson& P : People) if (P.Actor.Get() == Who) { P.Actor = B; bKnown = true; }
	if (JobMark.Get() == Who) JobMark = B;
	if (!bKnown)
	{
		FSunsetPerson& P = PersonOf(B);
		P.bArmed = (Own % 9u) == 0u;          // (about one in nine carries a pistol: always the same people)
	}
	if (FSunsetBody* Mine = BodyFor(B, true)) { Mine->Own = Own; Mine->bStandIn = true; }

	// not too many of them: whoever is needed least goes
	int32 Count = 0, Least = -1;
	double LeastBy = -1.e30;
	for (int32 i = 0; i < Bodies->All.Num(); ++i)
	{
		const FSunsetBody& Each = Bodies->All[i];
		const ACharacter* C = Each.Who.Get();
		if (!Each.bStandIn || !C || C == B) continue;
		++Count;
		const double Away = FVector::Dist(C->GetActorLocation(), PlayerLoc);
		const double By = Away * (OnCamera(C->GetActorLocation()) ? 0.3 : 1.0) + (Each.IsDown() && !Each.bRises ? 1500.0 : 0.0) - (Each.Mind == SunsetHurt::Fights ? 3000.0 : 0.0);
		if (By > LeastBy) { LeastBy = By; Least = i; }
	}
	if (Count >= CVarScStandIns.GetValueOnGameThread() && Least >= 0) ForgetBody(Least);
	return B;
}

// Someone of the street who is not needed any more.
void ASunsetCityDirector::ForgetBody(int32 Index)
{
	if (!Bodies.IsValid() || !Bodies->All.IsValidIndex(Index)) return;
	ACharacter* C = Bodies->All[Index].Who.Get();
	const bool bStandIn = Bodies->All[Index].bStandIn;
	Bodies->All.RemoveAt(Index);
	if (!bStandIn || !C) return;
	for (int32 i = People.Num() - 1; i >= 0; --i) if (People[i].Actor.Get() == C) People.RemoveAt(i);
	C->Destroy();
}

// ------------------------------------------------------------------------------------------------------------------------ hurt

// Something has hurt someone: kept until this frame's are all in (UpdateBodies). HealthWas: before it.
void ASunsetCityDirector::React(ACharacter* Who, int32 How, float Damage, float HealthWas, const FVector& Push, const FVector& At, bool bDies, bool bOut)
{
	FSunsetBody* B = BodyFor(Who, true);
	if (!B) return;
	if (!B->bHit) { B->Damage = 0.f; B->HealthWas = HealthWas; B->Push = FVector::ZeroVector; B->bDies = false; }
	B->bHit = true;
	B->By = How;
	B->Damage += Damage;
	B->bDies |= bDies;
	B->bOut = bOut;
	B->At = At;
	const double Most = How == SunsetHurt::Shot ? FMath::Max(550.0, double(Push.Size())) : 1500.0;          // (eight pellets do not send anyone eight times as far)
	B->Push = (B->Push + Push).GetClampedToMaxSize(Most);
}

// A jolt over whatever they do.
void ASunsetCityDirector::Jolt(ACharacter* Who, const SunsetHurt::FHit& Hit)
{
	std::vector<std::string> Try;
	SunsetHurt::Jolts(Hit, Try);
	const TSharedPtr<const SunsetMoves::FMove> Move = MoveBook.IsValid() ? SunsetHurtGame::Among(*MoveBook, Try) : nullptr;
	if (!Move.IsValid()) return;
	if (Who == PlayerPawn.Get())
	{
		USunsetBodyAnim* A = StartBody();
		if (A && (Move->Mode == SunsetMoves::EMode::Added || (Move->Mode == SunsetMoves::EMode::Torso && !A->bWholeBody && !A->Does()))) A->PlayMove(Move, 1.f);
	}
	else if (USunsetPersonAnim* A = PersonAnim(Who)) A->PlayOnce(Move);
}

// What all of this moment's hits do to someone.
void ASunsetCityDirector::Decide(FSunsetBody& B)
{
	ACharacter* C = B.Who.Get();
	B.bHit = false;
	if (!C || !MoveBook.IsValid()) return;
	const bool bMe = C == PlayerPawn.Get();
	if (bMe && bOnFoot) StartBody();
	FSunsetWhole* Whole = WholeOf(C);
	++B.Throws;

	SunsetHurt::FHit H;
	const FVector Goes = C->GetActorTransform().InverseTransformVectorNoScale(B.Push);
	const double Half = C->GetCapsuleComponent() ? double(C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : 90.0;
	H.How = SunsetHurt::EHow(B.By);
	H.Side = SunsetHurt::SideOf(Goes.X, Goes.Y);
	H.Damage = double(B.Damage);
	H.Health = double(B.HealthWas);
	H.Speed = B.Push.Size();
	H.High = FMath::Clamp((B.At.Z - C->GetActorLocation().Z + Half) / (2.0 * Half), 0.0, 1.0);
	H.bDown = B.State == FSunsetBody::Limp || B.State == FSunsetBody::Lying;
	H.Dice = B.Own * 31u + uint32(B.Throws);
	SunsetHurt::FWhat What = SunsetHurt::WhatOf(H);
	if (B.bDies && !B.bOut) B.bRises = false;
	else if (B.bDies && H.bDown) B.Lies = FMath::FRandRange(12.f, 24.f);

	// down already
	USkeletalMeshComponent* M = SunsetCombat::BodyOf(C);
	if (B.State == FSunsetBody::Limp)
	{
		if (M) { B.bAsleep = false; M->WakeAllRigidBodies(); SunsetHurtGame::Shove(M, B.Push, B.At, B.By); }
		B.Still = 0.f;
		return;
	}
	if (B.State == FSunsetBody::Lying) { GoLimp(B); return; }
	if (B.State == FSunsetBody::Falling)
	{
		if (What.Does == SunsetHurt::Limps || B.bDies || H.Speed > 450.0) GoLimp(B);
		return;
	}
	B.Swing.Reset();
	B.bRises = !B.bDies || B.bOut;
	B.Lies = B.bDies && B.bOut ? FMath::FRandRange(12.f, 24.f) : float(What.Lies) * (bMe ? 0.45f : 1.f);
	B.Tries = 0;

	// (you are not knocked off your feet by every other punch)
	if (bMe && !B.bDies && What.Does != SunsetHurt::Flinches && (B.By == SunsetHurt::Fist || B.By == SunsetHurt::Foot || B.By == SunsetHurt::Shot)
		&& SunsetHurt::Roll(H.Dice, 9) < 0.5)
		What.Does = SunsetHurt::Flinches;
	if (What.Does == SunsetHurt::Flinches)
	{
		if (B.State == FSunsetBody::Rising) return;
		Jolt(C, H);
		if (Whole && B.Damage >= 12.f && (Whole->Does(TEXT("Swing")) || Whole->Does(TEXT("Boot")) || Whole->Does(TEXT("Guard")))) Whole->Undo(0.16f);          // (their own blow comes to nothing)
		if (bMe && B.Damage >= 12.f && Bodies->Mine.Move.IsValid()) { Bodies->Mine.Move.Reset(); }
		return;
	}
	if (Hostage.Get() == C) ReleaseHostage(true);
	if (bMe) { Bodies->Mine.Move.Reset(); if (Hostage.IsValid()) ReleaseHostage(false); }
	if (UCharacterMovementComponent* CM = C->GetCharacterMovement())
	{
		if (C->IsCrouched()) CM->UnCrouch(false);
		CM->StopMovementImmediately();
	}
	const TSharedPtr<const SunsetMoves::FMove> Move = What.Does == SunsetHurt::Limps || B.State == FSunsetBody::Rising ? nullptr : SunsetHurtGame::Among(*MoveBook, What.Try);
	const bool bPhysics = M && M->GetPhysicsAsset();
	if (Move.IsValid() && Whole)
	{
		// straight along the way they are sent
		const FVector Flat = B.Push.GetSafeNormal2D();
		double Yaw = C->GetActorRotation().Yaw;
		if (!Flat.IsNearlyZero())
		{
			const double Sent = Flat.Rotation().Yaw;
			Yaw = H.Side == SunsetHurt::Front ? Sent + 180.0 : H.Side == SunsetHurt::Back ? Sent : H.Side == SunsetHurt::Right ? Sent + 90.0 : Sent - 90.0;
		}
		SunsetHurtGame::PutAt(C, Whole, C->GetActorLocation(), Yaw, 0.14f);
		Whole->Do(Move, 0.14f, 0.f, 1.f, true, 0.25f);
		B.State = FSunsetBody::Falling;
		B.For = 0.f;
		B.LimpAt = bPhysics ? float(What.LimpAt) : -1.f;
		return;
	}
	if (bPhysics) { GoLimp(B); return; }
	// (nothing to go limp with: they fall as someone recorded does)
	if (const TSharedPtr<const SunsetMoves::FMove> Any = SunsetHurtGame::Among(*MoveBook, { "Fall_Back", "Fall" }); Any.IsValid() && Whole)
	{
		Whole->Do(Any, 0.14f, 0.f, 1.f, true, 0.25f);
		B.State = FSunsetBody::Falling;
		B.For = 0.f;
		B.LimpAt = -1.f;
	}
}

// ------------------------------------------------------------------------------------------------------------------------ limp

// The body is the physics' from here on: each part of it goes on with the speed it has, and the push that brought it down on top.
void ASunsetCityDirector::GoLimp(FSunsetBody& B)
{
	ACharacter* C = B.Who.Get();
	USkeletalMeshComponent* M = C ? SunsetCombat::BodyOf(C) : nullptr;
	if (!M || !M->GetPhysicsAsset() || B.State == FSunsetBody::Limp) return;
	const FVector Going = C->GetVelocity();
	if (UCharacterMovementComponent* CM = C->GetCharacterMovement()) { CM->StopMovementImmediately(); CM->DisableMovement(); }
	if (UCapsuleComponent* Cap = C->GetCapsuleComponent())
	{
		B.CapTouch = uint8(Cap->GetCollisionEnabled());
		Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	B.MeshPlace = M->GetRelativeTransform();
	B.Profile = M->GetCollisionProfileName();
	B.Touch = uint8(M->GetCollisionEnabled());
	M->SetCollisionProfileName(TEXT("Ragdoll"));
	M->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	M->SetAllBodiesSimulatePhysics(true);
	M->SetSimulatePhysics(true);
	// (and lets go of the capsule: that goes along with the body from now on, not the body with it. The engine does it by itself only for some bodies)
	if (M->GetAttachParent()) M->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	for (int32 i = 0; i < M->Bodies.Num(); ++i)
	{
		FBodyInstance* Part = M->Bodies[i];
		if (!Part || !Part->IsValidBodyInstance()) continue;
		const FTransform Bone = M->GetBoneTransform(int32(Part->InstanceBoneIndex));
		Part->SetBodyTransform(FTransform(Bone.GetRotation(), Bone.GetLocation()), ETeleportType::TeleportPhysics);
		FVector Speed = Going;
		if (B.Was.IsValidIndex(i) && B.WasDt > 0.001f) Speed = ((Bone.GetLocation() - B.Was[i]) / double(B.WasDt)).GetClampedToMaxSize(900.0);
		Part->SetLinearVelocity(Speed, false);
		Part->SetAngularVelocityInRadians(FVector::ZeroVector, false);
		Part->AngularDamping = 1.2f;
		Part->LinearDamping = 0.05f;
		Part->UpdateDampingProperties();
	}
	M->WakeAllRigidBodies();
	if (!B.Push.IsNearlyZero(1.0)) SunsetHurtGame::Shove(M, B.Push, B.At, B.By);
	B.Push = FVector::ZeroVector;
	B.State = FSunsetBody::Limp;
	B.For = 0.f;
	B.Still = 0.f;
	B.Speed = 0.0;
	B.bAsleep = false;
	// (what they had in their hand falls)
	if (!B.bRises) LetGunFall(C, B.Pistol);
}

// A limp body: whoever it is goes along with it (the camera, for you), until it lies still.
void ASunsetCityDirector::UpdateLimp(FSunsetBody& B, float Dt)
{
	ACharacter* C = B.Who.Get();
	USkeletalMeshComponent* M = SunsetCombat::BodyOf(C);
	const TSharedPtr<const SunsetMoves::FRig> Rig = M && MoveBook.IsValid() ? MoveBook->RigFor(M->GetSkeletalMeshAsset()) : nullptr;
	if (!M || !Rig.IsValid()) return;
	const int32 Pelvis = Rig->Bone[SunsetMoves::Pelvis];
	const FVector Hips = M->GetBoneTransform(Pelvis).GetLocation();
	FVector Going = FVector::ZeroVector;
	for (const FBodyInstance* Part : M->Bodies) if (Part && int32(Part->InstanceBoneIndex) == Pelvis) Going = Part->GetUnrealWorldVelocity();
	const double Speed = Going.Size();
	const bool bMe = C == PlayerPawn.Get();

	// the ground has them (heard, by how hard)
	if (B.For > 0.05f && B.Speed - Speed > 170.0 && Effects.IsValid())
	{
		const float Hard = FMath::Clamp(float(B.Speed - Speed) / 700.f, 0.25f, 1.2f);
		Effects->Play(FSunsetBlasts::Landed, Hips, Hard, FMath::FRandRange(0.75f, 0.95f));
		if (Hard > 0.6f) Effects->Play(FSunsetBlasts::Thump, Hips, Hard * 0.6f, FMath::FRandRange(0.6f, 0.8f));
		if (bMe) Rumble(0.4f + 0.5f * Hard, 0.15f, true);
	}
	B.Speed = Speed;

	// where they are, for everything else: over their hips, feet on the ground under them
	const double Half = C->GetCapsuleComponent() ? double(C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : 90.0;
	FHitResult Under;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetLimp), false, C);
	Q.AddIgnoredActor(this);
	double Z = FMath::Max(Hips.Z, C->GetActorLocation().Z - 400.0 * double(Dt));
	if (GetWorld()->LineTraceSingleByChannel(Under, Hips + FVector(0, 0, 30), Hips - FVector(0, 0, 320), ECC_Visibility, Q)) Z = FMath::Max(Under.ImpactPoint.Z + Half + 2.0, Hips.Z);
	const FVector Now = C->GetActorLocation(), To(Hips.X, Hips.Y, Z);
	C->SetActorLocation(FMath::VInterpTo(Now, To, Dt, 14.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (Hips.Z < PlayerLoc.Z - 30000.0 && B.bStandIn) { B.Unseen = 1000.f; return; }          // (through the ground)

	B.Still = Speed < 22.0 ? B.Still + Dt : 0.f;
	if (!B.bRises)
	{
		// dead: once it lies still, it costs nothing more
		if (!bMe && !B.bAsleep && B.Still > 2.5f) { B.bAsleep = true; M->PutAllRigidBodiesToSleep(); }
		return;
	}
	const bool bLong = B.Lies > 6.f;          // (out cold: they come to when you are not standing over them)
	if ((B.Still > B.Lies || (!bLong && B.For > B.Lies + 6.f)) && !(bLong && FVector::Dist(Hips, PlayerLoc) < 700.0)) GetUp(B);
}

// Up again, from however they lie: false if there is no room for it (they lie a little longer).
bool ASunsetCityDirector::GetUp(FSunsetBody& B)
{
	ACharacter* C = B.Who.Get();
	USkeletalMeshComponent* M = C ? C->GetMesh() : nullptr;
	FSunsetWhole* Whole = WholeOf(C);
	const TSharedPtr<const SunsetMoves::FRig> Rig = M && MoveBook.IsValid() ? MoveBook->RigFor(M->GetSkeletalMeshAsset()) : nullptr;
	FVector Hips, ToHead;
	double BellyUp = 1.0;
	if (!Whole || !Rig.IsValid() || !SunsetHurtGame::HowTheyLie(M, *Rig, Hips, BellyUp, ToHead)) { StandUpNow(C); return true; }
	const TSharedPtr<const SunsetMoves::FMove> Rise = SunsetHurtGame::Among(*MoveBook, BellyUp >= 0.0 ? std::vector<std::string>{ FMath::RandBool() ? "Rise_Back" : "Rise_Back2", "Rise_Back" }
		: std::vector<std::string>{ FMath::RandBool() ? "Rise_Front" : FMath::RandBool() ? "Rise_Front2" : "Rise_Front3", "Rise_Front" });
	if (!Rise.IsValid() || Rise->Frames.empty()) { StandUpNow(C); return true; }

	// the recording's own way of lying, laid along theirs
	double Its = 0.0;
	const SunsetMoves::FVec Head = SunsetMoves::LiesTo(Rise->Frames.front(), Its);
	const double Yaw = ToHead.IsNearlyZero() ? C->GetActorRotation().Yaw : ToHead.Rotation().Yaw - FMath::RadiansToDegrees(FMath::Atan2(Head.Y, Head.X));

	// where their hips are, on the ground, if there is room to stand up; else a step to one side
	UWorld* W = GetWorld();
	const UCapsuleComponent* Cap = C->GetCapsuleComponent();
	const float Half = Cap ? Cap->GetScaledCapsuleHalfHeight() : 90.f, Round = Cap ? Cap->GetScaledCapsuleRadius() : 34.f;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetGetUp), false, C);
	Q.AddIgnoredActor(this);
	FVector To = C->GetActorLocation();
	bool bRoom = false;
	for (int32 Try = 0; Try < 17 && !bRoom; ++Try)
	{
		const double Turned = double(Try) * 2.399963, Out = Try == 0 ? 0.0 : 18.0 + 4.5 * double(Try);
		const FVector Spot = Hips + FVector(FMath::Cos(Turned), FMath::Sin(Turned), 0.0) * Out;
		FHitResult Under;
		if (!W->LineTraceSingleByChannel(Under, Spot + FVector(0, 0, 45), Spot - FVector(0, 0, 220), ECC_Visibility, Q) || Under.bStartPenetrating || Under.ImpactNormal.Z < 0.6) continue;
		const FVector Stands = Under.ImpactPoint + FVector(0, 0, Half + 2.5f);
		if (W->OverlapBlockingTestByChannel(Stands + FVector(0, 0, 10), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Round * 0.8f, Half * 0.88f), Q)) continue;
		To = Stands;
		bRoom = true;
	}
	if (!bRoom && ++B.Tries < 6) { B.Lies = B.Still + 0.6f; B.For = FMath::Min(B.For, B.Lies + 5.f); return false; }

	const bool bMe = C == PlayerPawn.Get();
	SunsetHurtGame::TakeBack(B, C, M, Whole, To, Yaw, 0.45f);
	Whole->Do(Rise, 0.45f, 0.f, bMe ? 1.4f : FMath::FRandRange(1.f, 1.18f), false, 0.3f);
	B.State = FSunsetBody::Rising;
	B.For = 0.f;
	B.Was.Reset();
	for (FSunsetPerson& P : People) if (P.Actor.Get() == C && P.bDown) { P.bDown = false; P.Health = FMath::Max(P.Health, 35.f); }          // (they have come to)
	return true;
}

// On their feet this instant, whatever they were doing (behind a dark screen, or taken somewhere else).
void ASunsetCityDirector::StandUpNow(ACharacter* Who)
{
	FSunsetBody* B = BodyFor(Who);
	if (B && B->State != FSunsetBody::Up)
	{
		USkeletalMeshComponent* M = Who->GetMesh();
		FSunsetWhole* Whole = WholeOf(Who);
		if (M) SunsetHurtGame::TakeBack(*B, Who, M, Whole, Who->GetActorLocation(), Who->GetActorRotation().Yaw, 0.f);
		if (Whole) Whole->Undo(0.02f);
		B->State = FSunsetBody::Up;
		B->For = 0.f;
		B->bRises = true;
		B->bHit = false;
		B->Was.Reset();
	}
	if (Who && Who == PlayerPawn.Get()) StillMe(false);
}

bool ASunsetCityDirector::PlayerDown() const { return PlayerPawn.Get() && IsDown(PlayerPawn.Get()); }

// Your own walking, and City Sample's key for car doors, held off while you are down (or in the middle of a punch).
void ASunsetCityDirector::StillMe(bool bStill)
{
	if (!Bodies.IsValid() || Bodies->bHeld == bStill) return;
	Bodies->bHeld = bStill;
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC) return;
	PC->SetIgnoreMoveInput(bStill);
	if (UFunction* F = PC->FindFunction(TEXT("SetCanPerformInteractions")); F && F->ParmsSize == sizeof(bool))
	{
		bool bCan = !bStill;
		PC->ProcessEvent(F, &bCan);
	}
}

// A gun leaves the hand it was in and falls to the ground.
void ASunsetCityDirector::LetGunFall(ACharacter* Of, TSharedPtr<FSunsetGunModel>& Gun)
{
	USceneComponent* Root = Gun.IsValid() ? Gun->Root.Get() : nullptr;
	FSunsetBody* B = BodyFor(Of);
	if (!Root || !B) { Gun.Reset(); return; }
	UBoxComponent* Box = NewObject<UBoxComponent>(Of);
	Box->SetMobility(EComponentMobility::Movable);
	Box->InitBoxExtent(FVector(9.5, 1.5, 6.5));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionObjectType(ECC_PhysicsBody);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Box->SetCanEverAffectNavigation(false);
	const FQuat Way = Root->GetComponentQuat();
	Box->SetWorldLocationAndRotation(Root->GetComponentLocation() + Way.RotateVector(FVector(6.0, 0.0, 3.0)), Way);
	Box->RegisterComponent();
	Root->AttachToComponent(Box, FAttachmentTransformRules::KeepWorldTransform);
	Box->SetSimulatePhysics(true);
	Box->SetMassOverrideInKg(NAME_None, 1.f);
	Box->SetPhysicsLinearVelocity(Of->GetVelocity() + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 40.0));
	Box->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 220.0);
	B->Fallen = Gun;
	Gun.Reset();
}

// ------------------------------------------------------------------------------------------------------------------------ you

// You are hurt, by something that comes from somewhere (Push: the way it sends you, cm a second).
void ASunsetCityDirector::HurtMe(float Amount, const FVector& Push, const FVector& At, int32 How)
{
	if (SlowMo > 0.f || CustodyKind != 0) return;
	if (Armour > 0.f && How != SunsetHurt::Drop)
	{
		const float Soak = FMath::Min(Armour, Amount * 0.66f);          // (body armour takes two thirds of each hit while it lasts)
		Armour -= Soak;
		Amount -= Soak;
	}
	const float Was = Health;
	Health -= Amount;
	Rumble(0.35f + Amount * 0.04f, 0.18f, true);
	ACharacter* Me = bOnFoot && !bOtherPawn ? Cast<ACharacter>(PlayerPawn.Get()) : nullptr;
	// (a small one right after another is only felt)
	if (Me && (Health <= 0.f || Push.Size() > 500.0 || Amount > 18.f || (Amount >= 4.f && SinceHurt > 0.5f))) React(Me, How, Amount, Was, Push, At, Health <= 0.f);
	SinceHurt = 0.f;
	Hud.Hurt = 1.f;
	if (Health <= 0.f) Wasted();
}

// ... by something with no side to it: from the front.
void ASunsetCityDirector::Hurt(float Amount)
{
	const APawn* P = PlayerPawn.Get();
	HurtMe(Amount, P ? -P->GetActorForwardVector() * 200.0 : FVector::ZeroVector, PlayerEye - FVector(0, 0, 30), SunsetHurt::Shot);
}

// ------------------------------------------------------------------------------------------------------------------------ cars

// Whoever a car runs into goes over it, or under it, by how fast it is: the one you drive, and everyone else's.
void ASunsetCityDirector::UpdateCarHits(float Dt)
{
	if (!Bodies.IsValid() || InRoom >= 0 || Dt <= 0.f) return;
	UWorld* W = GetWorld();
	const double Now = W->GetTimeSeconds();
	Bodies->CarScan -= Dt;
	if (Bodies->CarScan <= 0.f)
	{
		Bodies->CarScan = 0.25f;
		for (auto It = Bodies->RunOver.CreateIterator(); It; ++It) if (!It.Key().IsValid() || Now - It.Value() > 5.0) It.RemoveCurrent();
		TArray<FOverlapResult> Near;
		FCollisionObjectQueryParams O;
		O.AddObjectTypesToQuery(ECC_Vehicle);
		O.AddObjectTypesToQuery(ECC_Pawn);
		O.AddObjectTypesToQuery(ECC_WorldDynamic);
		O.AddObjectTypesToQuery(ECC_PhysicsBody);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetCarScan), false, this);
		W->OverlapMultiByObjectType(Near, PlayerLoc, FQuat::Identity, O, FCollisionShape::MakeSphere(4500.f), Q);
		TSet<AActor*> Here;
		for (const FOverlapResult& R : Near) if (AActor* A = R.GetActor(); A && !Here.Contains(A) && IsCar(A)) Here.Add(A);
		if (bInCar && PlayerPawn.Get()) Here.Add(PlayerPawn.Get());
		Bodies->Cars.RemoveAll([&](const FSunsetNearCar& C) { return !C.Car.IsValid() || !Here.Contains(C.Car.Get()); });
		for (AActor* A : Here)
		{
			if (Bodies->Cars.ContainsByPredicate([A](const FSunsetNearCar& C) { return C.Car.Get() == A; })) continue;
			// (its body's own size; an ordinary car's, if that makes no sense)
			const FBoxSphereBounds Size = A->GetRootComponent() ? A->GetRootComponent()->CalcBounds(FTransform::Identity) : FBoxSphereBounds(ForceInit);
			const bool bSense = Size.BoxExtent.X > 120.0 && Size.BoxExtent.X < 700.0 && Size.BoxExtent.Y > 60.0 && Size.BoxExtent.Y < 190.0;
			FSunsetNearCar& C = Bodies->Cars.AddDefaulted_GetRef();
			C.Car = A;
			C.Mid = bSense ? Size.Origin : FVector(0, 0, 75);
			C.Half = bSense ? FVector(Size.BoxExtent.X, Size.BoxExtent.Y - 8.0, FMath::Clamp(Size.BoxExtent.Z, 50.0, 140.0)) : FVector(230, 88, 70);
			C.Last = A->GetActorLocation();
		}
	}

	for (FSunsetNearCar& Each : Bodies->Cars)
	{
		AActor* Car = Each.Car.Get();
		if (!Car) continue;
		const FVector At = Car->GetActorLocation();
		const FVector Moved = (At - Each.Last) / double(Dt);
		Each.Last = At;
		if (Each.bNew || Moved.Size() > 7000.0) { Each.bNew = false; Each.Vel = FVector::ZeroVector; continue; }
		Each.Vel = FMath::Lerp(Each.Vel, Moved, 0.5);
		const double Speed = Each.Vel.Size2D();
		if (Speed < 280.0) continue;
		const FTransform Place(Car->GetActorQuat(), At);
		const FVector Mid = Place.TransformPosition(Each.Mid) + Each.Vel * double(Dt) * 1.5;
		TArray<FOverlapResult> Met;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetCarHit), false, Car);
		Q.AddIgnoredActor(this);
		if (bInCar && PlayerPawn.Get()) Q.AddIgnoredActor(PlayerPawn.Get());
		W->OverlapMultiByObjectType(Met, Mid, Car->GetActorQuat(), FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(Each.Half + FVector(6.0, 0.0, 0.0)), Q);
		for (const FOverlapResult& R : Met)
		{
			ACharacter* Who = Cast<ACharacter>(R.GetActor());
			const bool bMe = Who && Who == PlayerPawn.Get();
			if (!Who || (!bMe && !IsPerson(Who)) || Who->IsHidden() || IsDown(Who) || Who == Hostage.Get()) continue;
			if (const double* When = Bodies->RunOver.Find(TWeakObjectPtr<AActor>(Who)); When && Now - *When < 1.0) continue;
			const FVector Off = Who->GetActorLocation() - Mid;
			const FVector Along = Each.Vel.GetSafeNormal2D();
			const FVector Towards = Each.Vel - Who->GetVelocity();
			const double Into = FVector::DotProduct(Towards, Off.GetSafeNormal2D());
			if (Into < 150.0) continue;          // (they walked into its side, or it is on its way past)
			Bodies->RunOver.Add(TWeakObjectPtr<AActor>(Who), Now);
			const float Hurts = float(SunsetHurt::CarHurts(Towards.Size2D()));
			const FVector Aside = (Off - Along * FVector::DotProduct(Off, Along)).GetSafeNormal2D();
			const FVector Push = Along * SunsetHurt::CarThrows(Speed) + Aside * Speed * 0.12 + FVector(0, 0, SunsetHurt::CarLifts(Speed));
			const FVector Bumper = Who->GetActorLocation() - FVector(0, 0, 35) - Along * 20.0;
			if (Effects.IsValid())
			{
				Effects->Play(FSunsetBlasts::Thump, Bumper, FMath::Clamp(float(Speed) / 900.f, 0.5f, 1.4f), FMath::FRandRange(0.55f, 0.7f));
				Effects->Play(FSunsetBlasts::Landed, Bumper, FMath::Clamp(float(Speed) / 1000.f, 0.4f, 1.2f), 0.7f);
			}
			if (bMe) { HurtMe(Hurts, Push, Bumper, SunsetHurt::Car); continue; }
			const bool bYours = bInCar && Car == PlayerPawn.Get();
			HurtPerson(Who, Hurts, Push, Bumper, false, SunsetHurt::Car, bYours);
			if (bYours) Rumble(FMath::Clamp(float(Speed) / 1500.f, 0.35f, 1.f), 0.15f, true);
		}
	}
}

// ------------------------------------------------------------------------------------------------------------------------ the crowd runs

// Everyone of the crowd within Radius of At runs for it, for so many seconds: City Sample's people know how to, they only have to be told.
void ASunsetCityDirector::Panic(const FVector& At, float Radius, float Seconds)
{
	if (CVarScPanic.GetValueOnGameThread() == 0 || InRoom >= 0) return;
	if (Bodies.IsValid())
	{
		if (Bodies->PanicIn > 0.f && Radius < 3000.f) return;          // (not for each shot of a burst)
		Bodies->PanicIn = 0.8f;
	}
	static const TCHAR* Called = TEXT("/Script/ZoneGraphAnnotations.ZoneGraphDisturbanceAnnotationBPLibrary");
	UClass* Library = FindObject<UClass>(nullptr, Called);
	UObject* Default = Library ? Library->GetDefaultObject() : nullptr;
	UFunction* Tell = Default ? Default->FindFunction(TEXT("TriggerDanger")) : nullptr;
	struct FTold { UObject* World; const AActor* By; FVector Where; float Round; float Lasts; };
	if (!Tell || Tell->ParmsSize < int32(sizeof(FTold)) - 8 || Tell->ParmsSize > int32(sizeof(FTold)))
	{
		static bool bSaid = false;
		if (!bSaid) { bSaid = true; UE_LOG(LogTemp, Log, TEXT("Sunset City: the crowd cannot be told to run (%s)."), Tell ? TEXT("the call is not the one it was") : TEXT("no such call")); }
		return;
	}
	FTold Told{ GetWorld(), this, At, Radius, Seconds };
	Default->ProcessEvent(Tell, &Told);
}

// ------------------------------------------------------------------------------------------------------------------------ every frame

void ASunsetCityDirector::UpdateBodies(float Dt)
{
	if (!Bodies.IsValid() || Dt <= 0.f) return;
	Bodies->PanicIn = FMath::Max(0.f, Bodies->PanicIn - Dt);
	UpdateCarHits(Dt);

	// an explosion's, as it gets to them: two of them a frame
	for (int32 i = 0, Done = 0; i < Bodies->Later.Num() && Done < 2;)
	{
		Bodies->Later[i].In -= Dt;
		if (Bodies->Later[i].In > 0.f) { ++i; continue; }
		const FSunsetLaterHurt L = Bodies->Later[i];
		Bodies->Later.RemoveAt(i);
		if (AActor* A = L.Who.Get()) { HurtPerson(A, L.Damage, L.Push, L.At, false, L.How, true); ++Done; }
	}

	ACharacter* Me = Cast<ACharacter>(PlayerPawn.Get());
	if (Me && bOnFoot) BodyFor(Me, true);          // (from here on no one new comes in: whoever is being looked at stays where they are)
	for (int32 i = Bodies->All.Num() - 1; i >= 0; --i)
	{
		if (!Bodies->All.IsValidIndex(i)) continue;
		if (!Bodies->All[i].Who.IsValid()) { Bodies->All.RemoveAt(i); continue; }
		FSunsetBody& B = Bodies->All[i];
		ACharacter* C = B.Who.Get();
		const bool bMe = C == Me;
		if (bMe && !bOnFoot) continue;
		B.For += Dt;
		++B.Frames;
		if (B.bHit) Decide(B);
		FSunsetWhole* Whole = WholeOf(C);
		USkeletalMeshComponent* M = C->GetMesh();

		// along with what they do
		if (Whole && Whole->Does() && B.State != FSunsetBody::Limp)
		{
			const TSharedPtr<const SunsetMoves::FRig> Rig = MoveBook.IsValid() && M ? MoveBook->RigFor(M->GetSkeletalMeshAsset()) : nullptr;
			SunsetHurtGame::Carry(C, Whole->StepOn(Dt, float(C->GetActorRotation().Yaw), Rig.IsValid() ? Rig->LegLength : 85.0));
		}
		switch (B.State)
		{
		case FSunsetBody::Falling:
			if (!Whole || !Whole->Does()) { B.State = FSunsetBody::Up; B.For = 0.f; break; }
			if (B.LimpAt >= 0.f && Whole->DoingAt >= B.LimpAt) { GoLimp(B); break; }
			if (Whole->DoingLeft() <= 0.02f)
			{
				B.State = FSunsetBody::Lying;
				B.For = 0.f;
				if (Effects.IsValid()) Effects->Play(FSunsetBlasts::Landed, C->GetActorLocation() - FVector(0, 0, 70), 0.6f, FMath::FRandRange(0.8f, 0.95f));
			}
			break;
		case FSunsetBody::Lying:
			if (!B.bRises) { if (B.For > 0.3f && !bMe) GoLimp(B); }
			else if (B.For > B.Lies && !(B.Lies > 6.f && FVector::Dist(C->GetActorLocation(), PlayerLoc) < 700.0)) { B.Still = B.For; GetUp(B); }
			break;
		case FSunsetBody::Limp:
			UpdateLimp(B, Dt);
			break;
		case FSunsetBody::Rising:
			if (!Whole || !Whole->Does(TEXT("Rise"))) { B.State = FSunsetBody::Up; B.For = 0.f; }
			break;
		default:
			break;
		}

		// how fast each part of them goes (kept for the moment it goes limp)
		if (B.State != FSunsetBody::Limp && M)
		{
			B.Was.SetNum(M->Bodies.Num());
			for (int32 k = 0; k < M->Bodies.Num(); ++k) B.Was[k] = M->Bodies[k] ? M->GetBoneTransform(int32(M->Bodies[k]->InstanceBoneIndex)).GetLocation() : FVector::ZeroVector;
			B.WasDt = Dt;
		}
		if (bMe) continue;

		if (B.State == FSunsetBody::Up) UpdateMind(B, Dt);
		// out of sight for a while, or far away: gone
		if (!B.bStandIn) continue;
		const FVector L = C->GetActorLocation();
		const double Away = FVector::Dist(L, PlayerLoc);
		B.Unseen = OnCamera(L + FVector(0, 0, 40)) ? 0.f : B.Unseen + Dt;
		const bool bGone = B.IsDown() ? (B.Unseen > 30.f || Away > 15000.0) : (B.Unseen > 1.5f && Away > 2500.0) || Away > 9000.0;
		if (bGone && Hostage.Get() != C) ForgetBody(i);
	}
	if (Me && bOnFoot) UpdateSwing(Dt);
	else if (Bodies->Mine.Move.IsValid()) Bodies->Mine.Move.Reset();

	// your own feet: held off while you are down, or in a blow
	const bool bDown = PlayerDown();
	StillMe(bOnFoot && (bDown || Bodies->Mine.Move.IsValid()));
	if (bDown && Me && !Tour.IsValid())
	{
		// (up sooner, for whoever wants to be)
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		FSunsetBody* B = BodyFor(Me);
		if (PC && B && B->bRises && (B->State == FSunsetBody::Limp || B->State == FSunsetBody::Lying) && B->For > 0.7f && Controls.Pressed(PC, ESunsetAct::Jump)) B->Lies = 0.f;
	}
}
