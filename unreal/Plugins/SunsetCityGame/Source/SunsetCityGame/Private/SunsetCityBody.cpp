// Moves made from videos, on the player (SunsetCityBodyAnim does the posing; SunsetCityMoves.h the arithmetic).
//
// unreal/tools/video_to_move.py turns a video of someone doing a move into a file in the plugin's Moves folder: which way each part of
// the body points, frame by frame. A file's name says what it is for, by the part before "_": Kick_Front and Kick_Knee are both kicks
// (one of them is picked each time), Punch_Hook a punch, Stab_Lunge the knife. PistolAim is the gun hand's pose: held low and ready with a
// gun in hand, raised where the camera looks while aiming or shooting (RifleAim, if there is one, for the other guns).
//
// While one plays, or a gun is in hand, the player's animation is Sunset City's body animation: City Sample's own animation goes on
// moving the body (on a hidden copy of the mesh), and the moves are put on over it. Lyra's animations are not played on the player when
// they were made for another skeleton (City Sample's MetaHumans are not Lyra's mannequin): played by bone name, they twist the arms.
#include "SunsetCityDirector.h"
#include "SunsetCityBodyAnim.h"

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

void ASunsetCityDirector::LoadMoves()
{
	MoveBook = MakeShared<FSunsetMoveBook>();
	const FString Dir = FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("SunsetCityGame"), TEXT("Moves"));
	TArray<FString> Found;
	IFileManager::Get().FindFiles(Found, *FPaths::Combine(Dir, TEXT("*.txt")), true, false);
	Found.Sort();
	for (const FString& File : Found)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(Dir, File))) continue;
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
		MoveBook->ByName.Add(MoveName, Read);
		MoveBook->Groups.FindOrAdd(Group).Add(Read);
		UE_LOG(LogTemp, Log, TEXT("Sunset City: move %s (%s, %d frames, %.2f s)"), *MoveName,
			Read->Mode == SunsetMoves::EMode::Full ? TEXT("the whole body") : Read->Mode == SunsetMoves::EMode::Upper ? TEXT("the upper body") : TEXT("a pose held"),
			int32(Read->Frames.size()), Read->Length());
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City: %d moves from %s"), MoveBook->ByName.Num(), *Dir);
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
	USkeletalMeshComponent* M = C ? C->GetMesh() : nullptr;
	if (M && D) M->RemoveTickPrerequisiteComponent(D);
	if (M && Cast<USunsetBodyAnim>(M->GetAnimInstance()) && BodyOrigClass) M->SetAnimInstanceClass(BodyOrigClass);
	if (D) D->DestroyComponent();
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

// A move for Group (Kick, Punch, Stab, ...), if there is one: true if it plays.
bool ASunsetCityDirector::PlayMove(const TCHAR* Group)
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
	LastMove = UTF8_TO_TCHAR(Chosen->Name.c_str());
	A->PlayMove(Chosen, 1.f);
	MeleeCooldown = FMath::Max(MeleeCooldown, float(Chosen->Length()) * 0.75f);          // (not faster than the move itself)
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

// A shot: the gun comes up where the camera looks for a moment, and kicks.
void ASunsetCityDirector::BodyShot(float Strength)
{
	AimLinger = 0.6f;
	if (USunsetBodyAnim* A = BodyAnim()) A->Recoil(Strength);
}

void ASunsetCityDirector::UpdateBody(float Dt)
{
	AimLinger = FMath::Max(0.f, AimLinger - Dt);
	ACharacter* C = Cast<ACharacter>(PlayerPawn.Get());
	USunsetBodyAnim* A = BodyAnim();
	if (BodyChar.IsValid() && (BodyChar.Get() != C || !A)) { EndBody(); A = nullptr; }          // (another character, or its animation changed)
	const bool bCan = C && bOnFoot && !bOtherPawn && ArmedPause <= 0.f && MoveBook.IsValid();
	if (!bCan) { if (A) EndBody(); return; }

	// the gun hand's pose: the gun's own if there is one, else the pistol's
	TSharedPtr<const SunsetMoves::FMove> Hold;
	if (Weapon >= 1 && Weapon <= 4)
	{
		if (Weapon >= 2) Hold = MoveBook->Find(TEXT("RifleAim"));
		if (!Hold.IsValid()) Hold = MoveBook->Find(TEXT("PistolAim"));
	}
	if (!A && Hold.IsValid()) A = StartBody();
	if (!A) return;

	const bool bAim = bAiming || AimLinger > 0.f;
	A->HoldPose = Hold;
	A->bHolding = Hold.IsValid();
	A->bAimed = bAim;
	// up or down as the camera looks, and left or right of where the body faces now (it turns to the camera while aiming)
	const float Up = FMath::Clamp(float(FRotator::NormalizeAxis(CamRot.Pitch)), -70.f, 70.f);
	const float Across = FMath::Clamp(float(FRotator::NormalizeAxis(CamRot.Yaw - C->GetActorRotation().Yaw)), -75.f, 75.f);
	A->AimPitch = FMath::DegreesToRadians(Up);
	A->AimYaw = FMath::DegreesToRadians(Across);
	FaceCamera(C, bAim && !A->bWholeBody);

	// the feet free again when a whole-body move is over
	if (bBodyStill && !A->bWholeBody)
	{
		bBodyStill = false;
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetIgnoreMoveInput(false);
	}
	// nothing held and nothing playing: City Sample's own animation back
	if (!Hold.IsValid() && !A->IsBusy()) EndBody();
}

