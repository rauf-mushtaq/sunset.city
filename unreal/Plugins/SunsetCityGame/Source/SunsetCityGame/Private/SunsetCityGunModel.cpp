#include "SunsetCityGunModel.h"
#include "SunsetCityBlast.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityDirector.h"

#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace SunsetGunModel
{
	static FVector ToUe(const SunsetMoves::FVec& V) { return FVector(V.X, V.Y, V.Z); }

	// A frame whose x and z point along Along and Top, at At.
	static FTransform Frame(const SunsetMoves::FVec& Along, const SunsetMoves::FVec& Top, const SunsetMoves::FVec& At)
	{
		const SunsetMoves::FRot Q = SunsetMoves::Normal(SunsetMoves::FromAxes(Along, Top)
			* SunsetMoves::Inverse(SunsetMoves::FromAxes(SunsetMoves::Make(1, 0, 0), SunsetMoves::Make(0, 0, 1))));
		return FTransform(FQuat(Q.X, Q.Y, Q.Z, Q.W), ToUe(At));
	}

	// The left hand's own directions (its knuckles' way, its index finger's side, its palm's side), in its bone's space.
	static bool LeftWays(const SunsetMoves::FRig& Rig, SunsetMoves::FVec& P, SunsetMoves::FVec& S, SunsetMoves::FVec& N)
	{
		const int H = Rig.Bone[SunsetMoves::HandL];
		if (H < 0 || Rig.IndexBone[0] < 0 || Rig.PinkyBone[0] < 0) return false;
		const SunsetMoves::FRot Back = SunsetMoves::Inverse(Rig.RefSpace[size_t(H)].R);
		P = SunsetMoves::Turn(Back, Rig.RefFirst[SunsetMoves::HandL]);
		S = SunsetMoves::Turn(Back, Rig.RefSecond[SunsetMoves::HandL]);
		N = SunsetMoves::Cross(S, P);
		return true;
	}

	static USceneComponent* Holder(AActor* Owner, USkeletalMeshComponent* Hand, const TCHAR* Bone, const FTransform& At)
	{
		USceneComponent* C = NewObject<USceneComponent>(Owner);
		C->SetMobility(EComponentMobility::Movable);
		C->RegisterComponent();
		C->AttachToComponent(Hand, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Bone);
		C->SetRelativeTransform(At);
		return C;
	}
}

UStaticMeshComponent* FSunsetGunModel::Add(AActor* Owner, USceneComponent* To, UStaticMesh* Mesh, const FVector& At)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCanEverAffectNavigation(false);
	C->SetReceivesDecals(false);
	C->SetCastShadow(true);
	C->RegisterComponent();
	C->AttachToComponent(To, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	C->SetRelativeLocation(At);
	return C;
}

bool FSunsetGunModel::Build(AActor* Owner, USkeletalMeshComponent* Hand, const SunsetMoves::FRig& Rig, int32 InWeapon, TFunctionRef<UStaticMesh*(const char*)> Find)
{
	Clear();
	const SunsetGunParts::FKit* K = SunsetGunParts::KitOf(InWeapon);
	if (!K || !Owner || !Hand || !Hand->DoesSocketExist(TEXT("hand_r"))) return false;
	TArray<UStaticMesh*> Meshes;
	for (int32 i = 0; i < K->NumParts; ++i)
	{
		UStaticMesh* M = Find(K->Parts[i].Mesh);
		if (!M) return false;
		Meshes.Add(M);
	}
	SunsetMoves::FMove Hold;
	SunsetGunParts::Fit(Hold, *K, true);
	SunsetMoves::FVec Along, Top, Grip;
	if (!SunsetMoves::GunInHand(Rig, 1, Along, Top, Grip, &Hold)) return false;

	Weapon = InWeapon;
	Kit = K;
	Body = Hand;
	BodyMesh = Hand->GetSkeletalMeshAsset();
	USceneComponent* R = SunsetGunModel::Holder(Owner, Hand, TEXT("hand_r"), SunsetGunModel::Frame(Along, Top, Grip));
	Root = R;
	for (int32 i = 0; i < K->NumParts; ++i) Pieces.Add(Add(Owner, R, Meshes[i], FVector(K->Parts[i].X, K->Parts[i].Y, K->Parts[i].Z)));

	// what the left hand carries on its way to the gun: exactly where it goes, as the hand puts it there
	SunsetMoves::FVec P, S, N;
	if (K->Reload && Hand->DoesSocketExist(TEXT("hand_l")) && SunsetGunModel::LeftWays(Rig, P, S, N))
	{
		const auto Out = [&](const SunsetMoves::FVec& V) { return P * V.X + S * V.Y + N * V.Z; };
		if (InWeapon == 3)
		{
			// (a shell, between the fingertips and the thumb)
			if (UStaticMesh* Shell = Find("SCM_g_shell_shell_X"))
			{
				USceneComponent* L = SunsetGunModel::Holder(Owner, Hand, TEXT("hand_l"),
					SunsetGunModel::Frame(Out(SunsetMoves::Unit(SunsetMoves::Make(0.90, -0.10, 0.42))), Out(SunsetMoves::Unit(SunsetMoves::Make(-0.42, 0.0, 0.90))), Out(SunsetMoves::Make(9.4, 1.0, 2.7))));
				LeftRoot = L;
				Carried = Add(Owner, L, Shell, FVector(0.0, 0.0, -0.9));
			}
		}
		else
		{
			SunsetMoves::FLeft On;
			double Sure = 0.0;
			SunsetMoves::FVec Barrel, Up, At;
			SunsetGunParts::ReloadHand(*K, K->In, On, Sure);
			SunsetGunParts::GunInLeft(On, SunsetMoves::PalmOf(Rig, 0), Barrel, Up, At);
			USceneComponent* L = SunsetGunModel::Holder(Owner, Hand, TEXT("hand_l"), SunsetGunModel::Frame(Out(Barrel), Out(Up), Out(At)));
			LeftRoot = L;
			for (int32 i = 0; i < K->NumParts; ++i)
			{
				if (K->Parts[i].Does != SunsetGunParts::EDoes::Mag && K->Parts[i].Does != SunsetGunParts::EDoes::Rocket) continue;
				Carried = Add(Owner, L, Meshes[i], FVector(K->Parts[i].X, K->Parts[i].Y, K->Parts[i].Z));
			}
		}
		if (Carried.IsValid()) Carried->SetVisibility(false);
	}
	bShown = true;
	Now = SunsetGunParts::FLook();
	return true;
}

