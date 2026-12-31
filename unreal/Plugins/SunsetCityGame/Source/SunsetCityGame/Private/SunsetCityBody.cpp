// Sunset City's own moves, on the player (SunsetCityBodyAnim does the posing; SunsetCityMoves.h the arithmetic).
//
// The plugin's Moves folder holds them, each a file of which way each part of the body points, frame by frame: made from a video of someone
// doing the move (unreal/tools/video_to_move.py), or from key poses (unreal/tools/make_moves.py). A file's name says what it is for, by
// the part before "_": Kick_Front and Kick_Roundhouse are both kicks (one of them is picked each time), Punch_Jab a punch, Stab_Slash the
// knife, EquipShotgun_Back the shotgun drawn, ReloadPistol_Mag the pistol reloaded, FireShotgun_Pump the shotgun fired, Throw_Lob a
// grenade, Hit_Gut a hit taken. Hold_Pistol, Hold_SMG, Hold_Shotgun, Hold_Rocket, Hold_Knife and Hold_Fists are each weapon held: low and
// ready, and raised where the camera looks while aiming or shooting, the left hand kept on the gun; Run_Sprint goes round and round while
// you run flat out, Run_Shoot and Walk_Shoot while you move with a gun aimed (the legs; the hold goes on over them); Hold_HostagePistol and the others,
// someone held in front as a shield. (PistolAim and RifleAim, a single pose, are used for a gun with no hold of its own.)
//
// While one plays, or a gun is in hand, the player's animation is Sunset City's body animation: City Sample's own animation goes on
// moving the body (on a hidden copy of the mesh), and the moves are put on over it. Lyra's animations are not played on the player when
// they were made for another skeleton (City Sample's MetaHumans are not Lyra's mannequin): played by bone name, they twist the arms.
#include "SunsetCityDirector.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityCast.h"
#include "SunsetCityGunModel.h"
#include "SunsetCityPeople.h"
#include "SunsetCitySteps.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/UnrealType.h"

void ASunsetCityDirector::LoadMoves()
{
	MoveBook = MakeShared<FSunsetMoveBook>();
	// the plugin's own; then those made on this computer from Epic's motion capture (Tools/lyra_moves.py, run by the one-click script), which
	// take the place of a move of the same name, and of every shot, reload, draw and throw of the game's own
	const FString Dirs[2] = { FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("SunsetCityGame"), TEXT("Moves")),
		FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCity"), TEXT("Moves")) };
	TArray<TPair<FString, bool>> Files;          // (its path; made here)
	for (int32 Which = 0; Which < 2; ++Which)
	{
		TArray<FString> Found;
		IFileManager::Get().FindFiles(Found, *FPaths::Combine(Dirs[Which], TEXT("*.txt")), true, false);
		Found.Sort();
		for (const FString& File : Found) if (File != TEXT("made.txt")) Files.Emplace(FPaths::Combine(Dirs[Which], File), Which == 1);
	}
	TSet<FString> Replaced;
	int32 Captured = 0;
	for (const TPair<FString, bool>& Each : Files)
	{
		const FString File = FPaths::GetCleanFilename(Each.Key);
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Each.Key)) continue;
		TSharedPtr<SunsetMoves::FMove> Read = MakeShared<SunsetMoves::FMove>();
		std::string Why;
		if (!SunsetMoves::ParseMove(std::string(TCHAR_TO_UTF8(*Text)), *Read, Why))
		{
			UE_LOG(LogTemp, Warning, TEXT("Sunset City: move %s left out: %s."), *File, UTF8_TO_TCHAR(Why.c_str()));
			continue;
		}
		const FString MoveName = UTF8_TO_TCHAR(Read->Name.c_str());
		int32 Cut = INDEX_NONE;
		const FString Group = MoveName.FindChar(TEXT('_'), Cut) ? MoveName.Left(Cut) : MoveName;
		// (how each gun lies in the hands and how the fingers close round it: worked out from the guns' own models, SunsetCityGunParts.h)
		static const TCHAR* Held[7] = { TEXT("Hold_Pistol"), TEXT("Hold_SMG"), TEXT("Hold_Shotgun"), TEXT("Hold_Rocket"), TEXT("Hold_Knife"), TEXT("Hold_HostagePistol"), TEXT("Hold_HostageKnife") };
		for (int32 i = 0; i < 7; ++i)
		{
			const SunsetGunParts::FKit* Kit = SunsetGunParts::KitOf(i == 5 ? 1 : i == 6 ? 5 : i + 1);
			if (Kit && MoveName == Held[i]) SunsetGunParts::Fit(*Read, *Kit, i < 5);
		}
		TArray<TSharedPtr<const SunsetMoves::FMove>>& Mates = MoveBook->Groups.FindOrAdd(Group);
		if (Each.Value)
		{
			++Captured;
			const bool bAll = Group.StartsWith(TEXT("Reload")) || Group.StartsWith(TEXT("Equip")) || Group.StartsWith(TEXT("Fire")) || Group == TEXT("Throw");
			if (bAll && !Replaced.Contains(Group)) { Replaced.Add(Group); Mates.Reset(); }
			if (const TSharedPtr<const SunsetMoves::FMove>* Was = MoveBook->ByName.Find(MoveName)) Mates.Remove(*Was);
		}
		MoveBook->ByName.Add(MoveName, Read);
		Mates.Add(Read);
		UE_LOG(LogTemp, Verbose, TEXT("Sunset City: move %s (%s, %d frames, %.2f s)"), *MoveName,
			Read->Mode == SunsetMoves::EMode::Full ? TEXT("the whole body") : Read->Mode == SunsetMoves::EMode::Upper ? TEXT("the upper body")
				: Read->Mode == SunsetMoves::EMode::Hold ? TEXT("a pose held") : TEXT("over any pose"),
			int32(Read->Frames.size()), Read->Length());
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City: %d moves, %d of them from Epic's motion capture (%s)"), MoveBook->ByName.Num(), Captured, *Dirs[1]);
}

