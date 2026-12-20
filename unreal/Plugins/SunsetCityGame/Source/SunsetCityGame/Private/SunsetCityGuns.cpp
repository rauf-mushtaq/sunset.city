// The weapon in the player's hand: Lyra's model where there is one (SunsetCityLyra.cpp), otherwise a mesh built here from the models in
// SunsetCityGunMesh.h (the rocket launcher always, as Lyra has none), and every weapon in its own skin, Lyra's models too.
#include "SunsetCityDirector.h"
#include "SunsetCityGunMesh.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/Package.h"
#if WITH_EDITOR
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNoise.h"
#include "Materials/MaterialExpressionOneMinus.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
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

	UMaterialExpression* AddColour(UMaterial* Mat, const TCHAR* Called, const FLinearColor& Default)
	{
		UMaterialExpressionVectorParameter* Node = AddNode<UMaterialExpressionVectorParameter>(Mat);
		Node->ParameterName = Called;
		Node->DefaultValue = Default;
		return Node;
	}

	UMaterialExpression* AddNumber(UMaterial* Mat, const TCHAR* Called, float Default)
	{
		UMaterialExpressionScalarParameter* Node = AddNode<UMaterialExpressionScalarParameter>(Mat);
		Node->ParameterName = Called;
		Node->DefaultValue = Default;
		return Node;
	}

	// A times B (output OutA of A: a vertex colour's channel), A times a number, A plus a number
	UMaterialExpression* Times(UMaterial* Mat, UMaterialExpression* A, UMaterialExpression* B, int32 OutA = 0)
	{
		UMaterialExpressionMultiply* Node = AddNode<UMaterialExpressionMultiply>(Mat);
		Node->A.Connect(OutA, A);
		Node->B.Connect(0, B);
		return Node;
	}

	UMaterialExpression* TimesBy(UMaterial* Mat, UMaterialExpression* A, float By, int32 OutA = 0)
	{
		UMaterialExpressionMultiply* Node = AddNode<UMaterialExpressionMultiply>(Mat);
		Node->A.Connect(OutA, A);
		Node->ConstB = By;
		return Node;
	}

	UMaterialExpression* PlusBy(UMaterial* Mat, UMaterialExpression* A, float By)
	{
		UMaterialExpressionAdd* Node = AddNode<UMaterialExpressionAdd>(Mat);
		Node->A.Connect(0, A);
		Node->ConstB = By;
		return Node;
	}

	UMaterialExpression* Clamp01(UMaterial* Mat, UMaterialExpression* A)
	{
		UMaterialExpressionSaturate* Node = AddNode<UMaterialExpressionSaturate>(Mat);
		Node->Input.Connect(0, A);
		return Node;
	}

	// from A to B (or to the number ToB, if no B) as much as Alpha
	UMaterialExpression* Blend(UMaterial* Mat, UMaterialExpression* A, UMaterialExpression* B, float ToB, UMaterialExpression* Alpha)
	{
		UMaterialExpressionLinearInterpolate* Node = AddNode<UMaterialExpressionLinearInterpolate>(Mat);
		Node->A.Connect(0, A);
		if (B) Node->B.Connect(0, B);
		Node->ConstB = ToB;
		Node->Alpha.Connect(0, Alpha);
		return Node;
	}

	// a smooth noise over a place, about -1 to 1 (two octaves; not the folded "turbulence", which has no blotches)
	UMaterialExpression* NoiseAt(UMaterial* Mat, UMaterialExpression* Where)
	{
		UMaterialExpressionNoise* Node = AddNode<UMaterialExpressionNoise>(Mat);
		Node->Position.Connect(0, Where);
		Node->Scale = 1.f;
		Node->bTurbulence = false;
		Node->Levels = 2;
		Node->OutputMin = -1.f;
		Node->OutputMax = 1.f;
		return Node;
	}