void FSunsetGunModel::Clear()
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& P : Pieces) if (P.IsValid()) P->DestroyComponent();
	Pieces.Reset();
	if (Carried.IsValid()) Carried->DestroyComponent();
	if (LeftRoot.IsValid()) LeftRoot->DestroyComponent();
	if (Root.IsValid()) Root->DestroyComponent();
	Carried.Reset();
	LeftRoot.Reset();
	Root.Reset();
	Body.Reset();
	BodyMesh.Reset();
	Kit = nullptr;
	Weapon = 0;
}

bool FSunsetGunModel::IsFor(const USkeletalMeshComponent* Hand, int32 InWeapon) const
{
	return Kit && Weapon == InWeapon && Root.IsValid() && Hand && Body.Get() == Hand && BodyMesh.Get() == Hand->GetSkeletalMeshAsset();
}

void FSunsetGunModel::Show(bool bShow)
{
	if (bShow == bShown) return;
	bShown = bShow;
	for (const TWeakObjectPtr<UStaticMeshComponent>& P : Pieces) if (P.IsValid()) P->SetVisibility(bShow);
	if (Carried.IsValid() && !bShow) Carried->SetVisibility(false);
	if (bShow) Pose(Now);
}

void FSunsetGunModel::Pose(const SunsetGunParts::FLook& Look)
{
	Now = Look;
	if (!Kit || !bShown) return;
	for (int32 i = 0; i < Pieces.Num() && i < Kit->NumParts; ++i)
	{
		UStaticMeshComponent* C = Pieces[i].Get();
		if (!C) continue;
		const SunsetGunParts::FPart& P = Kit->Parts[i];
		double Back = 0.0;
		bool bThere = true;
		switch (P.Does)
		{
		case SunsetGunParts::EDoes::Slide:
		case SunsetGunParts::EDoes::Bolt:
		case SunsetGunParts::EDoes::Pump: Back = Look.Back * Kit->Travel; break;
		case SunsetGunParts::EDoes::Handle: Back = Look.Handle * Kit->HandleTravel; break;
		case SunsetGunParts::EDoes::Mag:
		case SunsetGunParts::EDoes::Rocket: bThere = Look.bMag; break;
		default: break;
		}
		const FVector At(P.X - Back, P.Y, P.Z);
		if (!C->GetRelativeLocation().Equals(At, 0.005)) C->SetRelativeLocation(At);
		if (C->IsVisible() != bThere) C->SetVisibility(bThere);
	}
	if (UStaticMeshComponent* C = Carried.Get())
	{
		const bool bThere = Look.bMagInHand || Look.bShellInHand;
		if (C->IsVisible() != bThere) C->SetVisibility(bThere);
	}
}

