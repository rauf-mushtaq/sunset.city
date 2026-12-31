// Police on foot. A police car that has stopped near you while you are on foot lets out up to two officers: City Sample's own people (looks
// copied from the crowd as you pass them: SunsetCityPeople.cpp), their clothes dark blue where their materials have a colour to set, with
// the same pistol as the player's (SunsetCityGunModel.h) and Sunset City's own animation (USunsetPersonAnim: the moves).
// Until someone the moves fit has been seen in the street there are no officers on foot, only the cars.
//
// At one star they run at you to arrest you (stand still next to one and you are busted, as next to a car); from two stars they keep their
// distance, face you and shoot, but only when they can see you: never through a wall. They hold fire while you have a hostage. They follow
// where they last saw you, then the way you went. Hurting one raises the wanted level to two; killing one, to three. They are hit, knocked
// down and killed like anyone in the street (HurtPerson sends their hits here). When the chase is over, or you drive off, they walk back to
// their car and get in, and the car drives on.
#include "SunsetCityDirector.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityGunModel.h"
#include "SunsetCityPeople.h"
#include "SunsetCitySynth.h"

#include "Animation/AnimInstance.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "ProceduralMeshComponent.h"

static TAutoConsoleVariable<int32> CVarScMaxOfficers(TEXT("sc.MaxOfficers"), 8, TEXT("The most police officers on foot at once (0: none, only the cars)."));

namespace SunsetOfficers
{
	const float ArrestReach = 260.f;          // (this close, in sight, and standing still: the arrest bar fills)
	const float SightRange = 6000.f;
	const float ShootRange = 3500.f;
	const FLinearColor Uniform(0.025f, 0.035f, 0.09f, 1.f);          // (navy)

	// Which flinch a hit at At makes: from Epic's motion capture, by the side it comes from (Push: the way it goes) and how hard it is; else one of
	// the game's own (the head, the gut, a side, else the chest).
	FString FlinchAt(const FSunsetMoveBook& Book, const ACharacter* B, const FVector& At, const FVector& Push, float Damage)
	{
		const FVector Local = B->GetActorTransform().InverseTransformPosition(At);
		const FVector Goes = B->GetActorTransform().InverseTransformVectorNoScale(Push);
		const TCHAR* Side = FMath::Abs(Goes.X) >= FMath::Abs(Goes.Y) ? (Goes.X <= 0.0 ? TEXT("Front") : TEXT("Back")) : (Goes.Y <= 0.0 ? TEXT("Right") : TEXT("Left"));
		const TCHAR* Hard = Damage >= 55.f && Goes.X <= 0.0 ? TEXT("Hvy") : Damage >= 30.f ? TEXT("Med") : TEXT("Lgt");
		for (const TCHAR* H : { Hard, TEXT("Med"), TEXT("Lgt") })
		{
			const TArray<TSharedPtr<const SunsetMoves::FMove>>* Can = Book.Groups.Find(FString(TEXT("React")) + Side + H);
			if (Can && Can->Num() > 0) return UTF8_TO_TCHAR((*Can)[FMath::RandRange(0, Can->Num() - 1)]->Name.c_str());
		}
		const float Half = B->GetCapsuleComponent() ? B->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
		if (Local.Z > 0.6f * Half) return TEXT("Hit_Head");
		if (Local.Y > 18.0) return TEXT("Hit_Right");
		if (Local.Y < -18.0) return TEXT("Hit_Left");
		return Local.Z < 0.0 ? TEXT("Hit_Gut") : TEXT("Hit_Chest");
	}
}

int32 ASunsetCityDirector::CrewOut(const APawn* Car) const
{
	int32 N = 0;
	for (const FSunsetOfficer& Off : Officers) if (Off.Car.Get() == Car && !Off.bDown && IsValid(Off.Body)) ++N;
	return N;
}

FSunsetOfficer* ASunsetCityDirector::OfficerOf(const AActor* A)
{
	if (!A) return nullptr;
	for (FSunsetOfficer& Off : Officers) if (Off.Body.Get() == A) return &Off;
	return nullptr;
}