#endif

	// The skins' material, made here like the light bar's (the plugin brings no assets; City Sample is played from the editor's program, which
	// can make materials as it runs). Lit; over the model's own space (so the paint goes with it, in centimetres):
	//   a camouflage: "Color" with blotches of "Color2" where a noise is high and of "Color3" where another is ("Third": 1 for a third
	//   colour), "Tile" blotches to a centimetre along each axis (wood and patterned steel: stretched along the barrel), edges as sharp as "Edge";
	//   "Metal" and "Rough" (the roughness varying a little, as a used finish does);
	//   worn edges: where the mesh marks an edge (vertex colour red), in patches, "Bare" shows through, "BareMetal" metal, as much as "Wear";
	//   bores and ports (vertex colour green) dark; "Marks" 0 ignores the vertex colours (Lyra's models, which have their own);
	//   "NormalMap" (flat; Lyra's own for Lyra's models).
	// Anywhere else the engine's plain shape material stands in, in "Color".
	UMaterialInterface* MakeSkinMaterial()
	{
#if WITH_EDITOR
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->SetShadingModel(MSM_DefaultLit);
		Mat->bUsedWithSkeletalMesh = true;
		UMaterialExpression* ColourA = AddColour(Mat, TEXT("Color"), FLinearColor(0.5f, 0.5f, 0.5f, 1.f));
		UMaterialExpression* ColourB = AddColour(Mat, TEXT("Color2"), FLinearColor(0.5f, 0.5f, 0.5f, 1.f));
		UMaterialExpression* ColourC = AddColour(Mat, TEXT("Color3"), FLinearColor(0.5f, 0.5f, 0.5f, 1.f));
		UMaterialExpression* ColourBare = AddColour(Mat, TEXT("Bare"), FLinearColor(0.5f, 0.5f, 0.5f, 1.f));
		UMaterialExpression* Tile = AddColour(Mat, TEXT("Tile"), FLinearColor(0.f, 0.f, 0.f, 0.f));
		UMaterialExpression* Sharp = AddNumber(Mat, TEXT("Edge"), 1.f);
		UMaterialExpression* ThirdOn = AddNumber(Mat, TEXT("Third"), 0.f);
		UMaterialExpression* MetalAt = AddNumber(Mat, TEXT("Metal"), 0.f);
		UMaterialExpression* RoughAt = AddNumber(Mat, TEXT("Rough"), 0.5f);
		UMaterialExpression* BareMetalAt = AddNumber(Mat, TEXT("BareMetal"), 1.f);
		UMaterialExpression* WearAt = AddNumber(Mat, TEXT("Wear"), 0.f);
		UMaterialExpression* MarksOn = AddNumber(Mat, TEXT("Marks"), 1.f);

		// where on the model, in its own space
		UMaterialExpressionWorldPosition* WorldPos = AddNode<UMaterialExpressionWorldPosition>(Mat);
		UMaterialExpressionTransformPosition* LocalPos = AddNode<UMaterialExpressionTransformPosition>(Mat);
		LocalPos->Input.Connect(0, WorldPos);
		LocalPos->TransformSourceType = TRANSFORMPOSSOURCE_World;
		LocalPos->TransformType = TRANSFORMPOSSOURCE_Local;

		// the camouflage
		UMaterialExpression* Spread = Times(Mat, LocalPos, Tile);
		UMaterialExpression* FirstBlotches = Clamp01(Mat, PlusBy(Mat, Times(Mat, NoiseAt(Mat, Spread), Sharp), 0.5f));
		UMaterialExpression* TwoColours = Blend(Mat, ColourA, ColourB, 0.f, FirstBlotches);
		UMaterialExpression* Elsewhere = PlusBy(Mat, TimesBy(Mat, Spread, 0.83f), 13.7f);
		UMaterialExpression* SecondBlotches = Times(Mat, Clamp01(Mat, Times(Mat, PlusBy(Mat, NoiseAt(Mat, Elsewhere), -0.25f), Sharp)), ThirdOn);
		UMaterialExpression* Camouflage = Blend(Mat, TwoColours, ColourC, 0.f, SecondBlotches);

		// the wear, on the marked edges in patches, and the dark bores
		UMaterialExpression* Marked = AddNode<UMaterialExpressionVertexColor>(Mat);
		UMaterialExpression* EdgeMark = Times(Mat, Marked, MarksOn, 1);
		UMaterialExpression* HollowMark = Times(Mat, Marked, MarksOn, 2);
		UMaterialExpression* Patches = Clamp01(Mat, PlusBy(Mat, TimesBy(Mat, NoiseAt(Mat, TimesBy(Mat, LocalPos, 0.8f)), 3.f), 0.6f));
		UMaterialExpression* Worn = Times(Mat, Times(Mat, EdgeMark, WearAt), Patches);
		UMaterialExpression* Scuffed = Blend(Mat, Camouflage, ColourBare, 0.f, Worn);
		UMaterialExpressionOneMinus* Light = AddNode<UMaterialExpressionOneMinus>(Mat);
		Light->Input.Connect(0, TimesBy(Mat, HollowMark, 0.88f));
		UMaterialExpression* Colour = Times(Mat, Scuffed, Light);

		UMaterialExpression* Metallic = Blend(Mat, MetalAt, BareMetalAt, 0.f, Worn);
		UMaterialExpression* Varied = Times(Mat, RoughAt, PlusBy(Mat, TimesBy(Mat, NoiseAt(Mat, TimesBy(Mat, LocalPos, 1.7f)), 0.2f), 1.f));
		UMaterialExpression* Roughness = Blend(Mat, Varied, nullptr, 0.3f, Worn);

		Mat->GetEditorOnlyData()->BaseColor.Connect(0, Colour);
		Mat->GetEditorOnlyData()->Metallic.Connect(0, Metallic);
		Mat->GetEditorOnlyData()->Roughness.Connect(0, Roughness);
		if (UTexture2D* Flat = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineMaterials/DefaultNormal.DefaultNormal")))
		{
			UMaterialExpressionTextureSampleParameter2D* Bumps = AddNode<UMaterialExpressionTextureSampleParameter2D>(Mat);
			Bumps->ParameterName = TEXT("NormalMap");
			Bumps->Texture = Flat;
			Bumps->SamplerType = SAMPLERTYPE_Normal;
			Mat->GetEditorOnlyData()->Normal.Connect(0, Bumps);
		}
		Mat->PostEditChange();
		return Mat;
#else
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
#endif
	}

	FLinearColor LinearOf(const SunsetGunMesh::FColour& C) { return FLinearColor(C.R, C.G, C.B, 1.f); }

	// One paint of a model, as an instance of the skins' material.
	UMaterialInstanceDynamic* PaintOf(UMaterialInterface* Base, UObject* Outer, const SunsetGunMesh::FPaint& Coat)
	{
		if (!Base) return nullptr;
		UMaterialInstanceDynamic* Dyn = UMaterialInstanceDynamic::Create(Base, Outer);
		if (!Dyn) return nullptr;
		const float Per = Coat.Blotch > 0.f ? 1.f / Coat.Blotch : 0.f;
		const bool bThird = Coat.Third.R != Coat.Base.R || Coat.Third.G != Coat.Base.G || Coat.Third.B != Coat.Base.B;
		Dyn->SetVectorParameterValue(TEXT("Color"), LinearOf(Coat.Base));
		Dyn->SetVectorParameterValue(TEXT("Color2"), LinearOf(Coat.Second));
		Dyn->SetVectorParameterValue(TEXT("Color3"), LinearOf(Coat.Third));
		Dyn->SetVectorParameterValue(TEXT("Bare"), LinearOf(Coat.Bare));
		Dyn->SetVectorParameterValue(TEXT("Tile"), FLinearColor(Per / FMath::Max(Coat.Grain, 0.01f), Per, Per, 0.f));
		Dyn->SetScalarParameterValue(TEXT("Edge"), Coat.Edge);
		Dyn->SetScalarParameterValue(TEXT("Third"), bThird ? 1.f : 0.f);
		Dyn->SetScalarParameterValue(TEXT("Metal"), Coat.Metal);
		Dyn->SetScalarParameterValue(TEXT("Rough"), Coat.Rough);
		Dyn->SetScalarParameterValue(TEXT("BareMetal"), Coat.BareMetal);
		Dyn->SetScalarParameterValue(TEXT("Wear"), Coat.Wear);
		return Dyn;
	}

	// A material's normal map, if it has one this material can take (a plain one: not streamed as a virtual texture).
	UTexture* NormalMapOf(UMaterialInterface* Was)
	{
		if (!Was) return nullptr;
		TArray<FMaterialParameterInfo> Infos;
		TArray<FGuid> Ids;
		Was->GetAllTextureParameterInfo(Infos, Ids);
		for (const FMaterialParameterInfo& Info : Infos)
		{
			UTexture* Tex = nullptr;
			if (Was->GetTextureParameterValue(FHashedMaterialParameterInfo(Info), Tex) && Tex && Tex->CompressionSettings == TC_Normalmap && !Tex->IsCurrentlyVirtualTextured())
			{
				return Tex;
			}
		}
		return nullptr;
	}
}