FVector FSunsetGunModel::Place(const double* At) const
{
	const USceneComponent* R = Root.Get();
	return R ? R->GetComponentTransform().TransformPosition(FVector(At[0], At[1], At[2])) : FVector::ZeroVector;
}

FRotator FSunsetGunModel::Turned() const
{
	const USceneComponent* R = Root.Get();
	return R ? R->GetComponentRotation() : FRotator::ZeroRotator;
}

UStaticMeshComponent* FSunsetGunModel::Part(SunsetGunParts::EDoes Does, bool bInHand) const
{
	if (bInHand) return Carried.Get();
	for (int32 i = 0; Kit && i < Pieces.Num() && i < Kit->NumParts; ++i) if (Kit->Parts[i].Does == Does) return Pieces[i].Get();
	return nullptr;
}

TArray<UStaticMeshComponent*> FSunsetGunModel::All() const
{
	TArray<UStaticMeshComponent*> Out;
	for (const TWeakObjectPtr<UStaticMeshComponent>& P : Pieces) if (P.IsValid()) Out.Add(P.Get());
	if (Carried.IsValid()) Out.Add(Carried.Get());
	return Out;
}

// ------------------------------------------------------------------------------------------------------------------------ what falls from a gun

// Something small thrown clear (a spent case, a magazine, a shell): it falls, bounces once or twice, and lies there a while.
void ASunsetCityDirector::DropPiece(UStaticMesh* Mesh, const FTransform& From, const FVector& Vel, float Life)
{
	if (!Mesh) return;
	while (Dropped.Num() >= 40)
	{
		if (IsValid(Dropped[0].Mesh)) Dropped[0].Mesh->DestroyComponent();
		Dropped.RemoveAt(0);
	}
	FSunsetDropped& D = Dropped.AddDefaulted_GetRef();
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCanEverAffectNavigation(false);
	C->SetCastShadow(Mesh->GetBounds().SphereRadius > 3.f);
	C->RegisterComponent();
	C->SetWorldTransform(From);
	D.Mesh = C;
	D.Vel = Vel;
	D.Spin = FMath::VRand() * FMath::FRandRange(6.f, 22.f);
	D.Life = Life;
}

void ASunsetCityDirector::UpdateDropped(float Dt)
{
	for (int32 i = Dropped.Num() - 1; i >= 0; --i)
	{
		FSunsetDropped& D = Dropped[i];
		D.Life -= Dt;
		if (D.Life <= 0.f || !IsValid(D.Mesh))
		{
			if (IsValid(D.Mesh)) D.Mesh->DestroyComponent();
			Dropped.RemoveAt(i);
			continue;
		}
		if (D.bLies) continue;
		D.Vel.Z -= 980.f * Dt;
		const FVector From = D.Mesh->GetComponentLocation();
		FVector To = From + D.Vel * Dt;
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetDropped), false, PlayerPawn.Get());
		Q.AddIgnoredActor(this);
		if (GetWorld()->LineTraceSingleByChannel(H, From, To - FVector(0, 0, 1.0), ECC_Visibility, Q))
		{
			To = H.ImpactPoint + H.ImpactNormal * 0.8;
			const float Hard = float(-FVector::DotProduct(D.Vel, H.ImpactNormal));
			D.Vel = (D.Vel + H.ImpactNormal * double(Hard) * 1.32) * 0.62;
			D.Spin *= 0.55f;
			if (Hard < 70.f && H.ImpactNormal.Z > 0.6)
			{
				// (it lies flat: its longest side along the ground)
				D.bLies = true;
				FRotator Flat = D.Mesh->GetComponentRotation();
				Flat.Pitch = 0.0;
				Flat.Roll = FMath::RoundToDouble(Flat.Roll / 90.0) * 90.0;
				D.Mesh->SetWorldLocationAndRotation(To, Flat);
				continue;
			}
		}
		const FQuat Turn(D.Spin.GetSafeNormal(), D.Spin.Size() * Dt);
		D.Mesh->SetWorldLocationAndRotation(To, Turn * D.Mesh->GetComponentQuat());
	}
}

// ------------------------------------------------------------------------------------------------------------------------ the player's