void ASunsetCityDirector::RemoveOfficer(int32 Index)
{
	if (IsValid(Officers[Index].Body)) Officers[Index].Body->Destroy();
	Officers.RemoveAt(Index);
}

// Someone seen in the street, in uniform, standing on Ground and facing Yaw, with a pistol in the right hand (held as their hand closes)
// and Sunset City's own animation. Null when no one seen yet fits the moves, or there is no room to stand.
ACharacter* ASunsetCityDirector::SpawnOfficer(const FVector& Ground, float Yaw, USceneComponent*& OutGun, FVector& OutMuzzle, TSharedPtr<FSunsetGunModel>& OutPistol)
{
	OutPistol.Reset();
	OutGun = nullptr;
	OutMuzzle = FVector::ZeroVector;
	ACharacter* B = SpawnPerson(Ground, Yaw, PickLook(), TEXT("SunsetOfficer"), false);
	if (!B) return nullptr;
	TintClothes(B, SunsetOfficers::Uniform);
	if (USunsetPersonAnim* Anim = PersonAnim(B))
	{
		Anim->Moves.Hold = MoveBook->Find(TEXT("Hold_Pistol"));
		// (standing, walking and running as someone does with a pistol in both hands, whichever way they go)
		static const TCHAR* Quarters[4] = { TEXT("Fwd_Pistol"), TEXT("Right_Pistol"), TEXT("Bwd_Pistol"), TEXT("Left_Pistol") };
		for (int32 q = 0; q < 4; ++q)
		{
			Anim->Moves.Walks[q] = MoveBook->Find(FString(TEXT("Walk")) + Quarters[q]);
			Anim->Moves.Runs[q] = MoveBook->Find(FString(TEXT("Jog")) + Quarters[q]);
		}
		if (const TSharedPtr<const SunsetMoves::FMove> Stands = MoveBook->Find(TEXT("Stand_Pistol")); Stands.IsValid()) Anim->Moves.Idle = Stands;
		Anim->StartAt = FMath::FRand();
		Anim->bArmed = true;
	}
	if (UCharacterMovementComponent* CM = B->GetCharacterMovement()) CM->MaxWalkSpeed = 470.f;

	// the pistol, made as the player's is
	USkeletalMeshComponent* M = B->GetMesh();
	if (!M->DoesSocketExist(TEXT("hand_r"))) return B;
	if (const TSharedPtr<const SunsetMoves::FRig> Fitted = MoveBook->RigFor(M->GetSkeletalMeshAsset()); Fitted.IsValid() && !NoParts.Contains(1))
	{
		TSharedPtr<FSunsetGunModel> Real = MakeShared<FSunsetGunModel>();
		if (Real->Build(B, M, *Fitted, 1, [this](const char* Token) { return RoomMesh(Token); }))
		{
			OutPistol = Real;
			OutGun = Real->Root.Get();
			OutMuzzle = FVector(Real->Kit->Muzzle[0], Real->Kit->Muzzle[1], Real->Kit->Muzzle[2]);
			return B;
		}
	}
	UProceduralMeshComponent* G = NewObject<UProceduralMeshComponent>(B);
	G->SetMobility(EComponentMobility::Movable);
	G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	G->SetCastShadow(true);
	G->SetupAttachment(M, TEXT("hand_r"));
	G->RegisterComponent();
	FTransform Grip;
	G->SetRelativeTransform(GunGrip(M, 1, Grip) ? Grip : FTransform::Identity);
	if (!FillWeaponMesh(G, 1, nullptr, OutMuzzle))
	{
		G->DestroyComponent();
		return B;
	}
	OutGun = G;
	return B;
}