void ASunsetCityDirector::UpdateGunModel()
{
	const bool bShow = bOnFoot && Weapon != 0 && CVarScGunModel.GetValueOnGameThread() != 0;
	USkeletalMeshComponent* Hand = nullptr;
	if (bShow && PlayerPawn.Get())
	{
		// (the body's own mesh first; a look's parts worn over it are not it, nor our body driver)
		const ACharacter* Char = Cast<ACharacter>(PlayerPawn.Get());
		USkeletalMeshComponent* Own = Char ? Char->GetMesh() : nullptr;
		if (Own && Own->DoesSocketExist(TEXT("hand_r")) && !Own->ComponentHasTag(TEXT("SunsetBodyDriver"))) Hand = Own;
		TArray<USkeletalMeshComponent*> Meshes;
		if (!Hand) PlayerPawn->GetComponents<USkeletalMeshComponent>(Meshes);
		for (USkeletalMeshComponent* M : Meshes)
		{
			if (M && !M->ComponentHasTag(TEXT("SunsetBodyDriver")) && !M->ComponentHasTag(TEXT("SunsetLook")) && M->DoesSocketExist(TEXT("hand_r"))) { Hand = M; break; }
		}
	}
	const bool bLyra = Hand && LyraGunModel(Hand);
	if (!bLyra && GunSkel) GunSkel->SetVisibility(false);
	if (bLyra || !Hand)
	{
		if (GunMesh && GunMesh->IsVisible()) GunMesh->SetVisibility(false);
		return;
	}
	if (!GunMesh)
	{
		GunMesh = NewObject<UProceduralMeshComponent>(this);
		GunMesh->SetMobility(EComponentMobility::Movable);
		GunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GunMesh->SetCastShadow(true);
		GunMesh->RegisterComponent();
	}
	if (GunMesh->GetAttachParent() != Hand || GunModelFor != Weapon) BuildGun(Hand);
	if (!GunMesh->IsVisible()) GunMesh->SetVisibility(true);
	// (the rocket shows in the launcher only while it is loaded)
	const bool bLoaded = Mag[FMath::Clamp(GunModelFor, 0, 5)] > 0;
	for (const int32 Round : GunRounds)
	{
		if (GunMesh->IsMeshSectionVisible(Round) != bLoaded) GunMesh->SetMeshSectionVisible(Round, bLoaded);
	}
}

