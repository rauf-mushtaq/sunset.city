// Gun models and arm animations from Epic's free Lyra Starter Game.
//
// The one-click script copies Lyra's pistol, rifle and shotgun and the mannequin's shooting, reloading, melee and throwing animations into
// City Sample's Content (same folders as in Lyra) and lists what it found in Saved\SunsetCityLyra.txt, as Key=/Game/Path/Name.Name.
// Without that file the guns are simple shapes and the arms do not move.
//
// Lyra's animations are made for its mannequin, and are played on the police and the shop's clerk (who are Lyra's mannequin). On the
// player they are played only if the player is on the same skeleton: City Sample's MetaHumans have the same bone names, but played on
// them by name Lyra's animations twist the arms (the bones point other ways). The player's own moves come from videos instead
// (SunsetCityBody.cpp).
// The animations are played in a slot of the character's own animation: the names Lyra and most projects use are tried in turn, and one
// that does nothing (the animation has no such slot) is passed over. Only a slot for the upper body is used to hold a gun all the time
// (a whole-body slot would freeze the legs); shots, reloads and punches can use the whole-body slot, as they are short.
#include "SunsetCityDirector.h"
#include "SunsetCityArmedAnim.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace SunsetLyra
{
	static const FName Slots[] = { TEXT("UpperBody"), TEXT("UpperBodySlot"), TEXT("Upper Body"), TEXT("Arms"), TEXT("DefaultSlot") };
	static const int32 NumSlots = UE_ARRAY_COUNT(Slots);
	static const int32 FullBodySlot = NumSlots - 1;
}

void ASunsetCityDirector::LoadLyra()
{
	Lyra.Reset();
	bLyraList = false;
	LyraListed = LyraNotLoaded = LyraWrongKind = 0;
	const FString File = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCityLyra.txt"));
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *File))
	{
		UE_LOG(LogTemp, Log, TEXT("Sunset City: no %s, so no gun models or arm animations from Lyra."), *File);
		LoadMyMoves();
		return;
	}
	for (const FString& Raw : Lines)
	{
		FString Key, Path;
		const FString Line = Raw.TrimStartAndEnd();
		if (Line.IsEmpty() || Line.StartsWith(TEXT("#")) || !Line.Split(TEXT("="), &Key, &Path)) continue;
		++LyraListed;
		UObject* O = LoadObject<UObject>(nullptr, *Path.TrimStartAndEnd());
		// (the guns and the body are meshes; everything else is an animation: anything else was the wrong file, picked by its name)
		const bool bMesh = Key.StartsWith(TEXT("Gun")) || Key.StartsWith(TEXT("Body"));
		const bool bKind = O && (bMesh ? O->IsA<USkeletalMesh>() : O->IsA<UAnimSequenceBase>());
		if (!O) ++LyraNotLoaded;
		else if (!bKind) ++LyraWrongKind;
		if (bKind) Lyra.Add(Key.TrimStartAndEnd(), O);
		UE_LOG(LogTemp, Log, TEXT("Sunset City: Lyra %s = %s%s"), *Key, *Path, !O ? TEXT(" (could not be loaded)") : bKind ? TEXT("") : TEXT(" (the wrong kind of asset: left out)"));
	}
	bLyraList = true;
	UE_LOG(LogTemp, Log, TEXT("Sunset City: Lyra: %d listed, %d loaded, %d could not be loaded, %d the wrong kind"), LyraListed, Lyra.Num(), LyraNotLoaded, LyraWrongKind);
	LoadMyMoves();
}