// Up to two officers out of a car that has stopped (one each side), on flat ground with room to stand.
void ASunsetCityDirector::DropOfficers(FSunsetCop& Cop)
{
	const int32 Max = CVarScMaxOfficers.GetValueOnGameThread();
	const FVector L = Cop.Car->GetActorLocation(), Fwd = Cop.Car->GetActorForwardVector(), Rt = Cop.Car->GetActorRightVector();
	int32 Made = 0;
	for (int32 s = 0; s < 2 && Officers.Num() < Max; ++s)
	{
		FVector G;
		if (!GroundAt(L + Rt * (s == 0 ? -190.f : 190.f) + Fwd * 30.f, G)) continue;
		USceneComponent* Pistol = nullptr;
		FVector Muzzle = FVector::ZeroVector;
		TSharedPtr<FSunsetGunModel> Real;
		ACharacter* B = SpawnOfficer(G, float((PlayerLoc - G).Rotation().Yaw), Pistol, Muzzle, Real);
		if (!B) continue;
		FSunsetOfficer& Off = Officers.AddDefaulted_GetRef();
		Off.Body = B;
		Off.Gun = Pistol;
		Off.Pistol = Real;
		Off.Muzzle = Muzzle;
		Off.Car = Cop.Car;
		Off.LastSeen = PlayerLoc;
		Off.ShotTimer = 1.4f + 0.6f * float(s);
		Off.NextStrafe = FMath::FRandRange(2.f, 5.f);
		++Made;
	}
	if (Made == 0) { Cop.DropWait = 4.f; return; }          // (no room here: try again in a moment)
	Cop.Dropped = Made;
	Cop.Back = 0;
	if (!bOfficerNote) { bOfficerNote = true; Note(TEXT("Police officers on foot!")); }
}

// Walks toward Target at Speed (cm/s), round what is in the way at knee height, sidestepping when stuck. Returns how far it is (flat).
float ASunsetCityDirector::WalkOfficer(FSunsetOfficer& Off, const FVector& Target, float Speed, float Dt)
{
	ACharacter* B = Off.Body;
	const FVector L = B->GetActorLocation();
	FVector To = Target - L;
	To.Z = 0.0;
	const float D = float(To.Size());
	if (D < 60.f || Speed <= 0.f) { Off.StuckTime = 0.f; return D; }
	FVector Dir = To / D;
	const FVector Rt = FVector::CrossProduct(FVector::UpVector, Dir);
	const FVector Knee = L - FVector(0, 0, 45);
	auto Free = [&](const FVector& Way)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetOfficerFeeler), false, B);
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
	if (B->GetVelocity().Size2D() < 40.f) Off.StuckTime += Dt; else Off.StuckTime = FMath::Max(0.f, Off.StuckTime - Dt);
	if (Off.StuckTime > 1.2f) { Off.StuckTime = 0.f; Off.Strafe = FMath::RandBool() ? 1.f : -1.f; Off.StrafeTime = 1.f; }
	if (Off.StrafeTime > 0.f) Dir = (Dir * 0.3f + Rt * Off.Strafe).GetSafeNormal();
	if (UCharacterMovementComponent* CM = B->GetCharacterMovement()) CM->MaxWalkSpeed = Speed;
	B->AddMovementInput(Dir, 1.f);
	return D;
}

