// The weapon in the player's hand: Lyra's model where there is one (SunsetCityLyra.cpp), otherwise a model built here from the engine's simple
// shapes (SunsetCityGunLooks.h; the rocket launcher always, as Lyra has none), and every weapon in its own skin, Lyra's models too.
#include "SunsetCityDirector.h"
#include "SunsetCityGunLooks.h"

#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/Package.h"
#if WITH_EDITOR
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNoise.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#endif

static TAutoConsoleVariable<int32> CVarScGunModel(TEXT("sc.GunModel"), 1, TEXT("Show the gun or knife in the player's right hand (1) or not (0)."));
static TAutoConsoleVariable<int32> CVarScGunSkins(TEXT("sc.GunSkins"), 1,
	TEXT("Lyra's gun models in Sunset City's skins (1) or as Lyra made them (0). Takes effect when the weapon is next changed."));

namespace SunsetGuns
{
#if WITH_EDITOR
	template <typename T> T* AddNode(UMaterial* Mat)
	{
		T* Node = NewObject<T>(Mat);
		Mat->GetExpressionCollection().AddExpression(Node);
		return Node;
	}
#endif

	// The skins' material, made here like the light bar's (the plugin brings no assets; City Sample is played from the editor's program, which
	// can make materials as it runs): lit, "Color" with blotches of "Color2" where a noise over the model's own space is high ("Tile": how many
	// blotches to a unit of that space, along each of its axes), "Metal" and "Rough". Anywhere else the engine's plain shape material stands in,
	// in "Color".
	UMaterialInterface* MakeSkinMaterial()
	{
#if WITH_EDITOR
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->SetShadingModel(MSM_DefaultLit);
		UMaterialExpressionVectorParameter* First = AddNode<UMaterialExpressionVectorParameter>(Mat);
		First->ParameterName = TEXT("Color");
		First->DefaultValue = FLinearColor(0.5f, 0.5f, 0.5f, 1.f);
		UMaterialExpressionVectorParameter* Second = AddNode<UMaterialExpressionVectorParameter>(Mat);
		Second->ParameterName = TEXT("Color2");
		Second->DefaultValue = FLinearColor(0.5f, 0.5f, 0.5f, 1.f);
		UMaterialExpressionVectorParameter* Tile = AddNode<UMaterialExpressionVectorParameter>(Mat);
		Tile->ParameterName = TEXT("Tile");
		Tile->DefaultValue = FLinearColor(0.f, 0.f, 0.f, 1.f);
		UMaterialExpressionScalarParameter* Metal = AddNode<UMaterialExpressionScalarParameter>(Mat);
		Metal->ParameterName = TEXT("Metal");
		Metal->DefaultValue = 0.f;
		UMaterialExpressionScalarParameter* Rough = AddNode<UMaterialExpressionScalarParameter>(Mat);
		Rough->ParameterName = TEXT("Rough");
		Rough->DefaultValue = 0.5f;

		// where on the model (its own space, so the blotches go with it), spread to the blotches' size
		UMaterialExpressionWorldPosition* WorldPos = AddNode<UMaterialExpressionWorldPosition>(Mat);
		UMaterialExpressionTransformPosition* LocalPos = AddNode<UMaterialExpressionTransformPosition>(Mat);
		LocalPos->Input.Connect(0, WorldPos);
		LocalPos->TransformSourceType = TRANSFORMPOSSOURCE_World;
		LocalPos->TransformType = TRANSFORMPOSSOURCE_Local;
		UMaterialExpressionMultiply* Spread = AddNode<UMaterialExpressionMultiply>(Mat);
		Spread->A.Connect(0, LocalPos);
		Spread->B.Connect(0, Tile);
		// the blotches: a noise, steepened and cut to 0..1 so that they have edges
		UMaterialExpressionNoise* Blotches = AddNode<UMaterialExpressionNoise>(Mat);
		Blotches->Position.Connect(0, Spread);
		Blotches->Scale = 1.f;
		Blotches->Levels = 2;
		Blotches->OutputMin = -4.f;
		Blotches->OutputMax = 4.f;
		UMaterialExpressionSaturate* Edge = AddNode<UMaterialExpressionSaturate>(Mat);
		Edge->Input.Connect(0, Blotches);
		UMaterialExpressionLinearInterpolate* Mix = AddNode<UMaterialExpressionLinearInterpolate>(Mat);
		Mix->A.Connect(0, First);
		Mix->B.Connect(0, Second);
		Mix->Alpha.Connect(0, Edge);

		Mat->GetEditorOnlyData()->BaseColor.Connect(0, Mix);
		Mat->GetEditorOnlyData()->Metallic.Connect(0, Metal);
		Mat->GetEditorOnlyData()->Roughness.Connect(0, Rough);
		Mat->PostEditChange();
		return Mat;
#else
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
#endif
	}