// The player's own motion capture (the one-click script imports C:\SunsetCity\MyMoves and lists it in Saved\SunsetCityMoves.txt as
// FileName=/Game/SunsetCity/MyMoves/...): each takes the place of Lyra's animation for what its name says.
void ASunsetCityDirector::LoadMyMoves()
{
	const FString File = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCityMoves.txt"));
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *File)) return;
	// what a file name means: the game's names for it (the general names first, so that PistolFire wins over Fire)
	static const TPair<const TCHAR*, const TCHAR*> Means[] = {
		{ TEXT("fire"), TEXT("FirePistol FireRifle FireShotgun") }, { TEXT("shoot"), TEXT("FirePistol FireRifle FireShotgun") },
		{ TEXT("reload"), TEXT("ReloadPistol ReloadRifle ReloadShotgun") }, { TEXT("aim"), TEXT("AimPistol AimRifle") },
		{ TEXT("equip"), TEXT("EquipPistol EquipRifle") }, { TEXT("draw"), TEXT("EquipPistol EquipRifle") },
		{ TEXT("pistolfire"), TEXT("FirePistol") }, { TEXT("riflefire"), TEXT("FireRifle") }, { TEXT("shotgunfire"), TEXT("FireShotgun") },
		{ TEXT("pistolshoot"), TEXT("FirePistol") }, { TEXT("rifleshoot"), TEXT("FireRifle") }, { TEXT("shotgunshoot"), TEXT("FireShotgun") },
		{ TEXT("pistolreload"), TEXT("ReloadPistol") }, { TEXT("riflereload"), TEXT("ReloadRifle") }, { TEXT("shotgunreload"), TEXT("ReloadShotgun") },
		{ TEXT("pistolidle"), TEXT("HoldPistol") }, { TEXT("rifleidle"), TEXT("HoldRifle") },
		{ TEXT("pistolaim"), TEXT("AimPistol") }, { TEXT("rifleaim"), TEXT("AimRifle") },
		{ TEXT("pistolwalk"), TEXT("FwdPistol") }, { TEXT("pistoljog"), TEXT("FwdPistol") }, { TEXT("pistolrun"), TEXT("FwdPistol") },
		{ TEXT("pistolback"), TEXT("BwdPistol") }, { TEXT("pistolleft"), TEXT("LeftPistol") }, { TEXT("pistolright"), TEXT("RightPistol") },
		{ TEXT("riflewalk"), TEXT("FwdRifle") }, { TEXT("riflejog"), TEXT("FwdRifle") }, { TEXT("riflerun"), TEXT("FwdRifle") },
		{ TEXT("rifleback"), TEXT("BwdRifle") }, { TEXT("rifleleft"), TEXT("LeftRifle") }, { TEXT("rifleright"), TEXT("RightRifle") },
		{ TEXT("knife"), TEXT("Stab") }, { TEXT("grenade"), TEXT("Throw") },
	};
	TMap<FString, UObject*> Mine;
	for (const FString& Raw : Lines)
	{
		FString Name, Path;
		const FString Line = Raw.TrimStartAndEnd();
		if (Line.IsEmpty() || Line.StartsWith(TEXT("#")) || !Line.Split(TEXT("="), &Name, &Path)) continue;
		UObject* O = LoadObject<UObject>(nullptr, *Path.TrimStartAndEnd());
		UE_LOG(LogTemp, Log, TEXT("Sunset City: your move %s = %s%s"), *Name, *Path, O ? TEXT("") : TEXT(" (could not be loaded)"));
		if (O) Mine.Add(Name.TrimStartAndEnd().ToLower(), O);
	}
	TSet<FString> Used;
	for (const TPair<const TCHAR*, const TCHAR*>& M : Means)
	{
		UObject** O = Mine.Find(FString(M.Key));
		if (!O) continue;
		Used.Add(FString(M.Key));
		TArray<FString> Keys;
		FString(M.Value).ParseIntoArray(Keys, TEXT(" "));
		for (const FString& K : Keys) Lyra.Add(K, *O);
	}
	// any other name is used as it is (Punch, Kick, Stab, Throw, Hit, Death, HandsUp, CarEnter, ..., or one of the game's own: FirePistol)
	static const TCHAR* Known[] = { TEXT("Punch"), TEXT("Kick"), TEXT("Stab"), TEXT("Throw"), TEXT("Melee"), TEXT("Hit"), TEXT("Death"), TEXT("HandsUp"),
		TEXT("CarEnter"), TEXT("CarExit"), TEXT("Idle") };
	for (const TPair<FString, UObject*>& P : Mine)
	{
		if (Used.Contains(P.Key)) continue;
		FString Key = P.Key;
		for (const TCHAR* K : Known) if (Key.Equals(K, ESearchCase::IgnoreCase)) Key = K;
		for (const TPair<FString, TObjectPtr<UObject>>& L : Lyra) if (Key.Equals(L.Key, ESearchCase::IgnoreCase)) { Key = L.Key; break; }
		Lyra.Add(Key, P.Value);
	}
}