USunsetBodyAnim* ASunsetCityDirector::BodyAnim() const
{
	const ACharacter* C = BodyChar.Get();
	return (C && C->GetMesh()) ? Cast<USunsetBodyAnim>(C->GetMesh()->GetAnimInstance()) : nullptr;
}

// Lyra's animations play on the player only if they were made for the player's own skeleton.
bool ASunsetCityDirector::PlayerCanUse(const UAnimSequenceBase* Anim) const
{
	const ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	const USkeletalMeshComponent* M = C ? C->GetMesh() : nullptr;
	const USkeletalMesh* Mesh = M ? M->GetSkeletalMeshAsset() : nullptr;
	if (!Anim || !Mesh) return Anim != nullptr;
	return Anim->GetSkeleton() == Mesh->GetSkeleton();
}

// Sunset City's body animation on the player, if it is not on already: City Sample's own on a hidden copy of the mesh.
USunsetBodyAnim* ASunsetCityDirector::StartBody()
{
	if (USunsetBodyAnim* Had = BodyAnim()) return Had;
	ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	USkeletalMeshComponent* M = C ? C->GetMesh() : nullptr;
	if (!M || !MoveBook.IsValid() || !bOnFoot || bOtherPawn || ArmedPause > 0.f || ArmedAnim()) return nullptr;
	USkeletalMesh* Mesh = M->GetSkeletalMeshAsset();
	const TSharedPtr<const FSunsetWay> Own = OwnWay();
	if (Own.IsValid() && M->GetAnimInstance() && M->GetAnimInstance()->IsAnyMontagePlaying()) return nullptr;          // (getting out of a car: when that is over)
	const TSharedPtr<const SunsetMoves::FRig> Fitted = MoveBook->RigFor(Mesh);
	if (!Fitted.IsValid())
	{
		if (!bToldMoves)
		{
			bToldMoves = true;
			Note(TEXT("Your moves do not fit this character: ") + MoveBook->RigWhy + TEXT("."));
		}
		return nullptr;
	}
	TSubclassOf<UAnimInstance> Orig = M->GetAnimClass();
	if (!Orig || !M->GetAnimInstance() || Orig == USunsetBodyAnim::StaticClass()) return nullptr;          // (animated some other way: left alone)

	if (Own.IsValid())
	{
		// (his own recordings: nothing of City Sample's under it)
		M->SetAnimInstanceClass(USunsetBodyAnim::StaticClass());
		USunsetBodyAnim* Mine = Cast<USunsetBodyAnim>(M->GetAnimInstance());
		if (!Mine) { M->SetAnimInstanceClass(Orig); return nullptr; }
		Mine->Rig = Fitted;
		Mine->Way = Own;
		BodyChar = C;
		BodyDriver.Reset();
		BodyOrigClass = Orig;
		UE_LOG(LogTemp, Log, TEXT("Sunset City: body animation on (%s's own steps)."), *Own->Name);
		return Mine;
	}

	USkeletalMeshComponent* D = NewObject<USkeletalMeshComponent>(C);
	D->SetSkeletalMeshAsset(Mesh);
	D->SetupAttachment(M);
	D->SetHiddenInGame(true);
	D->SetCastShadow(false);
	D->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	D->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;          // (hidden, it still moves)
	D->SetForcedLOD(1);          // (every bone)
	D->SetDisablePostProcessBlueprint(true);
	D->ComponentTags.Add(TEXT("SunsetBodyDriver"));          // (passed over where the player's hand or body is looked for)
	D->RegisterComponent();
	D->SetAnimInstanceClass(Orig);
	M->AddTickPrerequisiteComponent(D);          // (its pose is ready before the player's mesh takes it)

	M->SetAnimInstanceClass(USunsetBodyAnim::StaticClass());
	USunsetBodyAnim* A = Cast<USunsetBodyAnim>(M->GetAnimInstance());
	if (!A)
	{
		M->SetAnimInstanceClass(Orig);
		M->RemoveTickPrerequisiteComponent(D);
		D->DestroyComponent();
		return nullptr;
	}
	A->Driver = D;
	A->Rig = Fitted;
	BodyChar = C;
	BodyDriver = D;
	BodyOrigClass = Orig;
	UE_LOG(LogTemp, Log, TEXT("Sunset City: body animation on (City Sample's own %s under it)."), *Orig->GetName());
	return A;
}