	// One paint of a look, on a part stretched by Stretch (its scale: the blotches keep their size in centimetres on every part).
	UMaterialInstanceDynamic* PaintOf(UMaterialInterface* Base, UObject* Outer, const SunsetGunLooks::FPaint& Pick, const FVector& Stretch)
	{
		if (!Base) return nullptr;
		UMaterialInstanceDynamic* Dyn = UMaterialInstanceDynamic::Create(Base, Outer);
		if (!Dyn) return nullptr;
		const bool bBlotched = Pick.Blotch > 0.f;
		const double Per = bBlotched ? 1.0 / double(Pick.Blotch) : 0.0;
		Dyn->SetVectorParameterValue(TEXT("Color"), FLinearColor(Pick.R, Pick.G, Pick.B));
		Dyn->SetVectorParameterValue(TEXT("Color2"), bBlotched ? FLinearColor(Pick.R2, Pick.G2, Pick.B2) : FLinearColor(Pick.R, Pick.G, Pick.B));
		Dyn->SetVectorParameterValue(TEXT("Tile"), FLinearColor(float(Stretch.X * Per), float(Stretch.Y * Per), float(Stretch.Z * Per)));
		Dyn->SetScalarParameterValue(TEXT("Metal"), Pick.Metal);
		Dyn->SetScalarParameterValue(TEXT("Rough"), Pick.Rough);
		return Dyn;
	}
}

void ASunsetCityDirector::UpdateGunModel()
{
	const bool bShow = bOnFoot && Weapon != 0 && CVarScGunModel.GetValueOnGameThread() != 0;
	USkeletalMeshComponent* Hand = nullptr;
	if (bShow && PlayerPawn.Get())
	{
		TArray<USkeletalMeshComponent*> Meshes;
		PlayerPawn->GetComponents<USkeletalMeshComponent>(Meshes);
		for (USkeletalMeshComponent* M : Meshes) if (M && !M->ComponentHasTag(TEXT("SunsetBodyDriver")) && M->DoesSocketExist(TEXT("hand_r"))) { Hand = M; break; }
	}
	const bool bLyra = Hand && LyraGunModel(Hand);
	if (!bLyra && GunSkel) GunSkel->SetVisibility(false);
	if (bLyra || !Hand)
	{
		if (GunRoot) GunRoot->SetVisibility(false, true);
		return;
	}
	if (!GunRoot)
	{
		GunRoot = NewObject<USceneComponent>(this);
		GunRoot->SetMobility(EComponentMobility::Movable);
		GunRoot->RegisterComponent();
	}
	if (GunRoot->GetAttachParent() != Hand || GunModelFor != Weapon) BuildGun(Hand);
	if (!GunRoot->IsVisible()) GunRoot->SetVisibility(true, true);
	// (the rocket shows in the launcher only while it is loaded)
	const SunsetGunLooks::FLook* LookNow = SunsetGunLooks::LookOf(GunModelFor);
	for (int32 i = 0; LookNow && i < LookNow->NumParts && i < GunParts.Num(); ++i)
	{
		if (LookNow->Parts[i].bRound && GunParts[i]) GunParts[i]->SetVisibility(Mag[FMath::Clamp(GunModelFor, 0, 5)] > 0);
	}
}