UObject* ASunsetCityDirector::LyraAsset(const TCHAR* Key) const
{
	const TObjectPtr<UObject>* O = Lyra.Find(FString(Key));
	return O ? O->Get() : nullptr;
}

// The player's animation (on the character's main mesh, or failing that on any of its meshes that has one).
UAnimInstance* ASunsetCityDirector::PlayerAnim() const
{
	const APawn* P = PlayerPawn.Get();
	if (!P) return nullptr;
	if (const ACharacter* C = Cast<ACharacter>(P))
	{
		if (C->GetMesh() && C->GetMesh()->GetAnimInstance()) return C->GetMesh()->GetAnimInstance();
	}
	TArray<USkeletalMeshComponent*> Meshes;
	P->GetComponents<USkeletalMeshComponent>(Meshes);
	for (USkeletalMeshComponent* M : Meshes) if (M && !M->ComponentHasTag(TEXT("SunsetBodyDriver")) && M->GetAnimInstance()) return M->GetAnimInstance();
	return nullptr;
}

namespace SunsetLyra
{
	// Lets the character play animations made for another skeleton with the same bone names.
	static void MakeCompatible(UAnimInstance* AI, const UAnimSequenceBase* Anim)
	{
		USkeletalMeshComponent* M = AI ? AI->GetSkelMeshComponent() : nullptr;
		USkeleton* Mine = (M && M->GetSkeletalMeshAsset()) ? M->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
		USkeleton* Theirs = Anim ? Anim->GetSkeleton() : nullptr;
		if (!Mine || !Theirs || Mine == Theirs) return;
#if WITH_EDITOR
		if (!Mine->IsCompatibleForEditor(Theirs))
		{
			Mine->AddCompatibleSkeleton(Theirs);
			Theirs->AddCompatibleSkeleton(Mine);
			UE_LOG(LogTemp, Log, TEXT("Sunset City: %s can now play %s's animations."), *Mine->GetName(), *Theirs->GetName());
		}
#endif
	}

	static void SetSlot(UAnimMontage* Montage, FName Slot)
	{
		if (Montage && Montage->SlotAnimTracks.Num() > 0) Montage->SlotAnimTracks[0].SlotName = Slot;
	}
}

void ASunsetCityDirector::PlayAction(const TCHAR* Key, const TCHAR* Fallback, float Seconds)
{
	if (PlayMove(Key, Seconds) || (Fallback && PlayMove(Fallback, Seconds))) return;          // (Sunset City's own moves: SunsetCityBody.cpp)
	UAnimSequenceBase* Anim = Cast<UAnimSequenceBase>(LyraAsset(Key));
	if (!Anim && Fallback) Anim = Cast<UAnimSequenceBase>(LyraAsset(Fallback));
	if (!Anim || !PlayerCanUse(Anim) || BodyAnim()) return;          // (made for another skeleton, it would twist the arms)
	if (USunsetArmedAnim* Armed = ArmedAnim())
	{
		SunsetLyra::MakeCompatible(Armed, Anim);
		Armed->PlayAction(Anim);
		return;
	}
	if (bNoSlot || !bOnFoot) return;
	UAnimInstance* AI = PlayerAnim();
	if (!AI || Anim->IsValidAdditive()) return;          // (an added-on recoil needs a slot made for that: not used)
	SunsetLyra::MakeCompatible(AI, Anim);
	const FName Slot = SunsetLyra::Slots[FMath::Clamp(SlotTry, 0, SunsetLyra::FullBodySlot)];
	UAnimMontage* Playing = nullptr;
	if (UAnimMontage* Montage = Cast<UAnimMontage>(Anim))
	{
		SunsetLyra::SetSlot(Montage, Slot);
		if (AI->Montage_Play(Montage, 1.f) > 0.f) Playing = Montage;
	}
	else
	{
		// (your own moves come as plain animations: played as a one-off in the same slot)
		Playing = AI->PlaySlotAnimationAsDynamicMontage(Anim, Slot, 0.08f, 0.15f, 1.f, 1);
	}
	if (Playing && SlotProbe < 0.f && !HoldMontage)
	{
		ProbeMontage = Playing;
		SlotProbe = 0.15f;
	}
}