void ASunsetCityDirector::UpdateOfficers(float Dt)
{
	// (officers are people seen in the street: until someone the moves fit has been seen, only the cars)
	bool bHavePeople = false;
	for (const USunsetLook* L : Looks) if (L && L->bFits) { bHavePeople = true; break; }
	static bool bSaidNoPeople = false;
	if (!bHavePeople && Wanted > 0 && !bSaidNoPeople)
	{
		bSaidNoPeople = true;
		UE_LOG(LogTemp, Log, TEXT("Sunset City: no one seen in the street yet whose body the moves fit, so no police on foot for now: only the cars."));
	}

	// a car that has stopped near you while you are on foot lets its officers out
	if (bHavePeople && Wanted > 0 && bOnFoot && !bOtherPawn && SlowMo <= 0.f && CVarScMaxOfficers.GetValueOnGameThread() > 0)
	{
		for (FSunsetCop& C : Cops)
		{
			if (!IsValid(C.Car) || C.bWrecked || C.Dropped > 0) continue;
			C.DropWait = FMath::Max(0.f, C.DropWait - Dt);
			if (C.DropWait > 0.f) continue;
			const float Speed = C.Move ? FMath::Abs(C.Move->GetForwardSpeed()) : 0.f;
			if (Speed < 250.f && FVector::Dist(C.Car->GetActorLocation(), PlayerLoc) < 2600.f) DropOfficers(C);
		}
	}

	for (int32 i = Officers.Num() - 1; i >= 0; --i)
	{
		FSunsetOfficer& Off = Officers[i];
		ACharacter* B = Off.Body;
		if (!IsValid(B)) { Officers.RemoveAt(i); continue; }
		const FVector L = B->GetActorLocation();
		const float Dist = float(FVector::Dist(L, PlayerLoc));
		const bool bOnScreen = OnCamera(L + FVector(0, 0, 60));
		UCharacterMovementComponent* CM = B->GetCharacterMovement();
		USunsetPersonAnim* Anim = PersonAnim(B);
		Off.bSees = false;

		// (the slide goes with each shot)
		Off.SinceShot = FMath::Min(100.f, Off.SinceShot + Dt);
		if (Off.Pistol.IsValid()) Off.Pistol->Pose(SunsetGunParts::LookOf(1, double(Off.SinceShot), -1.0, 1));

		// down: lies there until it is out of sight for a while
		if (Off.bDown)
		{
			Off.Idle += Dt;
			if ((Off.Idle > 30.f && !bOnScreen) || Dist > 15000.f) RemoveOfficer(i);
			continue;
		}

		// the chase is over, or you have driven off: back to the car, and in
		const bool bCar = IsValid(Off.Car);
		if (Wanted == 0 || !bOnFoot || bOtherPawn || Dist > 5000.f || CustodyKind != 0)
		{
			if (CM) CM->bOrientRotationToMovement = true;
			if (Anim) Anim->bAiming = false;
			Off.Idle += Dt;
			const float ToCar = bCar ? WalkOfficer(Off, Off.Car->GetActorLocation(), 170.f, Dt) : 1e9f;          // (a walk)
			if (ToCar < 330.f || (!bOnScreen && (Dist > 2500.f || Off.Idle > 20.f)))
			{
				if (FSunsetCop* C = bCar ? CopOf(Off.Car.Get()) : nullptr) ++C->Back;
				RemoveOfficer(i);
			}
			continue;
		}
		Off.Idle = 0.f;

		// can they see you? (from their eyes to yours: walls, buildings and cars are in the way)
		const FVector Eye = L + FVector(0, 0, 65);
		Off.bSees = Dist < SunsetOfficers::SightRange && Clear(Eye, PlayerEye, B, PlayerPawn.Get());
		bAnySees |= Off.bSees;
		if (Off.bSees && Dist < SunsetOfficers::ArrestReach) bNearArrest = true;

		// where to go: at you when they can see you; else where they last saw you, then along the way you went
		FVector Target = PlayerLoc;
		if (Off.bSees) Off.LastSeen = PlayerLoc;
		else
		{
			Target = Off.LastSeen;
			if (FVector::Dist2D(L, Off.LastSeen) < 150.f && Trail.Num() > 1)
			{
				int32 Best = Trail.Num() - 1;
				double BestD = 1e30;
				for (int32 k = FMath::Max(0, Trail.Num() - 80); k < Trail.Num(); ++k)
				{
					const double DD = FVector::DistSquared2D(Trail[k], L);
					if (DD < BestD) { BestD = DD; Best = k; }
				}
				Off.LastSeen = Trail[FMath::Min(Best + 1, Trail.Num() - 1)];
				Target = Off.LastSeen;
			}
		}

		// one star: run in to make the arrest. Two or more and in sight: hold back, face you and shoot, now and then a step to the side.
		const bool bShooting = Wanted >= 2 && Off.bSees && Dist < SunsetOfficers::ShootRange;
		if (Off.StrafeTime > 0.f) Off.StrafeTime -= Dt;
		if (bShooting)
		{
			Off.NextStrafe -= Dt;
			if (Off.NextStrafe <= 0.f) { Off.NextStrafe = FMath::FRandRange(2.5f, 5.f); Off.Strafe = FMath::RandBool() ? 1.f : -1.f; Off.StrafeTime = 0.8f; }
			const float Keep = Dist > 1600.f ? 320.f : (Off.StrafeTime > 0.f ? 220.f : 0.f);
			if (Keep > 0.f) WalkOfficer(Off, Dist > 1600.f ? Target : L + (PlayerLoc - L).GetSafeNormal2D() * 200.f, Keep, Dt);          // (the step to the side: see WalkOfficer)
			if (CM) CM->bOrientRotationToMovement = false;
			const FRotator Face(0.f, (PlayerLoc - L).Rotation().Yaw, 0.f);
			B->SetActorRotation(FMath::RInterpTo(B->GetActorRotation(), Face, Dt, 8.f));
			if (Anim)
			{
				// (the gun up and on you: up or down, and the rest of the way round from where the body faces)
				const FRotator To = (PlayerEye - (L + FVector(0, 0, 60))).Rotation();
				Anim->bAiming = true;
				Anim->AimPitch = FMath::DegreesToRadians(FMath::Clamp(float(To.Pitch), -60.f, 60.f));
				Anim->AimYaw = FMath::DegreesToRadians(FMath::Clamp(float(FMath::FindDeltaAngleDegrees(B->GetActorRotation().Yaw, To.Yaw)), -60.f, 60.f));
			}
			Off.ShotTimer -= Dt;
			if (Off.ShotTimer <= 0.f && SlowMo <= 0.f)
			{
				Off.ShotTimer = FMath::FRandRange(0.8f, 1.6f) * (1.3f - 0.1f * float(Wanted));
				OfficerShoots(Off, Dist);
			}
		}
		else
		{
			if (CM) CM->bOrientRotationToMovement = true;
			if (Anim) { Anim->bAiming = false; Anim->AimPitch = 0.f; Anim->AimYaw = 0.f; }
			const float Stop = Off.bSees ? SunsetOfficers::ArrestReach * 0.6f : 0.f;
			if (Dist > Stop || !Off.bSees) WalkOfficer(Off, Target, Off.bSees && Dist < 900.f ? 330.f : 480.f, Dt);
			else
			{
				const FRotator Face(0.f, (PlayerLoc - L).Rotation().Yaw, 0.f);
				B->SetActorRotation(FMath::RInterpTo(B->GetActorRotation(), Face, Dt, 8.f));
			}
		}
	}

	// cars whose officers are all back in drive on; a car whose officers are all down is left where it is
	for (FSunsetCop& C : Cops)
	{
		if (C.Dropped == 0 || !IsValid(C.Car) || CrewOut(C.Car) > 0) continue;
		if (C.Back > 0) { C.Dropped = 0; C.Back = 0; C.DropWait = 12.f; continue; }
		C.Dropped = 0;
		C.bWrecked = true;          // (no one to drive it: it stays, lights off, until it is out of sight)
		for (UPointLightComponent* Lamp : C.Lights) if (Lamp) Lamp->SetIntensity(0.f);
		if (C.Siren) C.Siren->SetSiren(false);
	}
}