// Where this character's right hand holds a gun, worked out from the hand itself (its knuckles): the gun's barrel along the hand, its top
// on the index finger's side, its grip (the gun's origin, Ahead cm behind its middle) in the palm. Gun: Lyra's model (its barrel found by
// its muzzle socket, else by its longest side), or none for a plain shape along x.
bool ASunsetCityDirector::GunGrip(USkeletalMeshComponent* Hand, const USkeletalMesh* Gun, float Ahead, FTransform& Out) const
{
	if (!Hand || !MoveBook.IsValid()) return false;
	const TSharedPtr<const SunsetMoves::FRig> Fitted = MoveBook->RigFor(Hand->GetSkeletalMeshAsset());
	SunsetMoves::FVec Along, Top, Grip;
	if (!Fitted.IsValid() || !SunsetMoves::GunInHand(*Fitted, 1, Along, Top, Grip)) return false;

	// the gun's own barrel and top
	FVector Barrel(1.0, 0.0, 0.0);
	if (Gun)
	{
		const FReferenceSkeleton& RefSkel = Gun->GetRefSkeleton();
		bool bMuzzle = false;
		for (const TCHAR* Name : { TEXT("Muzzle"), TEXT("MuzzleFlash"), TEXT("muzzle"), TEXT("Muzzle_Socket") })
		{
			const USkeletalMeshSocket* S = Gun->FindSocket(FName(Name));
			int32 B = S ? RefSkel.FindBoneIndex(S->BoneName) : INDEX_NONE;
			if (B == INDEX_NONE) continue;
			FTransform Place(S->RelativeRotation, S->RelativeLocation, S->RelativeScale);
			for (; B != INDEX_NONE; B = RefSkel.GetParentIndex(B)) Place = Place * RefSkel.GetRefBonePose()[B];
			Barrel = Place.GetLocation();
			bMuzzle = Barrel.SizeSquared() > 1.0;
			if (bMuzzle) break;
		}
		if (!bMuzzle)
		{
			const FBox Box = Gun->GetBounds().GetBox();
			Barrel = Box.Max.GetAbs().ComponentMax(Box.Min.GetAbs());
			const int32 Longest = Barrel.X >= Barrel.Y && Barrel.X >= Barrel.Z ? 0 : Barrel.Y >= Barrel.Z ? 1 : 2;
			Barrel = FVector::ZeroVector;
			Barrel[Longest] = FMath::Abs(Box.Max[Longest]) >= FMath::Abs(Box.Min[Longest]) ? 1.0 : -1.0;
		}
		// (the axis it lies along most)
		const FVector Most = Barrel.GetAbs();
		const int32 Axis = Most.X >= Most.Y && Most.X >= Most.Z ? 0 : Most.Y >= Most.Z ? 1 : 2;
		const double Ahead1 = Barrel[Axis] >= 0.0 ? 1.0 : -1.0;
		Barrel = FVector::ZeroVector;
		Barrel[Axis] = Ahead1;
	}
	const FVector GunUp = FMath::Abs(Barrel.Z) > 0.5 ? FVector(1.0, 0.0, 0.0) : FVector(0.0, 0.0, 1.0);

	const SunsetMoves::FRot Want = SunsetMoves::FromAxes(Along, Top);
	const SunsetMoves::FRot Has = SunsetMoves::FromAxes(SunsetMoves::Make(Barrel.X, Barrel.Y, Barrel.Z), SunsetMoves::Make(GunUp.X, GunUp.Y, GunUp.Z));
	const SunsetMoves::FRot Q = SunsetMoves::Normal(Want * SunsetMoves::Inverse(Has));
	const SunsetMoves::FVec At = Grip + Along * double(Ahead);
	Out = FTransform(FQuat(Q.X, Q.Y, Q.Z, Q.W), FVector(At.X, At.Y, At.Z));
	return true;
}