void ASunsetCityDirector::UpdateAnims(float Dt)
{
	ArmedPause = FMath::Max(0.f, ArmedPause - Dt);
	UpdateArmed();
	UpdateBody(Dt);
	if (ArmedAnim() || BodyAnim()) return;
	UAnimInstance* AI = PlayerAnim();
	if (!AI || Lyra.Num() == 0 || bNoSlot) return;

	// Is the slot being tried there? A playing animation in a slot the character's animation does not have weighs nothing.
	if (SlotProbe >= 0.f)
	{
		UAnimMontage* M = ProbeMontage.Get();
		SlotProbe -= Dt;
		if (!M || !AI->Montage_IsPlaying(M)) { SlotProbe = -1.f; ProbeMontage = nullptr; }
		else if (SlotProbe <= 0.f)
		{
			const FName Slot = SunsetLyra::Slots[FMath::Clamp(SlotTry, 0, SunsetLyra::FullBodySlot)];
			const float W = AI->GetSlotNodeGlobalWeight(Slot);
			SlotProbe = -1.f;
			ProbeMontage = nullptr;
			if (W <= 0.01f)
			{
				AI->Montage_Stop(0.1f, M);
				if (HoldMontage == M) HoldMontage = nullptr;
				UE_LOG(LogTemp, Log, TEXT("Sunset City: the character's animation has no slot %s."), *Slot.ToString());
				if (++SlotTry >= SunsetLyra::NumSlots) { bNoSlot = true; UE_LOG(LogTemp, Warning, TEXT("Sunset City: no slot found for Lyra's animations: the arms stay as they are.")); }
				HoldKey.Reset();
				return;
			}
			UE_LOG(LogTemp, Log, TEXT("Sunset City: Lyra's animations play in the slot %s."), *Slot.ToString());
		}
	}

	// Holding the gun: only in an upper-body slot, on foot, with a gun in hand, and when nothing else is playing.
	const bool bUpper = SlotTry < SunsetLyra::FullBodySlot;
	const FString Want = (!bOnFoot || !bUpper || Hostage.IsValid()) ? FString() : Weapon == 1 ? TEXT("HoldPistol") : (Weapon >= 2 && Weapon <= 4) ? TEXT("HoldRifle") : FString();
	if (Want != HoldKey)
	{
		if (HoldMontage) AI->Montage_Stop(0.2f, HoldMontage);
		HoldMontage = nullptr;
		HoldKey = Want;
	}
	if (Want.IsEmpty()) return;
	if (HoldMontage && AI->Montage_IsPlaying(HoldMontage)) return;
	if (AI->IsAnyMontagePlaying()) return;          // (a shot or a reload: the hold comes back after it)
	UAnimSequenceBase* Seq = Cast<UAnimSequenceBase>(LyraAsset(*Want));
	if (!Seq || Seq->IsA<UAnimMontage>() || !PlayerCanUse(Seq)) return;
	SunsetLyra::MakeCompatible(AI, Seq);
	const FName Slot = SunsetLyra::Slots[SlotTry];
	HoldMontage = AI->PlaySlotAnimationAsDynamicMontage(Seq, Slot, 0.25f, 0.25f, 1.f, 100000);
	if (HoldMontage && SlotProbe < 0.f) { ProbeMontage = HoldMontage; SlotProbe = 0.2f; }
}