// The weapon in hand as a mesh, a section to each paint, held as this character's own hand closes (if its hand can be told; else along the
// hand bone).
void ASunsetCityDirector::BuildGun(USkeletalMeshComponent* Hand)
{
	GunModelFor = Weapon;
	GunRounds.Reset();
	bGunMuzzleAt = false;
	GunMesh->AttachToComponent(Hand, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
	FTransform Grip;
	GunMesh->SetRelativeTransform(GunGrip(Hand, nullptr, 0.f, Grip) ? Grip : FTransform::Identity);
	FVector Muzzle = FVector::ZeroVector;
	bGunMuzzleAt = FillWeaponMesh(GunMesh, Weapon, &GunRounds, Muzzle);
	GunMuzzleAt = Muzzle;
}

// A weapon's model into a mesh, a section to each paint: the sections that are its round into Rounds. True (and where a shot leaves it, in
// its own space) if it is a gun.
bool ASunsetCityDirector::FillWeaponMesh(UProceduralMeshComponent* Into, int32 ForWeapon, TArray<int32>* Rounds, FVector& OutMuzzle)
{
	OutMuzzle = FVector::ZeroVector;
	if (!Into) return false;
	Into->ClearAllMeshSections();
	if (!GunSkin) GunSkin = SunsetGuns::MakeSkinMaterial();

	const SunsetGunMesh::FModel Model = SunsetGunMesh::ModelOf(ForWeapon);
	for (int32 i = 0; i < int32(Model.Sections.size()); ++i)
	{
		const SunsetGunMesh::FSection& Piece = Model.Sections[size_t(i)];
		const int32 NumVerts = int32(Piece.Verts.size());
		TArray<FVector> Points;
		TArray<FVector> Normals;
		TArray<FVector2D> UV0;
		TArray<FLinearColor> Marks;
		TArray<int32> Corners;
		Points.Reserve(NumVerts);
		Normals.Reserve(NumVerts);
		UV0.Reserve(NumVerts);
		Marks.Reserve(NumVerts);
		Corners.Reserve(int32(Piece.Tris.size()));
		for (const SunsetGunMesh::FVert& V : Piece.Verts)
		{
			Points.Add(FVector(V.P.X, V.P.Y, V.P.Z));
			Normals.Add(FVector(V.N.X, V.N.Y, V.N.Z));
			UV0.Add(FVector2D(V.U, V.V));
			Marks.Add(FLinearColor(V.Worn, V.Hollow, 0.f, 1.f));
		}
		// (Unreal's triangles go round the other way)
		for (size_t t = 0; t + 2 < Piece.Tris.size(); t += 3)
		{
			Corners.Add(Piece.Tris[t]);
			Corners.Add(Piece.Tris[t + 2]);
			Corners.Add(Piece.Tris[t + 1]);
		}
		Into->CreateMeshSection_LinearColor(i, Points, Corners, Normals, UV0, Marks, TArray<FProcMeshTangent>(), false);
		const int32 Which = FMath::Clamp(Piece.Paint, 0, FMath::Max(Model.NumPaints - 1, 0));
		if (Model.Paints && Model.NumPaints > 0) Into->SetMaterial(i, SunsetGuns::PaintOf(GunSkin, Into, Model.Paints[Which]));
		if (Piece.bRound && Rounds) Rounds->Add(i);
	}
	if (!Model.bGun) return false;
	OutMuzzle = FVector(Model.Muzzle.X, Model.Muzzle.Y, Model.Muzzle.Z);
	return true;
}

// A Lyra gun in the skin of the weapon it stands for (its model's first paint, on all of it), over Lyra's own normal maps.
void ASunsetCityDirector::SkinLyraGun(USkeletalMeshComponent* LyraGun, int32 ForWeapon)
{
	if (!LyraGun) return;
	LyraGun->EmptyOverrideMaterials();
	const SunsetGunMesh::FPaint* Coat = SunsetGunMesh::SkinOf(ForWeapon);
	if (!Coat || CVarScGunSkins.GetValueOnGameThread() == 0) return;
	if (!GunSkin) GunSkin = SunsetGuns::MakeSkinMaterial();
	for (int32 i = 0; i < LyraGun->GetNumMaterials(); ++i)
	{
		UMaterialInterface* Was = LyraGun->GetMaterial(i);
		UMaterialInstanceDynamic* Dyn = SunsetGuns::PaintOf(GunSkin, LyraGun, *Coat);
		if (!Dyn) continue;
		// (Lyra's models are not marked as ours are: no worn edges, no dark bores)
		Dyn->SetScalarParameterValue(TEXT("Marks"), 0.f);
		Dyn->SetScalarParameterValue(TEXT("Wear"), 0.f);
		if (UTexture* Bumps = SunsetGuns::NormalMapOf(Was)) Dyn->SetTextureParameterValue(TEXT("NormalMap"), Bumps);
		LyraGun->SetMaterial(i, Dyn);
	}
}

// Where a shot leaves the built model, if that is in the hand.
bool ASunsetCityDirector::BuiltMuzzle(FVector& Out) const
{
	if (!GunMesh || !GunMesh->IsVisible() || !bGunMuzzleAt) return false;
	Out = GunMesh->GetComponentTransform().TransformPosition(GunMuzzleAt);
	return true;
}
