#include "SunsetCitySteps.h"

#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarScFeet(TEXT("sc.Feet"), 1,
	TEXT("Sunset City: 1: a foot that is on the ground stays where it came down, on steps, kerbs and slopes too; 0: as it was recorded."), ECVF_Default);

void SunsetSteps::Weigh(UCharacterMovementComponent* CM, const FSunsetWay& Way, double Leg, float Most)
{
	if (!CM || Way.Walk <= 0.0) return;
	const double Run = (Way.Run > 0.0 ? Way.Run : Way.Walk * 2.2) * Leg, Sprint = (Way.Sprint > 0.0 ? Way.Sprint : Way.Run > 0.0 ? Way.Run * 1.35 : Way.Walk * 3.0) * Leg;
	const SunsetGait::FDrive D = SunsetGait::DriveAt(CM->Velocity.Size2D(), double(Most), Run, Sprint);
	CM->MaxWalkSpeed = Most;
	CM->MaxAcceleration = float(D.Speeds);
	CM->GroundFriction = float(D.Grip);
	CM->bUseSeparateBrakingFriction = true;
	CM->BrakingFriction = 0.f;
	CM->BrakingDecelerationWalking = float(CM->GetCurrentAcceleration().IsNearlyZero() ? D.Brakes : D.Eases);
}