// Lyra's gun for the weapon in hand, held where Lyra's mannequin holds it (its weapon_r socket, copied onto this character's hand).
bool ASunsetCityDirector::LyraGunModel(USkeletalMeshComponent* Hand)
{
	const TCHAR* Key = Weapon == 1 ? TEXT("GunPistol") : Weapon == 2 ? TEXT("GunRifle") : Weapon == 3 ? TEXT("GunShotgun") : nullptr;
	USkeletalMesh* Mesh = Key ? Cast<USkeletalMesh>(LyraAsset(Key)) : nullptr;
	if (!Mesh || !Hand) return false;
	if (!GunSkel)
	{
		GunSkel = NewObject<USkeletalMeshComponent>(this);
		GunSkel->SetMobility(EComponentMobility::Movable);
		GunSkel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GunSkel->SetCastShadow(true);
		GunSkel->RegisterComponent();
	}
	if (GunSkel->GetAttachParent() != Hand || GunSkel->GetSkeletalMeshAsset() != Mesh)
	{
		GunSkel->SetSkeletalMeshAsset(Mesh);
		SkinLyraGun(GunSkel, Weapon);          // (in the weapon's own skin: SunsetCityGuns.cpp)
		// where Lyra's mannequin holds a gun, relative to its hand
		FName Bone = TEXT("hand_r");
		FTransform Rel = FTransform::Identity;
		for (const TCHAR* K : { TEXT("FirePistol"), TEXT("FireRifle"), TEXT("HoldPistol"), TEXT("ReloadPistol") })
		{
			const UAnimSequenceBase* A = Cast<UAnimSequenceBase>(LyraAsset(K));
			const USkeleton* S = A ? A->GetSkeleton() : nullptr;
			const USkeletalMeshSocket* Sock = S ? S->FindSocket(TEXT("weapon_r")) : nullptr;
			if (Sock && Hand->DoesSocketExist(Sock->BoneName))
			{
				Bone = Sock->BoneName;
				Rel = FTransform(Sock->RelativeRotation, Sock->RelativeLocation, Sock->RelativeScale);
				break;
			}
		}
		if (Hand->DoesSocketExist(TEXT("weapon_r"))) { Bone = TEXT("weapon_r"); Rel = FTransform::Identity; }
		// a character on another skeleton than Lyra's (its bones' axes differ): held as its own hand closes, worked out from the hand
		const UAnimSequenceBase* Probe = Cast<UAnimSequenceBase>(LyraAsset(TEXT("FirePistol")));
		FTransform Own;
		if ((!Probe || !PlayerCanUse(Probe)) && !Hand->DoesSocketExist(TEXT("weapon_r")) && GunGrip(Hand, Mesh, 0.f, Own))
		{
			Bone = TEXT("hand_r");
			Rel = Own;
		}
		GunSkel->AttachToComponent(Hand, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Bone);
		GunSkel->SetRelativeTransform(Rel);
	}
	GunSkel->SetVisibility(true);
	return true;
}

// ------------------------------------------------------------------------------------------------------------------------ holding a gun

USunsetArmedAnim* ASunsetCityDirector::ArmedAnim() const
{
	const ACharacter* C = ArmedChar.Get();
	return (C && C->GetMesh()) ? Cast<USunsetArmedAnim>(C->GetMesh()->GetAnimInstance()) : nullptr;
}