// The weapon in hand built from simple shapes, held as this character's own hand closes (if its hand can be told; else along the hand bone).
void ASunsetCityDirector::BuildGun(USkeletalMeshComponent* Hand)
{
	GunModelFor = Weapon;
	GunRoot->AttachToComponent(Hand, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
	FTransform Grip;
	GunRoot->SetRelativeTransform(GunGrip(Hand, nullptr, 0.f, Grip) ? Grip : FTransform::Identity);
	if (!GunSkin) GunSkin = SunsetGuns::MakeSkinMaterial();
	if (!Cylinder) Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	const SunsetGunLooks::FLook* LookNow = SunsetGunLooks::LookOf(Weapon);
	const int32 NumNow = LookNow ? LookNow->NumParts : 0;
	for (int32 i = 0; i < FMath::Max(NumNow, GunParts.Num()); ++i)
	{
		if (i >= NumNow) { if (i < GunParts.Num() && GunParts[i]) GunParts[i]->SetStaticMesh(nullptr); continue; }
		const SunsetGunLooks::FPart& Piece = LookNow->Parts[i];
		UStaticMesh* Shape = Piece.Shape == SunsetGunLooks::EShape::Tube ? Cylinder.Get() : Piece.Shape == SunsetGunLooks::EShape::Ball ? Sphere.Get() : Cube.Get();
		if (!Shape) Shape = Cube.Get();          // (a box stands in)
		if (i >= GunParts.Num()) GunParts.Add(nullptr);
		UStaticMeshComponent* Comp = GunParts[i];
		if (!Comp)
		{
			Comp = NewObject<UStaticMeshComponent>(this);
			Comp->SetMobility(EComponentMobility::Movable);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetCastShadow(true);
			Comp->RegisterComponent();
			Comp->AttachToComponent(GunRoot, FAttachmentTransformRules::KeepRelativeTransform);
			GunParts[i] = Comp;
		}
		Comp->SetStaticMesh(Shape);
		if (!Shape) continue;
		// the shape's own box put on the part's: a tube's axis is its own z, turned to lie along the barrel (x)
		const FBox Box = Shape->GetBoundingBox();
		const FVector Size = Box.GetSize(), Mid = Box.GetCenter();
		const bool bLying = Piece.Shape == SunsetGunLooks::EShape::Tube && Shape == Cylinder.Get();
		const FQuat Lie = bLying ? FQuat::FindBetweenNormals(FVector::UpVector, FVector::ForwardVector) : FQuat::Identity;
		const FVector Want = bLying ? FVector(Piece.High, Piece.Wide, Piece.Long) : FVector(Piece.Long, Piece.Wide, Piece.High);
		const FVector Stretch(Want.X / FMath::Max(Size.X, 1.0), Want.Y / FMath::Max(Size.Y, 1.0), Want.Z / FMath::Max(Size.Z, 1.0));
		const FQuat Turn = FQuat(FRotator(Piece.Pitch, 0.f, 0.f)) * Lie;
		const FVector At = FVector(Piece.X, Piece.Y, Piece.Z) - Turn.RotateVector(Mid * Stretch);
		Comp->SetRelativeTransform(FTransform(Turn, At, Stretch));
		const int32 Which = FMath::Clamp(Piece.Paint, 0, LookNow->NumPaints - 1);
		Comp->SetMaterial(0, SunsetGuns::PaintOf(GunSkin, Comp, LookNow->Paints[Which], Stretch));
		Comp->SetVisibility(true);
	}
}

// A Lyra gun in the skin of the weapon it stands for (the first of the look's paints, the skin itself, on all of it).
void ASunsetCityDirector::SkinLyraGun(USkeletalMeshComponent* LyraGun, int32 ForWeapon)
{
	if (!LyraGun) return;
	LyraGun->EmptyOverrideMaterials();
	const SunsetGunLooks::FLook* LookNow = SunsetGunLooks::LookOf(ForWeapon);
	if (!LookNow || LookNow->NumPaints < 1 || CVarScGunSkins.GetValueOnGameThread() == 0) return;
	if (!GunSkin) GunSkin = SunsetGuns::MakeSkinMaterial();
	for (int32 i = 0; i < LyraGun->GetNumMaterials(); ++i)
	{
		LyraGun->SetMaterial(i, SunsetGuns::PaintOf(GunSkin, LyraGun, LookNow->Paints[0], FVector::OneVector));
	}
}

// Where a shot leaves the built model, if that is in the hand.
bool ASunsetCityDirector::BuiltMuzzle(FVector& Out) const
{
	if (!GunRoot || !GunRoot->IsVisible()) return false;
	const SunsetGunLooks::FLook* LookNow = SunsetGunLooks::LookOf(GunModelFor);
	if (!LookNow || LookNow->MuzzleX <= 0.f) return false;
	Out = GunRoot->GetComponentTransform().TransformPosition(FVector(LookNow->MuzzleX, 0.f, LookNow->MuzzleZ));
	return true;
}