void FSunsetStepsPose::Update(const TSharedPtr<const FSunsetWay>& InWay, const TSharedPtr<const SunsetMoves::FRig>& Rig, const USkeletalMeshComponent* Mesh, float Dt, bool bUnder)
{
	if (InWay != Way)
	{
		Way = InWay;
		Gait.Use(Way.IsValid() ? &Way->Steps : nullptr);
	}
	const ACharacter* Who = Mesh ? Cast<ACharacter>(Mesh->GetOwner()) : nullptr;
	const UCharacterMovementComponent* CM = Who ? Who->GetCharacterMovement() : nullptr;
	if (!Way.IsValid() || !Rig.IsValid() || !CM || Dt <= 0.f) { Gait.Stop(); bFoot = false; return; }
	Since += Dt;
	if (bWasUnder && !bUnder) Gait.Stop();          // (it begins anew, from where the feet are)
	bWasUnder = bUnder;

	// where the game has them, and where they will be if they go on as they mean to
	const FTransform& Place = Mesh->GetComponentTransform();
	const double Scale = FMath::Max(0.1, double(Place.GetScale3D().Z));
	const FVector Fwd = Place.TransformVectorNoScale(FVector(Rig->Fwd.X, Rig->Fwd.Y, Rig->Fwd.Z));
	const FVector Here = Place.GetLocation();
	SunsetGait::FNow Now;
	Now.X = Here.X;
	Now.Y = Here.Y;
	Now.Yaw = FMath::Atan2(Fwd.Y, Fwd.X);
	Now.VelX = CM->Velocity.X;
	Now.VelY = CM->Velocity.Y;
	Now.Leg = Rig->LegLength * Scale;
	// (where their feet are, as they were shown last)
	const TArray<FTransform>& Bones = Mesh->GetComponentSpaceTransforms();
	bool bKnown = true;
	for (int32 K = 0; K < 2; ++K)
	{
		const int32 Ball = Rig->BallBone[K] >= 0 ? Rig->BallBone[K] : Rig->Bone[K ? SunsetMoves::FootR : SunsetMoves::FootL];
		if (!Bones.IsValidIndex(Ball)) { bKnown = false; break; }
		const FVector P = Bones[Ball].GetLocation();
		const SunsetMoves::FVec V = SunsetMoves::Make(P.X, P.Y, P.Z), Rest = Rig->At(Ball);
		const SunsetMoves::FVec Is = SunsetMoves::Make(SunsetMoves::Dot(V, Rig->Fwd), SunsetMoves::Dot(V, Rig->Right), SunsetMoves::Dot(V - Rest, Rig->Up)) * (1.0 / Rig->LegLength);
		const double C = FMath::Cos(Now.Yaw), S = FMath::Sin(Now.Yaw);
		const SunsetMoves::FVec Goes = SunsetMoves::Make((Now.VelX * C + Now.VelY * S) / Now.Leg, (Now.VelY * C - Now.VelX * S) / Now.Leg, 0.0);
		FootGoes[K] = bFoot ? FootGoes[K] * 0.5 + ((Is - FootWas[K]) * (1.0 / double(Dt)) + Goes) * 0.5 : Goes;
		FootWas[K] = Now.Foot[K] = Is;
		Now.FootGoes[K] = FootGoes[K];
	}
	bFoot = Now.bFeet = bKnown;
	Now.Dice = unsigned(FMath::Rand()) ^ (unsigned(FMath::Rand()) << 15);
	SunsetGait::FDrive D;
	D.Most = CM->GetMaxSpeed();
	D.Speeds = FMath::Max(1.f, CM->GetMaxAcceleration());
	D.Grip = CM->GroundFriction;
	D.BrakeGrip = (CM->bUseSeparateBrakingFriction ? CM->BrakingFriction : CM->GroundFriction) * CM->BrakingFrictionFactor;
	const bool bWeighed = CM->bUseSeparateBrakingFriction && CM->BrakingFriction == 0.f;
	D.Brakes = bWeighed ? SunsetGait::FDrive().Brakes : double(CM->BrakingDecelerationWalking);
	D.Eases = bWeighed ? SunsetGait::FDrive().Eases : double(CM->BrakingDecelerationWalking);
	D.bFixed = !CM->bOrientRotationToMovement;
	const FVector Push = CM->GetCurrentAcceleration() / D.Speeds;
	SunsetGait::Foresee(Now.VelX, Now.VelY, Push.X, Push.Y, Gait.bOn ? Gait.BodyYaw : Now.Yaw, Now.Yaw, D, Now.Will);
	Gait.Tick(Now, double(Dt));

	// standing for a while: now and then they shift about, stretch, look round
	if (Gait.Stood > 1.0 && Way->Asides.Num() > 0)
	{
		AsideIn -= Dt;
		if (AsideIn <= 0.f)
		{
			Gait.Ask(Way->Asides[FMath::RandRange(0, Way->Asides.Num() - 1)]);
			AsideIn = FMath::FRandRange(7.f, 18.f);
		}
	}
	else AsideIn = FMath::Max(AsideIn, FMath::FRandRange(4.f, 9.f));

	// the ground under each foot, near enough to be seen
	At = SunsetGait::FPlace(Here.X / Scale, Here.Y / Scale, Now.Yaw);
	const bool bOnIt = CM->IsMovingOnGround() || CM->MovementMode == MOVE_None;          // (none: put in a room, to stay where they are)
	UWorld* W = Mesh->GetWorld();
	const APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	FVector Eye = Here;
	FRotator Look;
	if (PC) PC->GetPlayerViewPoint(Eye, Look);
	const bool bNear = bOnIt && W && CVarScFeet.GetValueOnGameThread() > 0 && FVector::DistSquared(Eye, Here) < FMath::Square(2500.0);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetFeet), false, Who);
	for (int32 K = 0; K < 2; ++K)
	{
		Down[K] = Gait.Down[K] && bOnIt && CVarScFeet.GetValueOnGameThread() > 0;
		Ground[K] = 0.0;
		Slope[K] = Rig->Up;
		const int32 Ball = Rig->BallBone[K] >= 0 ? Rig->BallBone[K] : Rig->Bone[K ? SunsetMoves::FootR : SunsetMoves::FootL];
		if (!bNear || Ball >= Mesh->GetNumBones()) continue;
		const FVector P = Mesh->GetBoneTransform(Ball).GetLocation();
		FHitResult Hit;
		if (!W->LineTraceSingleByChannel(Hit, FVector(P.X, P.Y, Here.Z + 48.0), FVector(P.X, P.Y, Here.Z - 55.0), ECC_Visibility, Q)) continue;
		if (Hit.bStartPenetrating || Cast<APawn>(Hit.GetActor()) || Hit.ImpactNormal.Z < 0.6) continue;
		Ground[K] = (Hit.ImpactPoint.Z - Here.Z) / Scale;
		const FVector N = Place.InverseTransformVectorNoScale(Hit.ImpactNormal);
		Slope[K] = SunsetMoves::Make(N.X, N.Y, N.Z);
	}
}

void FSunsetStepsPose::Put(const SunsetMoves::FRig& Rig, SunsetMoves::FPose& Posed, std::vector<SunsetMoves::FXf>& Base)
{
	Posed.From(Rig, Base);
	const SunsetMoves::FFrame& F = Gait.Shown;
	SunsetMoves::Apply(Rig, Posed, F, SunsetMoves::EMode::Full);
	for (int32 K = 0; K < 2; ++K) SunsetMoves::PoseFingers(Rig, Posed, K, F.Fingers[K].bAny ? F.Fingers[K] : SunsetMoves::HandOf(SunsetMoves::EHand::Rest), 1.0);
	if (Seen != Gait.Begun) { Seen = Gait.Begun; Feet.Clear(); }
	if (CVarScFeet.GetValueOnAnyThread() > 0)
		Feet.Plant(Rig, Posed, At, Down, Gait.Stride, Gait.WayX, Gait.WayY, Ground, double(FMath::Clamp(Since, 0.001f, 0.1f)), 1.0, Slope);
	Since = 0.f;
	Base = Posed.Local;
}