// With a gun in hand (on foot, Lyra's animations there), the character's animation is Sunset City's armed one, and the character faces
// where the camera looks (to walk sideways and backwards while aiming). Otherwise, City Sample's own.
void ASunsetCityDirector::UpdateArmed()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && (PC->WasInputKeyJustPressed(EKeys::C) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))) ArmedPause = 2.5f;

	ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	USkeletalMeshComponent* M = C ? C->GetMesh() : nullptr;
	const TCHAR* W = Weapon == 1 || Weapon == 5 ? TEXT("Pistol") : TEXT("Rifle");
	auto Get = [this, W](const TCHAR* What) -> UAnimSequenceBase*
	{
		UAnimSequenceBase* A = Cast<UAnimSequenceBase>(LyraAsset(*FString::Printf(TEXT("%s%s"), What, W)));
		return (A && !A->IsA<UAnimMontage>() && !A->IsValidAdditive() && PlayerCanUse(A)) ? A : nullptr;
	};
	FSunsetArmedSet Set;
	Set.Idle = Get(TEXT("Hold"));
	Set.Aim = Get(TEXT("Aim"));
	Set.Dir[0] = Get(TEXT("Fwd"));
	Set.Dir[1] = Get(TEXT("Bwd"));
	Set.Dir[2] = Get(TEXT("Left"));
	Set.Dir[3] = Get(TEXT("Right"));
	// (with the player on another skeleton than Lyra's, none of them are used: the gun is held by the moves from videos, SunsetCityBody.cpp)
	const bool bWant = M && bOnFoot && !bOtherPawn && ArmedPause <= 0.f && Weapon >= 1 && Weapon <= 4 && (Set.Idle || Set.Dir[0]) && C->GetMesh()->GetAnimInstance() && !BodyAnim();

	USunsetArmedAnim* A = ArmedAnim();
	if (A && (!bWant || ArmedChar.Get() != C)) { Disarm(); A = nullptr; }
	if (!bWant) return;
	if (!A)
	{
		if (Cast<USunsetArmedAnim>(M->GetAnimInstance())) return;
		OriginalAnimClass = M->GetAnimClass();
		if (!OriginalAnimClass) return;          // (animated some other way: left alone)
		SunsetLyra::MakeCompatible(M->GetAnimInstance(), Set.Idle ? Set.Idle : Set.Dir[0]);
		M->SetAnimInstanceClass(USunsetArmedAnim::StaticClass());
		A = Cast<USunsetArmedAnim>(M->GetAnimInstance());
		if (!A) { M->SetAnimInstanceClass(OriginalAnimClass); return; }
		ArmedChar = C;
		if (UCharacterMovementComponent* CM = C->GetCharacterMovement())
		{
			bOrigOrient = CM->bOrientRotationToMovement;
			bOrigDesired = CM->bUseControllerDesiredRotation;
			CM->bOrientRotationToMovement = false;
			CM->bUseControllerDesiredRotation = true;
		}
		bOrigYaw = C->bUseControllerRotationYaw;
		C->bUseControllerRotationYaw = false;
		PlayAction(Weapon == 1 ? TEXT("EquipPistol") : TEXT("EquipRifle"));
		UE_LOG(LogTemp, Log, TEXT("Sunset City: armed animation on (%s)."), W);
	}
	A->Anims = Set;
	A->bAiming = bAiming;
	for (UAnimSequenceBase* X : { Set.Idle, Set.Aim, Set.Dir[0], Set.Dir[1], Set.Dir[2], Set.Dir[3] }) if (X) A->Keep.AddUnique(X);
}

void ASunsetCityDirector::Disarm()
{
	ACharacter* C = ArmedChar.Get();
	ArmedChar.Reset();
	if (!C) return;
	USkeletalMeshComponent* M = C->GetMesh();
	if (M && Cast<USunsetArmedAnim>(M->GetAnimInstance()) && OriginalAnimClass) M->SetAnimInstanceClass(OriginalAnimClass);
	if (UCharacterMovementComponent* CM = C->GetCharacterMovement())
	{
		CM->bOrientRotationToMovement = bOrigOrient;
		CM->bUseControllerDesiredRotation = bOrigDesired;
	}
	C->bUseControllerRotationYaw = bOrigYaw;
}
