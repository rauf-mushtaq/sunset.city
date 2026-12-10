// Police on foot. A police car that has stopped near you while you are on foot lets out up to two officers: Lyra's mannequin (the one-click
// script copies it in as BodyManny), dressed dark blue where its material has a colour to set, with Lyra's pistol and the armed animation
// the player uses (SunsetCityArmedAnim). Without the mannequin there are no officers on foot, only the cars.
//
// At one star they run at you to arrest you (stand still next to one and you are busted, as next to a car); from two stars they keep their
// distance, face you and shoot, but only when they can see you: never through a wall. They hold fire while you have a hostage. They follow
// where they last saw you, then the way you went. Hurting one raises the wanted level to two; killing one, to three. They are hit, knocked
// down and killed like anyone in the street (HurtPerson sends their hits here). When the chase is over, or you drive off, they walk back to
// their car and get in, and the car drives on.
#include "SunsetCityDirector.h"
#include "SunsetCityArmedAnim.h"
#include "SunsetCitySynth.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"

static TAutoConsoleVariable<int32> CVarScMaxOfficers(TEXT("sc.MaxOfficers"), 8, TEXT("The most police officers on foot at once (0: none, only the cars)."));

namespace SunsetOfficers
{
	const float ArrestReach = 260.f;          // (this close, in sight, and standing still: the arrest bar fills)
	const float SightRange = 6000.f;
	const float ShootRange = 3500.f;