void ASunsetCityDirector::OfficerShoots(FSunsetOfficer& Off, float Dist)
{
	ACharacter* B = Off.Body;
	const FVector L = B->GetActorLocation();
	FVector From = L + FVector(0, 0, 50);
	if (Off.Gun) From = Off.Gun->GetComponentTransform().TransformPosition(Off.Muzzle);          // (the pistol's muzzle)
	else if (B->GetMesh()->DoesSocketExist(TEXT("hand_r")))
	{
		From = B->GetMesh()->GetSocketLocation(TEXT("hand_r"));
		From += (PlayerEye - From).GetSafeNormal() * 25.f;
	}
	const FVector Aim = PlayerEye - FVector(0, 0, 25);
	if (!Clear(From, Aim, B, PlayerPawn.Get())) return;          // never through a wall
	if (Hostage.IsValid()) { if (FMath::FRand() < 0.15f) Note(TEXT("Police: \"Drop it and let them go!\"")); return; }
	float Chance = 0.16f + 0.34f * (1.f - FMath::Clamp(Dist / SunsetOfficers::ShootRange, 0.f, 1.f));
	if (bInCar) Chance *= 0.6f;
	if (PlayerVel.Size() > 400.f) Chance *= 0.65f;
	if (bDucking || bRolling) Chance *= 0.6f;
	const bool bHits = FMath::FRand() < Chance;
	FVector End = Aim;
	if (!bHits)
	{
		End = Aim + FMath::VRand() * FMath::FRandRange(100.f, 220.f);
		End = From + (End - From).GetSafeNormal() * (Dist + 2500.f);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetOfficerMiss), false, B);
		Q.AddIgnoredActor(this);
		Q.bReturnPhysicalMaterial = true;
		FHitResult H;
		if (GetWorld()->LineTraceSingleByChannel(H, From, End, ECC_Visibility, Q)) { End = H.ImpactPoint; HitMark(H); }
	}
	Tracer(From, End, false);
	MuzzleFlash(1, Off.Pistol.IsValid() ? Off.Pistol->Root.Get() : nullptr, From, (End - From).Rotation());
	if (!GunSound(1, From) && PlayerGun) PlayerGun->Bang(FMath::Clamp(0.8f - Dist / 6000.f, 0.2f, 0.8f));
	if (USunsetPersonAnim* Anim = PersonAnim(B))          // (the kick of the shot)
	{
		Anim->Shot();
		if (const TArray<TSharedPtr<const SunsetMoves::FMove>>* Fires = MoveBook->Groups.Find(TEXT("FirePistol")); Fires && Fires->Num() > 0
			&& (*Fires)[0]->Mode == SunsetMoves::EMode::Added) Anim->PlayOnce((*Fires)[0]);
	}
	Off.SinceShot = 0.f;
	if (Off.Pistol.IsValid() && Off.Pistol->Kit && Dist < 3000.f)          // (the slide, and the case that comes out)
	{
		const FRotationMatrix Ways(Off.Pistol->Turned());
		DropPiece(RoomMesh("SCM_g_case_case_X"), FTransform(Off.Pistol->Turned(), Off.Pistol->Place(Off.Pistol->Kit->Port)),
			Ways.GetUnitAxis(EAxis::Y) * FMath::FRandRange(150.f, 230.f) + Ways.GetUnitAxis(EAxis::Z) * FMath::FRandRange(90.f, 170.f), 8.f);
	}
	if (bHits) Hurt((bInCar ? 4.f : 7.f) * (bDucking || bRolling ? 0.5f : 1.f));
}