void ASunsetCityDirector::EndBody()
{
	ACharacter* C = BodyChar.Get();
	USkeletalMeshComponent* D = BodyDriver.Get();
	BodyChar.Reset();
	BodyDriver.Reset();
	if (bBodyStill)
	{
		bBodyStill = false;
		if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr) PC->SetIgnoreMoveInput(false);
	}
	if (C) FaceCamera(C, false);
	OwnPace(C, nullptr, 85.0, 0.f);
	USkeletalMeshComponent* M = C ? C->GetMesh() : nullptr;
	if (M && D) M->RemoveTickPrerequisiteComponent(D);
	if (M && Cast<USunsetBodyAnim>(M->GetAnimInstance()) && BodyOrigClass) M->SetAnimInstanceClass(BodyOrigClass);
	if (D) D->DestroyComponent();
}

// How the player stands, walks and runs: his own recordings, if they are on this computer (Tools/lyra_moves.py makes them from Epic's), and those of
// whoever he is dressed up as.
TSharedPtr<const FSunsetWay> ASunsetCityDirector::OwnWay() const
{
	if (!MoveBook.IsValid()) return TSharedPtr<const FSunsetWay>();
	const TSharedPtr<const FSunsetWay> Theirs = IsValid(PlayerLook) && PlayerLook->Member > SunsetCast::Ace ? WayOfLook(PlayerLook) : TSharedPtr<const FSunsetWay>();
	return Theirs.IsValid() ? Theirs : MoveBook->WayOf(TEXT("Ace"));
}