	// What a mannequin's material may call its colour (the names differ from one material to the next; a name it does not have does nothing).
	const TCHAR* const ColourNames[] = { TEXT("Tint"), TEXT("BodyTint"), TEXT("Body Tint"), TEXT("BaseColor"), TEXT("Base Color"), TEXT("Color"),
		TEXT("TeamColor"), TEXT("Team Color"), TEXT("Albedo"), TEXT("Diffuse") };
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

// A mannequin in uniform, standing on Ground and facing Yaw, with a pistol in its right hand and the armed animation. Null when there is no
// mannequin, or no room to stand.
ACharacter* ASunsetCityDirector::SpawnOfficer(const FVector& Ground, float Yaw, USkeletalMeshComponent*& OutGun)
{
	OutGun = nullptr;
	USkeletalMesh* Manny = Cast<USkeletalMesh>(LyraAsset(TEXT("BodyManny")));
	if (!Manny) return nullptr;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	SP.ObjectFlags |= RF_Transient;
	ACharacter* B = GetWorld()->SpawnActor<ACharacter>(ACharacter::StaticClass(), Ground + FVector(0, 0, 96), FRotator(0.f, Yaw, 0.f), SP);
	if (!B) return nullptr;
	B->Tags.Add(TEXT("SunsetOfficer"));

	USkeletalMeshComponent* M = B->GetMesh();
	M->SetSkeletalMeshAsset(Manny);
	M->SetRelativeLocationAndRotation(FVector(0, 0, -90.f), FRotator(0.f, -90.f, 0.f));          // (the mannequin's feet at the bottom of the capsule, facing along it)
	M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;   // (the hand is where the shots come from, seen or not)
	const FLinearColor Navy(0.025f, 0.035f, 0.09f, 1.f);
	for (int32 s = 0; s < M->GetNumMaterials(); ++s)
	{
		UMaterialInstanceDynamic* D = M->CreateDynamicMaterialInstance(s);
		if (!D) continue;
		for (const TCHAR* Name : SunsetOfficers::ColourNames) D->SetVectorParameterValue(Name, Navy);
	}

	if (UCharacterMovementComponent* CM = B->GetCharacterMovement())
	{
		CM->bRunPhysicsWithNoController = true;          // (no controller: the director moves them)
		CM->bOrientRotationToMovement = true;
		CM->RotationRate = FRotator(0.f, 540.f, 0.f);
		CM->MaxWalkSpeed = 470.f;
	}
	B->bUseControllerRotationYaw = false;

	// the armed animation, with Lyra's pistol set (the mannequin's own skeleton: Lyra's animations are made for it)
	auto Get = [this](const TCHAR* Key) -> UAnimSequenceBase*
	{
		UAnimSequenceBase* Seq = Cast<UAnimSequenceBase>(LyraAsset(Key));
		return (Seq && !Seq->IsA<UAnimMontage>() && !Seq->IsValidAdditive()) ? Seq : nullptr;
	};
	FSunsetArmedSet Set;
	Set.Idle = Get(TEXT("HoldPistol"));
	Set.Aim = Get(TEXT("AimPistol"));
	Set.Dir[0] = Get(TEXT("FwdPistol"));
	Set.Dir[1] = Get(TEXT("BwdPistol"));
	Set.Dir[2] = Get(TEXT("LeftPistol"));
	Set.Dir[3] = Get(TEXT("RightPistol"));
	if (Set.Idle || Set.Dir[0])
	{
		M->SetAnimInstanceClass(USunsetArmedAnim::StaticClass());
		if (USunsetArmedAnim* Anim = Cast<USunsetArmedAnim>(M->GetAnimInstance()))
		{
			Anim->Anims = Set;
			for (UAnimSequenceBase* X : { Set.Idle, Set.Aim, Set.Dir[0], Set.Dir[1], Set.Dir[2], Set.Dir[3] }) if (X) Anim->Keep.AddUnique(X);
		}
	}

	// the pistol, where Lyra's mannequin holds one
	if (USkeletalMesh* Pistol = Cast<USkeletalMesh>(LyraAsset(TEXT("GunPistol"))))
	{
		USkeletalMeshComponent* G = NewObject<USkeletalMeshComponent>(B);
		G->SetSkeletalMeshAsset(Pistol);
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->SetupAttachment(M, M->DoesSocketExist(TEXT("weapon_r")) ? FName(TEXT("weapon_r")) : FName(TEXT("hand_r")));
		G->RegisterComponent();
		OutGun = G;
	}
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
		USkeletalMeshComponent* Pistol = nullptr;
		ACharacter* B = SpawnOfficer(G, float((PlayerLoc - G).Rotation().Yaw), Pistol);
		if (!B) continue;
		FSunsetOfficer& Off = Officers.AddDefaulted_GetRef();
		Off.Body = B;
		Off.Gun = Pistol;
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
	const bool bHaveManny = LyraAsset(TEXT("BodyManny")) != nullptr;
	if (!bHaveManny && Wanted > 0 && !bOfficerNote)
	{
		bOfficerNote = true;
		UE_LOG(LogTemp, Log, TEXT("Sunset City: no BodyManny (Lyra's mannequin) in Saved\\SunsetCityLyra.txt, so no police on foot: only the cars."));
	}

	// a car that has stopped near you while you are on foot lets its officers out
	if (bHaveManny && Wanted > 0 && bOnFoot && !bOtherPawn && SlowMo <= 0.f && CVarScMaxOfficers.GetValueOnGameThread() > 0)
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
		USunsetArmedAnim* Anim = Cast<USunsetArmedAnim>(B->GetMesh()->GetAnimInstance());
		Off.bSees = false;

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
			const float ToCar = bCar ? WalkOfficer(Off, Off.Car->GetActorLocation(), 300.f, Dt) : 1e9f;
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
			if (Anim) Anim->bAiming = true;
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
			if (Anim) Anim->bAiming = false;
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
	FVector From = Off.Gun ? Off.Gun->GetComponentLocation() : L + FVector(0, 0, 50);
	if (!Off.Gun && B->GetMesh()->DoesSocketExist(TEXT("hand_r"))) From = B->GetMesh()->GetSocketLocation(TEXT("hand_r"));
	From += (PlayerEye - From).GetSafeNormal() * 25.f;
	const FVector Aim = PlayerEye - FVector(0, 0, 25);
	if (!Clear(From, Aim, B, PlayerPawn.Get())) return;          // never through a wall
	if (Hostage.IsValid()) { if (FMath::FRand() < 0.15f) Note(TEXT("Police: \"Drop it and let them go!\"")); return; }
	float Chance = 0.16f + 0.34f * (1.f - FMath::Clamp(Dist / SunsetOfficers::ShootRange, 0.f, 1.f));
	if (bInCar) Chance *= 0.6f;
	if (PlayerVel.Size() > 400.f) Chance *= 0.65f;
	if (bDucking) Chance *= 0.6f;
	const bool bHits = FMath::FRand() < Chance;
	FVector End = Aim;
	if (!bHits)
	{
		End = Aim + FMath::VRand() * FMath::FRandRange(100.f, 220.f);
		End = From + (End - From).GetSafeNormal() * (Dist + 2500.f);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetOfficerMiss), false, B);
		Q.AddIgnoredActor(this);
		FHitResult H;
		if (GetWorld()->LineTraceSingleByChannel(H, From, End, ECC_Visibility, Q)) End = H.ImpactPoint;
	}
	Tracer(From, End, false);
	if (PlayerGun) PlayerGun->Bang(FMath::Clamp(0.8f - Dist / 6000.f, 0.2f, 0.8f));
	if (USunsetArmedAnim* Anim = Cast<USunsetArmedAnim>(B->GetMesh()->GetAnimInstance()))
		Anim->PlayAction(Cast<UAnimSequenceBase>(LyraAsset(TEXT("FirePistol"))));
	if (bHits) Hurt((bInCar ? 4.f : 7.f) * (bDucking ? 0.5f : 1.f));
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
		if (Wanted < 2) SetWanted(2, TEXT("You attacked a police officer"));
		return true;
	}
	Off->bDown = true;
	Off->Idle = 0.f;
	if (USunsetArmedAnim* Anim = Cast<USunsetArmedAnim>(Off->Body->GetMesh()->GetAnimInstance())) Anim->bAiming = false;
	if (Off->Gun) { Off->Gun->DestroyComponent(); Off->Gun = nullptr; }          // (the pistol goes: the body, not the gun, is what falls)
	FallDown(A, Push, At);
	AddCharge(TEXT("Officer down"));
	if (Wanted < 3) SetWanted(3, TEXT("Officer down: they are calling for backup"));
	else Note(TEXT("Officer down"));
	return true;
}