// A hit on an officer (from HurtPerson: guns, the knife, fists, kicks, explosions). False when A is not one.
bool ASunsetCityDirector::HurtOfficer(AActor* A, float Damage, const FVector& Push, const FVector& At)
{
	FSunsetOfficer* Off = OfficerOf(A);
	if (!Off) return false;
	if (Off->bDown) { FallDown(A, Push, At); return true; }
	Off->Health -= Damage;
	Off->LastSeen = PlayerLoc;
	if (Off->Health > 0.f)
	{
		USunsetPersonAnim* Anim = PersonAnim(Off->Body);
		if (Anim && MoveBook.IsValid()) Anim->PlayOnce(MoveBook->Find(SunsetOfficers::FlinchAt(*MoveBook, Off->Body, At, Push, Damage)));
		if (Wanted < 2) SetWanted(2, TEXT("You attacked a police officer"));
		return true;
	}
	Off->bDown = true;
	Off->Idle = 0.f;
	if (USunsetPersonAnim* Anim = PersonAnim(Off->Body)) { Anim->bAiming = false; Anim->bArmed = false; }
	if (Off->Pistol.IsValid()) { Off->Pistol.Reset(); Off->Gun = nullptr; }
	if (Off->Gun) { Off->Gun->DestroyComponent(); Off->Gun = nullptr; }          // (the pistol goes: the body, not the gun, is what falls)
	FallDown(A, Push, At);
	AddCharge(TEXT("Officer down"));
	if (Wanted < 3) SetWanted(3, TEXT("Officer down: they are calling for backup"));
	else Note(TEXT("Officer down"));
	return true;
}