// He goes at the paces he was recorded at: a walk; a run, and after a moment of it flat out; no faster off the mark, round a corner or to a stop than a
// person. No Way: City Sample's own numbers back.
void ASunsetCityDirector::OwnPace(ACharacter* C, const FSunsetWay* Way, double Leg, float Dt)
{
	UCharacterMovementComponent* CM = C ? C->GetCharacterMovement() : nullptr;
	if (!CM || (!Way && !Paces.bHeld)) { if (!CM) Paces.bHeld = false; return; }
	FFloatProperty* const Walks = FindFProperty<FFloatProperty>(C->GetClass(), TEXT("DefaultWalkSpeed"));
	FFloatProperty* const Runs = FindFProperty<FFloatProperty>(C->GetClass(), TEXT("DefaultSprintSpeed"));
	const FBoolProperty* const Is = FindFProperty<FBoolProperty>(C->GetClass(), TEXT("bIsSprinting"));
	if (!Way)
	{
		Paces.bHeld = false;
		if (Walks) Walks->SetPropertyValue_InContainer(C, Paces.Walk);
		if (Runs) Runs->SetPropertyValue_InContainer(C, Paces.Sprint);
		CM->MaxWalkSpeed = Is && Is->GetPropertyValue_InContainer(C) ? Paces.Sprint : Paces.Walk;
		CM->MaxAcceleration = Paces.Speeds;
		CM->GroundFriction = Paces.Grip;
		CM->BrakingFriction = Paces.BrakeGrip;
		CM->BrakingDecelerationWalking = Paces.Brakes;
		CM->bUseSeparateBrakingFriction = Paces.bOwnGrip;
		CM->RotationRate = Paces.Turns;
		CM->bOrientRotationToMovement = Paces.bOrient;
		CM->bUseControllerDesiredRotation = Paces.bDesired;
		C->bUseControllerRotationYaw = Paces.bYaw;
		return;
	}
	if (!Paces.bHeld)
	{
		Paces.bHeld = true;
		Paces.Walk = Walks ? Walks->GetPropertyValue_InContainer(C) : CM->MaxWalkSpeed;
		Paces.Sprint = Runs ? Runs->GetPropertyValue_InContainer(C) : CM->MaxWalkSpeed;
		Paces.Speeds = CM->MaxAcceleration;
		Paces.Grip = CM->GroundFriction;
		Paces.BrakeGrip = CM->BrakingFriction;
		Paces.Brakes = CM->BrakingDecelerationWalking;
		Paces.bOwnGrip = CM->bUseSeparateBrakingFriction;
		Paces.Turns = CM->RotationRate;
		Paces.bOrient = CM->bOrientRotationToMovement;
		Paces.bDesired = CM->bUseControllerDesiredRotation;
		Paces.bYaw = C->bUseControllerRotationYaw;
		if (!bToldPaces)
		{
			bToldPaces = true;
			UE_LOG(LogTemp, Log, TEXT("Sunset City: City Sample walks at %.0f, runs at %.0f (now %.0f), speeds up by %.0f, brakes by %.0f, grip %.1f, braking grip %.1f x %.1f, turns at %.0f, turned by its way %d, by the camera %d."),
				Paces.Walk, Paces.Sprint, CM->MaxWalkSpeed, Paces.Speeds, Paces.Brakes, Paces.Grip, Paces.BrakeGrip, CM->BrakingFrictionFactor, float(Paces.Turns.Yaw), Paces.bOrient ? 1 : 0,
				Paces.bDesired ? 1 : 0);
		}
	}
	const float Walk = float(Way->Walk * Leg), Run = float((Way->Run > 0.0 ? Way->Run : Way->Walk * 2.2) * Leg), Fast = float(CM->Velocity.Size2D());
	const float Sprint = Way->Sprint > 0.0 ? float(Way->Sprint * Leg) : Run * 1.25f;
	const bool bRuns = Is && Is->GetPropertyValue_InContainer(C), bGun = Weapon >= 1 && Weapon <= 4, bAim = bAiming || AimLinger > 0.f;
	RanFor = bRuns && !bGun && !bAim && !Hostage.IsValid() && Fast > Run * (RanFor > 1.2f ? 0.6f : 0.85f) ? RanFor + Dt : 0.f;
	const float Goes = bRuns ? (bAim ? Run * 0.75f : RanFor > 1.2f ? Sprint : Run) : bAim ? Walk * 1.15f : Walk;
	if (Walks) Walks->SetPropertyValue_InContainer(C, bRuns ? Walk : Goes);
	if (Runs) Runs->SetPropertyValue_InContainer(C, bRuns ? Goes : Run);
	SunsetSteps::Weigh(CM, *Way, Leg, Goes);
	CM->RotationRate = FRotator(0.f, 540.f, 0.f);
	if (!bBodyFacing)
	{
		CM->bOrientRotationToMovement = true;
		CM->bUseControllerDesiredRotation = false;
		C->bUseControllerRotationYaw = false;
	}
}