// The weapon in the player's hand from its real parts, moved as the shots and the reload go. False if its models are not there.
bool ASunsetCityDirector::UpdateHandGun(USkeletalMeshComponent* Hand)
{
	if (!Hand || Weapon < 1 || Weapon > 5 || NoParts.Contains(Weapon) || !MoveBook.IsValid()) return false;
	if (!HandGun.IsValid()) HandGun = MakeShared<FSunsetGunModel>();
	if (!HandGun->IsFor(Hand, Weapon))
	{
		const TSharedPtr<const SunsetMoves::FRig> Fitted = MoveBook->RigFor(Hand->GetSkeletalMeshAsset());
		if (!Fitted.IsValid()) return false;
		if (!HandGun->Build(this, Hand, *Fitted, Weapon, [this](const char* Token) { return RoomMesh(Token); }))
		{
			NoParts.Add(Weapon);
			UE_LOG(LogTemp, Warning, TEXT("Sunset City: weapon %d has no real model here: the built one is shown."), Weapon);
			return false;
		}
		WasReloading = -1.f;
		SkinHandGun();
	}
	HandGun->Show(true);
	const float Through = Reload > 0.f && ReloadLasts > 0.f ? FMath::Clamp(1.f - Reload / ReloadLasts, 0.f, 1.f) : -1.f;
	const SunsetGunParts::FKit& K = *HandGun->Kit;
	const FVector Along = PlayerVel;
	const FRotationMatrix Ways(HandGun->Turned());
	const FVector Fwd = Ways.GetUnitAxis(EAxis::X), Rt = Ways.GetUnitAxis(EAxis::Y), Up = Ways.GetUnitAxis(EAxis::Z);

	// the empty magazine: let go of (a pistol's falls out by itself, a submachine gun's from the hand)
	if (Through >= 0.f && WasReloading >= 0.f && WasReloading < float(K.Out) && Through >= float(K.Out))
	{
		const UStaticMeshComponent* Mag0 = HandGun->Part(SunsetGunParts::EDoes::Mag, Weapon == 2);
		if (Mag0) DropPiece(Mag0->GetStaticMesh(), Mag0->GetComponentTransform(), Along + (Weapon == 2 ? -Up * 60.f - Rt * 120.f : -Up * 90.f), 14.f);
	}
	// ... and what it all sounds like: the magazine out and in, the slide, the bolt, the pump, the shells
	if (Effects.IsValid())
	{
		const FVector Here = HandGun->Place(K.Port);
		const auto Passed = [Through, this](double At) { return Through >= 0.f && WasReloading >= 0.f && WasReloading < float(At) && Through >= float(At); };
		const auto Sounds = [this, &Here](FSunsetBlasts::ESound Which, float Loud = 0.8f, float Pitch = 1.f) { Effects->Play(Which, Here, Loud, Pitch); };
		if (Weapon == 1)
		{
			if (Passed(K.Out)) Sounds(FSunsetBlasts::PistolOut);
			if (Passed(K.In)) Sounds(FSunsetBlasts::PistolIn);
			if (Passed(0.70)) Sounds(FSunsetBlasts::PistolSlide);
		}
		else if (Weapon == 2)
		{
			if (Passed(K.Grab)) Sounds(FSunsetBlasts::RifleOut);
			if (Passed(K.In - 0.02)) Sounds(FSunsetBlasts::RifleIn);
			if (Passed(0.65)) Sounds(FSunsetBlasts::RifleBolt);
		}
		else if (Weapon == 3)
		{
			for (double At : { 0.28, 0.50, 0.71 }) if (Passed(At)) Sounds(FSunsetBlasts::ShellIn, 0.7f, FMath::FRandRange(0.96f, 1.05f));
			if (Passed(0.82)) Sounds(FSunsetBlasts::ShotgunHand);
			if (bPumpDue && SinceShot >= float(SunsetGunParts::PumpStarts)) { bPumpDue = false; Sounds(FSunsetBlasts::ShotgunHand); }
		}
		else if (Weapon == 4 && Passed(K.In - 0.03)) Sounds(FSunsetBlasts::RifleIn, 0.9f, 0.72f);
	}
	WasReloading = Through;

	// a spent case: at once, or as the pump comes back
	const bool bCaseNow = Weapon == 3 ? SinceShot >= float(SunsetGunParts::PumpIsBack) : SinceShot >= 0.f;
	if (bCaseOwed && bCaseNow && Weapon >= 1 && Weapon <= 3)
	{
		bCaseOwed = false;
		if (UStaticMesh* Case = RoomMesh(Weapon == 3 ? "SCM_g_shell_shell_X" : "SCM_g_case_case_X"))
		{
			const FVector Out = Rt * FMath::FRandRange(150.f, 230.f) + Up * FMath::FRandRange(90.f, 170.f) - Fwd * FMath::FRandRange(10.f, 70.f);
			DropPiece(Case, FTransform(HandGun->Turned(), HandGun->Place(K.Port)), Along + (Weapon == 3 ? Out * 0.8f : Out), Weapon == 3 ? 14.f : 8.f);
		}
	}
	HandGun->Pose(SunsetGunParts::LookOf(Weapon, double(SinceShot), double(Through), Mag[FMath::Clamp(Weapon, 0, 5)]));
	return true;
}