// While aiming, the character turns to where the camera looks (as it walks, it keeps facing there).
void ASunsetCityDirector::FaceCamera(ACharacter* C, bool bFace)
{
	UCharacterMovementComponent* CM = C ? C->GetCharacterMovement() : nullptr;
	if (!CM || bFace == bBodyFacing) return;
	bBodyFacing = bFace;
	if (bFace)
	{
		bBodyOrient = CM->bOrientRotationToMovement;
		bBodyDesired = CM->bUseControllerDesiredRotation;
		bBodyYaw = C->bUseControllerRotationYaw;
		CM->bOrientRotationToMovement = false;
		CM->bUseControllerDesiredRotation = true;
		C->bUseControllerRotationYaw = false;
	}
	else
	{
		CM->bOrientRotationToMovement = bBodyOrient;
		CM->bUseControllerDesiredRotation = bBodyDesired;
		C->bUseControllerRotationYaw = bBodyYaw;
	}
}

// A move for Group (Kick, Punch, Stab, ReloadPistol, ...), if there is one: true if it plays. Seconds: as long as that (stretched or
// squeezed to fit: a reload as long as the gun's), else as long as it is.
bool ASunsetCityDirector::PlayMove(const TCHAR* Group, float Seconds)
{
	if (!MoveBook.IsValid() || !Group || !bOnFoot) return false;
	const TArray<TSharedPtr<const SunsetMoves::FMove>>* List = MoveBook->Groups.Find(FString(Group));
	if (!List) return false;
	TArray<TSharedPtr<const SunsetMoves::FMove>> Can;
	for (const TSharedPtr<const SunsetMoves::FMove>& Each : *List) if (Each->Mode != SunsetMoves::EMode::Hold) Can.Add(Each);
	if (Can.Num() == 0) return false;
	USunsetBodyAnim* A = StartBody();
	if (!A) return false;
	// one of them (not the same one twice running, when there is a choice)
	int32 Pick = FMath::RandRange(0, Can.Num() - 1);
	if (Can.Num() > 1 && FString(UTF8_TO_TCHAR(Can[Pick]->Name.c_str())) == LastMove) Pick = (Pick + 1) % Can.Num();
	const TSharedPtr<const SunsetMoves::FMove>& Chosen = Can[Pick];
	// (a flinch does not show in a punch or a kick)
	if (Chosen->Mode == SunsetMoves::EMode::Torso && A->bWholeBody) return false;
	if (Chosen->Mode == SunsetMoves::EMode::Torso || Chosen->Mode == SunsetMoves::EMode::Added)
	{
		A->PlayMove(Chosen, 1.f);
		return true;
	}
	LastMove = UTF8_TO_TCHAR(Chosen->Name.c_str());
	const float MoveLength = float(Chosen->Length());
	A->PlayMove(Chosen, (Seconds > 0.f && MoveLength > 0.f) ? MoveLength / Seconds : 1.f);
	if (Chosen->Mode == SunsetMoves::EMode::Full) MeleeCooldown = FMath::Max(MeleeCooldown, MoveLength * 0.75f);          // (not faster than the move itself)
	if (Chosen->Mode == SunsetMoves::EMode::Full)
	{
		// the whole body: facing where the camera looks, standing where it is (the feet do the move)
		if (ACharacter* C = BodyChar.Get())
		{
			C->SetActorRotation(FRotator(0.0, CamRot.Yaw, 0.0));
			if (UCharacterMovementComponent* CM = C->GetCharacterMovement()) CM->StopMovementImmediately();
		}
		if (!bBodyStill)
		{
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetIgnoreMoveInput(true); bBodyStill = true; }
		}
	}
	return true;
}

// When the blows of the move just played land, in seconds from its start.
void ASunsetCityDirector::BlowTimes(bool bFeet, TArray<float>& Out) const
{
	Out.Reset();
	const TSharedPtr<const SunsetMoves::FMove> Playing = MoveBook.IsValid() ? MoveBook->Find(LastMove) : TSharedPtr<const SunsetMoves::FMove>();
	if (Playing.IsValid()) for (const double Lands : SunsetMoves::Strikes(*Playing, bFeet)) Out.Add(float(Lands));
	if (Out.Num() == 0) Out.Add(0.f);
}

// A shot: the gun comes up where the camera looks for a moment, and kicks.
void ASunsetCityDirector::BodyShot(float Strength)
{
	AimLinger = 0.6f;
	if (USunsetBodyAnim* A = BodyAnim()) A->Recoil(Strength);
}

void ASunsetCityDirector::UpdateBody(float Dt)
{
	AimLinger = FMath::Max(0.f, AimLinger - Dt);
	UpdateGoing(Dt);          // (over something, or along with a roll: SunsetCityJump.cpp)
	ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	USunsetBodyAnim* A = BodyAnim();
	if (BodyChar.IsValid() && (BodyChar.Get() != C || !A)) { EndBody(); A = nullptr; }          // (another character, or its animation changed)
	const bool bCan = C && bOnFoot && !bOtherPawn && ArmedPause <= 0.f && MoveBook.IsValid();
	if (!bCan) { if (A && !PlayerDown()) EndBody(); return; }

	// the weapon's hold: someone held as a shield, else the weapon's own, else (a gun) the single pose for it
	static const TCHAR* Holds[6] = { TEXT("Hold_Fists"), TEXT("Hold_Pistol"), TEXT("Hold_SMG"), TEXT("Hold_Shotgun"), TEXT("Hold_Rocket"), TEXT("Hold_Knife") };
	const int32 W = FMath::Clamp(Weapon, 0, 5);
	TSharedPtr<const SunsetMoves::FMove> Hold;
	if (Hostage.IsValid()) Hold = MoveBook->Find(W == 1 ? TEXT("Hold_HostagePistol") : W == 5 ? TEXT("Hold_HostageKnife") : TEXT("Hold_HostageHands"));
	if (!Hold.IsValid()) Hold = MoveBook->Find(Holds[W]);
	if (!Hold.IsValid() && W >= 2 && W <= 4) Hold = MoveBook->Find(TEXT("RifleAim"));
	if (!Hold.IsValid() && W >= 1 && W <= 4) Hold = MoveBook->Find(TEXT("PistolAim"));
	if (Hold.IsValid() && Hold->Frames.empty()) Hold.Reset();
	const bool bAim = bAiming || AimLinger > 0.f;
	// (a hold with no ready pose, the fists' guard, shows only while aiming)
	const bool bShow = Hold.IsValid() && (bAim || Hold->Ready != SunsetMoves::EReady::None);
	// running flat out, the way the body faces, with nothing aimed and no one held: Run_Sprint over City Sample's own run
	const UCharacterMovementComponent* Moving = C->GetCharacterMovement();
	const FVector Going = C->GetVelocity();
	const float Fast = float(Going.Size2D());
	const TSharedPtr<const FSunsetWay> Own = OwnWay();
	const TSharedPtr<const SunsetMoves::FMove> Flat = Own.IsValid() ? TSharedPtr<const SunsetMoves::FMove>() : MoveBook->Find(TEXT("Run_Sprint"));
	const bool bSprint = Flat.IsValid() && !bAim && !bDucking && !Hostage.IsValid() && Moving && Moving->IsMovingOnGround()
		&& Fast > (A && A->bSprinting && A->Sprint == Flat ? 400.f : 460.f) && FVector::DotProduct(Going.GetSafeNormal2D(), C->GetActorForwardVector()) > 0.6;

	// with a gun in hand (aimed, or carried low), or crouching: the legs, the back and the shoulders of someone who does it, from Epic's motion
	// capture. By which way the body goes against the way it faces (ahead, right, back, left: kept until well past the corner between two), and
	// by how fast: a walk and a jog mixed, and shorter steps when slower than a walk; standing, the stance.
	const bool bGun = W >= 1 && W <= 4 && Hold.IsValid() && !Hostage.IsValid();
	const TCHAR* Of = W == 2 || W == 3 || W == 4 ? TEXT("_Rifle") : TEXT("_Pistol");
	const auto Named = [&](const FString& What) { return MoveBook->Find(What + Of); };
	TSharedPtr<const SunsetMoves::FMove> Gait, Mate;
	float Share = 0.f, Turned = 0.f;
	if ((bGun || bDucking) && !bSprint && !Hostage.IsValid() && Moving && Moving->IsMovingOnGround() && Named(TEXT("WalkFwd")).IsValid())
	{
		const bool bGoes = Fast > (bGaitGoes ? 35.f : 55.f);
		bGaitGoes = bGoes;
		if (bGoes)
		{
			const float Side = float(FRotator::NormalizeAxis(Going.Rotation().Yaw - C->GetActorRotation().Yaw));
			if (FMath::Abs(FRotator::NormalizeAxis(Side - 90.f * float(GoingQuarter))) > 57.f) GoingQuarter = (FMath::RoundToInt(Side / 90.f) + 4) % 4;
			Turned = float(FMath::DegreesToRadians(FRotator::NormalizeAxis(Side - 90.f * float(GoingQuarter))));
		}
		static const TCHAR* Quarters[4] = { TEXT("Fwd"), TEXT("Right"), TEXT("Bwd"), TEXT("Left") };
		const FString Quarter = Quarters[FMath::Clamp(GoingQuarter, 0, 3)];
		TSharedPtr<const SunsetMoves::FMove> Stands = W == 3 ? MoveBook->Find(bAim ? TEXT("Aimed_Shotgun") : TEXT("Stand_Shotgun")) : Named(bAim ? TEXT("Aimed") : TEXT("Stand"));
		if (bDucking) Gait = Named(bGoes ? TEXT("Crouch") + Quarter : FString(TEXT("CrouchIdle")));
		else if (!bGoes) Gait = Stands;
		else
		{
			const TSharedPtr<const SunsetMoves::FMove> Walk = Named(TEXT("Walk") + Quarter), Jog = Named(TEXT("Jog") + Quarter);
			const TSharedPtr<const SunsetMoves::FRig> Fitted = A ? A->Rig : TSharedPtr<const SunsetMoves::FRig>();
			const float Leg = Fitted.IsValid() ? float(Fitted->LegLength) : 85.f;
			const auto Natural = [Leg](const TSharedPtr<const SunsetMoves::FMove>& M) { return M.IsValid() && M->Length() > 0.0 ? float(M->Stride / M->Length()) * Leg : 0.f; };
			const float WalkSpeed = Natural(Walk), JogSpeed = Natural(Jog);
			Gait = Walk.IsValid() ? Walk : Jog;
			if (Walk.IsValid() && Jog.IsValid() && JogSpeed > WalkSpeed + 10.f && Fast > WalkSpeed)
			{
				Mate = Jog;
				Share = FMath::Clamp((Fast - WalkSpeed) / (JogSpeed - WalkSpeed), 0.f, 1.f);
			}
			else if (Walk.IsValid() && Stands.IsValid() && Fast < WalkSpeed * 0.8f)
			{
				Mate = Stands;
				Share = FMath::Min(0.65f, 1.f - Fast / (WalkSpeed * 0.8f));
			}
		}
	}
	else bGaitGoes = false;

	// on the move with a gun aimed, which way you like: the legs of someone walking or running with a gun up, turned the way you go
	const TSharedPtr<const SunsetMoves::FMove> RunAimed = MoveBook->Find(TEXT("Run_Shoot")), WalkAimed = MoveBook->Find(TEXT("Walk_Shoot"));
	const bool bAimGoing = !Gait.IsValid() && bAim && bGun && RunAimed.IsValid() && WalkAimed.IsValid() && !bDucking
		&& Moving && Moving->IsMovingOnGround() && Fast > (A && A->bSprinting ? 50.f : 80.f);
	if (!A && (Own.IsValid() || bShow || bSprint || Gait.IsValid())) A = StartBody();
	if (!A) return;
	const bool bOwn = Own.IsValid() && !BodyDriver.IsValid();
	if (bOwn)
	{
		A->Way = Own;
		if (!A->bOneOff) OwnPace(C, Own.Get(), A->Rig.IsValid() ? A->Rig->LegLength : 85.0, Dt);
		// the head goes a little to where the camera looks
		A->bGlances = !bAim && !bDucking && !Hostage.IsValid();
		A->LooksAt = A->bLooks ? A->LooksAt : CamLoc + CamRot.Vector() * 1500.0;
	}
	const bool bAimRun = bAimGoing && Fast > (A->Sprint == RunAimed ? 180.f : 215.f);
	if (bSprint) A->Sprint = Flat;
	else if (Gait.IsValid()) A->Sprint = Gait;
	else if (bAimGoing) A->Sprint = bAimRun ? RunAimed : WalkAimed;
	A->SprintMate = bSprint ? TSharedPtr<const SunsetMoves::FMove>() : Mate;
	A->MateShare = bSprint ? 0.f : Share;
	A->bCycleArms = Gait.IsValid() && bGun && !bAim && W != 4;          // (the launcher stays on the shoulder)
	A->bBareArms = Gait.IsValid() && !bGun;
	A->bSprinting = bSprint || bAimGoing || Gait.IsValid();
	A->GroundSpeed = Fast;
	A->GoingWay = Gait.IsValid() ? Turned : bAimGoing ? float(FMath::DegreesToRadians(FRotator::NormalizeAxis(Going.Rotation().Yaw - C->GetActorRotation().Yaw))) : 0.f;
	A->SlowestRound = bSprint ? 1.45f : 0.3f;
	A->FastestRound = bSprint ? 2.4f : 2.8f;
	A->Kit = bGun || W == 5 ? SunsetGunParts::KitOf(W) : nullptr;
	A->SlidBack = W == 3 && Reload <= 0.f && HandGun.IsValid() && HandGun->IsShown() && HandGun->Kit ? float(HandGun->Now.Back * HandGun->Kit->Travel) : 0.f;

	if (Hold.IsValid()) A->HoldPose = Hold;
	A->bHolding = bShow;
	A->bAimed = bAim;
	// up or down as the camera looks, and left or right of where the body faces now (it turns to the camera while aiming)
	const float Up = FMath::Clamp(float(FRotator::NormalizeAxis(CamRot.Pitch)), -70.f, 70.f);
	const float Across = FMath::Clamp(float(FRotator::NormalizeAxis(CamRot.Yaw - C->GetActorRotation().Yaw)), -75.f, 75.f);
	A->AimPitch = FMath::DegreesToRadians(Up);
	A->AimYaw = FMath::DegreesToRadians(Across);
	FaceCamera(C, bAim && (!A->Does() || InJump()) && (!A->bWholeBody || A->bUnderHold));

	// the feet free again when a whole-body move is over
	if (bBodyStill && !A->bWholeBody)
	{
		bBodyStill = false;
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetIgnoreMoveInput(false);
	}
	// nothing held and nothing playing: City Sample's own animation back
	if (!bOwn && !bShow && !A->bSprinting && !A->IsBusy() && !PlayerDown()) EndBody();
}

// Where this character's right hand holds a weapon built from shapes (its barrel along x, its top along z, the middle of its grip at its origin),
// worked out from the hand itself.
bool ASunsetCityDirector::GunGrip(USkeletalMeshComponent* Hand, int32 ForWeapon, FTransform& Out) const
{
	if (!Hand || !MoveBook.IsValid()) return false;
	const TSharedPtr<const SunsetMoves::FRig> Fitted = MoveBook->RigFor(Hand->GetSkeletalMeshAsset());
	SunsetMoves::FMove Held;
	if (const SunsetGunParts::FKit* Kit = SunsetGunParts::KitOf(ForWeapon)) SunsetGunParts::Fit(Held, *Kit, true);
	SunsetMoves::FVec Along, Top, Grip;
	if (!Fitted.IsValid() || !SunsetMoves::GunInHand(*Fitted, 1, Along, Top, Grip, &Held)) return false;
	const SunsetMoves::FRot Q = SunsetMoves::Normal(SunsetMoves::FromAxes(Along, Top)
		* SunsetMoves::Inverse(SunsetMoves::FromAxes(SunsetMoves::Make(1, 0, 0), SunsetMoves::Make(0, 0, 1))));
	Out = FTransform(FQuat(Q.X, Q.Y, Q.Z, Q.W), FVector(Grip.X, Grip.Y, Grip.Z));
	return true;
}
