// Explosions: a rocket's, a grenade's, a car's tank. The fireball, the thick smoke, the sparks and what is thrown about, a flash that lights the
// street, fires and smoke that stay for a while, people and cars thrown, cars that catch fire and blow up (and take the next one with them), and
// the bang, which takes its time to arrive from far off. And, from the same place, what the guns sound like and what bullets knock out of walls.
//
// The effects are Epic's own (its free Niagara Examples Pack) and City Sample's, the recordings Lyra's: both are looked for in the game's project
// as it starts and come in quietly. What is not there is done the plain way (ShowBlast).
#include "SunsetCityBlast.h"
#include "SunsetCityDirector.h"
#include "SunsetCityGunModel.h"
#include "SunsetCitySynth.h"

#include "ChaosVehicleMovementComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectHash.h"
#include "UObject/UnrealType.h"
#if WITH_EDITOR
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDivide.h"
#include "Materials/MaterialExpressionDotProduct.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNoise.h"
#include "Materials/MaterialExpressionPower.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#endif

static TAutoConsoleVariable<int32> CVarScBlasts(TEXT("sc.Blasts"), 1, TEXT("Explosions, flashes and bullets with Epic's effects (1) or the plain way (0)."));
static TAutoConsoleVariable<float> CVarScFireStops(TEXT("sc.FireStops"), 0.f, TEXT("How bright fire and flashes are, in stops more (or less) than the effects were made."));
static TAutoConsoleVariable<float> CVarScFireSame(TEXT("sc.FireSame"), 1.f,
	TEXT("How far fire and flashes look as bright on screen in full sun as they do indoors (1), rather than the same in the street whatever the light (0)."));
static TAutoConsoleVariable<float> CVarScFlashLight(TEXT("sc.FlashLight"), 1.f, TEXT("How strongly an explosion lights the street round it (1: as it is made, 0: not at all)."));
static TAutoConsoleVariable<int32> CVarScFlashSmoke(TEXT("sc.FlashSmoke"), 0, TEXT("Whether that light falls on the explosion's own smoke too (1: it goes white) or not (0)."));
static TAutoConsoleVariable<float> CVarScGunLoud(TEXT("sc.GunLoud"), 0.8f, TEXT("How loud the recorded gunshots and explosions are (1: as recorded)."));

namespace SunsetBlast
{
	// (the first of each that is there)
	static const TCHAR* const FxAt[FSunsetBlasts::NumFx][2] = {
		{ TEXT("/Game/NiagaraExamples/FX_Explosions/NS_Explosion"), TEXT("/Game/Effects/Particles/Explosion/NS_Grenade_Explosion") },
		{ TEXT("/Game/NiagaraExamples/FX_Explosions/NS_Explosion_Medium"), TEXT("/Game/Effects/Particles/Explosion/NS_Grenade_Explosion") },
		{ TEXT("/Game/NiagaraExamples/FX_Explosions/NS_Explosion_Small"), TEXT("/Game/Effects/Particles/Explosion/NS_Grenade_Explosion") },
		{ TEXT("/Game/NiagaraExamples/FX_Explosions/NS_Dirt_Explosion_Medium"), nullptr },
		{ TEXT("/Game/NiagaraExamples/FX_Explosions/NS_Dirt_Explosion_Small"), nullptr },
		{ TEXT("/Game/NiagaraExamples/FX_Smoke/NS_Smoke_Plume"), nullptr },
		{ TEXT("/Game/NiagaraExamples/FX_Misc/NS_Fire"), nullptr },
		{ TEXT("/Game/NiagaraExamples/FX_Weapons/Trails/NS_RocketTrail"), TEXT("/Game/Effects/Particles/Explosion/NS_Grenade_Trail") },
		{ TEXT("/Game/NiagaraExamples/FX_Weapons/MuzzleFlashes/NS_MuzzleFlash"), nullptr },
		{ TEXT("/Game/NiagaraExamples/FX_Weapons/Impacts/NS_Impact_Concrete"), nullptr },
		{ TEXT("/Game/NiagaraExamples/FX_Weapons/Impacts/NS_Impact_Metal"), nullptr },
		{ TEXT("/Game/NiagaraExamples/FX_Weapons/Impacts/NS_Impact_Glass"), nullptr },
		{ TEXT("/Game/NiagaraExamples/FX_Weapons/Impacts/NS_Impact_Wood"), nullptr },
		{ TEXT("/Game/NiagaraExamples/FX_Sparks/NS_Spark_Burst"), nullptr },
		{ TEXT("/Game/Effect/Niagara/Pyro/NS_CarHood_Smoke"), nullptr },
		{ TEXT("/Game/Effect/Niagara/Squibs/NS_Squib_Glass"), nullptr },
	};

	// the recordings: a folder and a name, then _01 to _the last
	struct FSet { const TCHAR* Name; int32 Last; };
	static const FSet SoundAt[FSunsetBlasts::NumSounds] = {
		{ TEXT("Explosions/Explosions_Grenade_Punch-Close"), 6 },
		{ TEXT("Explosions/Explosions_Grenade_Noise-Exterior"), 4 },
		{ TEXT("Explosions/Explosions_Grenade_SFX"), 8 },
		{ TEXT("Grenade/grenade_explode_body"), 3 },
		{ TEXT("Explosions/Explosions_Grenade_Punch-Distant"), 4 },
		{ TEXT("Explosions/Explosions_Grenade_Noise-Exterior-Distant"), 6 },
		{ TEXT("Explosions/Explosions_Grenade_Noise-Interior"), 4 },
		{ TEXT("Explosions/Explosions_Grenade_Ricochet"), 8 },
		{ TEXT("Impacts/Lyra_ImpactGlassDebris"), 7 },
		{ TEXT("Impacts/Lyra_ImpactPlasterDebris"), 7 },
		{ TEXT("Impacts/Lyra_ImpactGlass"), 6 },
		{ TEXT("Impacts/Lyra_ImpactPlaster"), 6 },
		{ TEXT("Impacts/Lyra_Plyr_BulletImpact"), 6 },
		{ TEXT("SFX/Lyra_JumpPad_Whoosh"), 2 },
		{ TEXT("Weapons/Pistol/Weapons_Pistol_Punch-Close"), 4 },
		{ TEXT("Weapons/Pistol/Weapons_Pistol_Mech"), 3 },
		{ TEXT("Weapons/Pistol/Weapons_Pistol_Sweetener"), 4 },
		{ TEXT("Weapons/Pistol/Weapons_Pistol_Noise-Interior-Close"), 7 },
		{ TEXT("Weapons/Pistol/Weapons_Pistol_Punch-Distant"), 4 },
		{ TEXT("Weapons/Rifle/Weapons_Rifle_Punch-Close"), 10 },
		{ TEXT("Weapons/Rifle/Weapons_Rifle_Mech"), 7 },
		{ TEXT("Weapons/Rifle2/Weapons_Rifle2_Noise-Interior-Close"), 8 },
		{ TEXT("Weapons/Rifle/Weapons_Rifle_Punch-Distant"), 6 },
		{ TEXT("Weapons/Rifle/Weapons_Rifle_Noise-Exterior-Close"), 6 },
		{ TEXT("Weapons/Rifle/Weapons_Rifle_Noise-Exterior-Distant"), 6 },
		{ TEXT("Weapons/Shotgun/Weapons_Shotgun_Punch"), 3 },
		{ TEXT("Weapons/Shotgun/Weapons_Shotgun_Mech"), 3 },
		{ TEXT("Weapons/Shotgun/Weapons_Shotgun_Sweetener"), 3 },
		{ TEXT("Weapons/Shotgun/Weapons_Shotgun_Noise-Exterior-Close"), 3 },
		{ TEXT("Weapons/Shotgun/Weapons_Shotgun_Noise-Exterior-Distant"), 3 },
		{ TEXT("Weapons/Shotgun/Weapons_Shotgun_Noise-Interior-Close"), 4 },
		{ TEXT("Weapons/Pistol/Weapons_Pistol_ClipOut"), 1 },
		{ TEXT("Weapons/Pistol/Weapons_Pistol_ClipIn"), 1 },
		{ TEXT("Weapons/Pistol/Weapons_Pistol_Slide"), 1 },
		{ TEXT("Weapons/Pistol/Weapons_Pistol_DryFire"), 1 },
		{ TEXT("Weapons/Rifle/Weapons_Rifle_ClipOut"), 1 },
		{ TEXT("Weapons/Rifle/Weapons_Rifle_ClipIn"), 1 },
		{ TEXT("Weapons/Rifle/Weapons_Rifle_Bolt"), 1 },
		{ TEXT("Weapons/Rifle/Weapons_Rifle_DryFire"), 1 },
		{ TEXT("Weapons/Shotgun/Weapons_Shotgun_ClipIn"), 1 },
		{ TEXT("Weapons/Shotgun/Weapons_Shotgun_ClipOut"), 1 },
		{ TEXT("Weapons/Shotgun/Weapons_Shotgun_HandHit"), 1 },
		{ TEXT("Weapons/Shotgun/Weapons_Shotgun_DryFire"), 1 },
	};
	static const TCHAR* const SoundsIn = TEXT("/Game/Audio/Sounds/");
	static const TCHAR* const KnobsAt = TEXT("/Game/NiagaraExamples/MPC_NiagaraExamples");

	static constexpr float SoundPerSecond = 343.f;          // (metres)

#if WITH_EDITOR
	template <typename T> T* Node(UMaterial* Mat)
	{
		T* Made = NewObject<T>(Mat);
		Mat->GetExpressionCollection().AddExpression(Made);
		return Made;
	}

	UMaterialExpression* Colour(UMaterial* Mat, float R, float G, float B)
	{
		UMaterialExpressionConstant3Vector* Made = Node<UMaterialExpressionConstant3Vector>(Mat);
		Made->Constant = FLinearColor(R, G, B, 1.f);
		return Made;
	}

	UMaterialExpression* Scaled(UMaterial* Mat, UMaterialExpression* A, float By, float Plus = 0.f)
	{
		UMaterialExpressionMultiply* Made = Node<UMaterialExpressionMultiply>(Mat);
		Made->A.Connect(0, A);
		Made->ConstB = By;
		if (Plus == 0.f) return Made;
		UMaterialExpressionAdd* More = Node<UMaterialExpressionAdd>(Mat);
		More->A.Connect(0, Made);
		More->ConstB = Plus;
		return More;
	}

	UMaterialExpression* Both(UMaterial* Mat, UMaterialExpression* A, UMaterialExpression* B)
	{
		UMaterialExpressionMultiply* Made = Node<UMaterialExpressionMultiply>(Mat);
		Made->A.Connect(0, A);
		Made->B.Connect(0, B);
		return Made;
	}

	UMaterialExpression* Within(UMaterial* Mat, UMaterialExpression* A)
	{
		UMaterialExpressionSaturate* Made = Node<UMaterialExpressionSaturate>(Mat);
		Made->Input.Connect(0, A);
		return Made;
	}

	UMaterialExpression* From(UMaterial* Mat, UMaterialExpression* A, UMaterialExpression* B, UMaterialExpression* Alpha)
	{
		UMaterialExpressionLinearInterpolate* Made = Node<UMaterialExpressionLinearInterpolate>(Mat);
		Made->A.Connect(0, A);
		Made->B.Connect(0, B);
		Made->Alpha.Connect(0, Alpha);
		return Made;
	}

	UMaterialExpression* Blotches(UMaterial* Mat, UMaterialExpression* Where, float PerCm, int32 Levels)
	{
		UMaterialExpressionNoise* Made = Node<UMaterialExpressionNoise>(Mat);
		Made->Position.Connect(0, Scaled(Mat, Where, PerCm));
		Made->Scale = 1.f;
		Made->bTurbulence = false;
		Made->Levels = Levels;
		Made->OutputMin = -1.f;
		Made->OutputMax = 1.f;
		return Made;
	}
#endif

#if WITH_EDITOR
	UMaterialExpression* Of(UMaterial* Mat, UMaterialExpression* A, bool bR, bool bG, bool bB)
	{
		UMaterialExpressionComponentMask* Made = Node<UMaterialExpressionComponentMask>(Mat);
		Made->Input.Connect(0, A);
		Made->R = bR;
		Made->G = bG;
		Made->B = bB;
		Made->A = false;
		return Made;
	}

	UMaterialExpression* Sum(UMaterial* Mat, UMaterialExpression* A, UMaterialExpression* B)
	{
		UMaterialExpressionAdd* Made = Node<UMaterialExpressionAdd>(Mat);
		Made->A.Connect(0, A);
		Made->B.Connect(0, B);
		return Made;
	}

	// A flat picture laid on from three sides, by the way each bit of the model faces.
	UMaterialExpression* Round(UMaterial* Mat, UTexture2D* Picture, UMaterialExpression* Where, UMaterialExpression* Share, float Cm)
	{
		UMaterialExpression* At = Scaled(Mat, Where, 1.f / Cm);
		UMaterialExpression* All = nullptr;
		for (int32 i = 0; i < 3; ++i)
		{
			UMaterialExpressionTextureSample* Side = Node<UMaterialExpressionTextureSample>(Mat);
			Side->Texture = Picture;
			Side->AutoSetSampleType();
			Side->Coordinates.Connect(0, Of(Mat, At, i != 0, i != 1, i != 2));
			UMaterialExpression* Part = Both(Mat, Side, Of(Mat, Share, i == 0, i == 1, i == 2));
			All = All ? Sum(Mat, All, Part) : Part;
		}
		return All;
	}
#endif

	// The scanned rust and grime a burnt car is made of: City Sample's own, or the rooms', whichever is there. (Null: neither.)
	UTexture2D* FirstOf(std::initializer_list<const TCHAR*> Paths)
	{
		for (const TCHAR* Path : Paths)
		{
			if (!FPackageName::DoesPackageExist(Path)) continue;
			if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *(FString(Path) + TEXT(".") + FPackageName::GetShortName(Path)))) return T;
		}
		return nullptr;
	}

	// What a car is after a fire: bare steel gone brown and grey, pale ash lying on what faces up, black soot under the windows and low down, no
	// shine at all; and, for a while ("Heat", 1 to 0), an ember here and there. Over the model's own space, so it goes with the car as it is thrown.
	UMaterialInterface* MakeBurnt()
	{
#if WITH_EDITOR
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->SetShadingModel(MSM_DefaultLit);
		Mat->bUsedWithSkeletalMesh = true;
		Mat->bUsedWithNanite = true;
		Mat->bUsedWithInstancedStaticMeshes = true;
		UMaterialExpressionWorldPosition* InWorld = Node<UMaterialExpressionWorldPosition>(Mat);
		UMaterialExpressionTransformPosition* Where = Node<UMaterialExpressionTransformPosition>(Mat);
		Where->Input.Connect(0, InWorld);
		Where->TransformSourceType = TRANSFORMPOSSOURCE_World;
		Where->TransformType = TRANSFORMPOSSOURCE_Local;
		UMaterialExpressionVertexNormalWS* Faces = Node<UMaterialExpressionVertexNormalWS>(Mat);
		UMaterialExpressionTransform* Own = Node<UMaterialExpressionTransform>(Mat);
		Own->Input.Connect(0, Faces);
		Own->TransformSourceType = TRANSFORMSOURCE_World;
		Own->TransformType = TRANSFORM_Local;
		UMaterialExpressionAbs* Bare = Node<UMaterialExpressionAbs>(Mat);
		Bare->Input.Connect(0, Own);
		UMaterialExpressionPower* Sharp = Node<UMaterialExpressionPower>(Mat);
		Sharp->Base.Connect(0, Bare);
		Sharp->ConstExponent = 5.f;
		UMaterialExpressionDotProduct* Whole = Node<UMaterialExpressionDotProduct>(Mat);
		Whole->A.Connect(0, Sharp);
		Whole->B.Connect(0, Colour(Mat, 1.f, 1.f, 1.f));
		UMaterialExpressionDivide* Share = Node<UMaterialExpressionDivide>(Mat);
		Share->A.Connect(0, Sharp);
		Share->B.Connect(0, Whole);
		UMaterialExpressionScalarParameter* Heat = Node<UMaterialExpressionScalarParameter>(Mat);
		Heat->ParameterName = TEXT("Heat");
		Heat->DefaultValue = 0.f;

		UMaterialExpression* Wide = Blotches(Mat, Where, 0.018f, 3);
		UMaterialExpression* Fine = Blotches(Mat, Where, 0.11f, 3);
		// (City Sample's scans: a dark red rust with black streaks, and a worn, scratched mask; else the rooms' concrete, and flat colours)
		UTexture2D* Rust = FirstOf({ TEXT("/Game/Material/MaterialLayer/Textures/T_Corrosion_Rust_01_C") });
		UTexture2D* Worn = FirstOf({ TEXT("/Game/Effect/Vehicle/Textures/T_tile_GrungeScratches"), TEXT("/Game/SunsetCity/Interiors/Pictures/T_SC_hangar_concrete_floor_diff_2k") });
		UMaterialExpression* Steel = Rust ? Both(Mat, Round(Mat, Rust, Where, Share, 110.f), Colour(Mat, 0.52f, 0.72f, 0.95f)) : Both(Mat, Colour(Mat, 0.062f, 0.034f, 0.022f), Scaled(Mat, Fine, 0.5f, 1.f));
		UMaterialExpression* Scuff = Worn ? Of(Mat, Round(Mat, Worn, Where, Share, 170.f), true, false, false) : Scaled(Mat, Fine, 0.4f, 0.45f);
		// ash: in patches, and more of it on the roof and the bonnet than on the doors
		UMaterialExpression* Ash = Both(Mat, Colour(Mat, 0.205f, 0.196f, 0.180f), Scaled(Mat, Scuff, 0.9f, 0.55f));
		UMaterialExpression* Up = Within(Mat, Of(Mat, Faces, false, false, true));
		UMaterialExpression* Lies = Within(Mat, Sum(Mat, Sum(Mat, Scaled(Mat, Fine, 1.3f), Scaled(Mat, Scuff, 1.5f, -0.75f)), Sum(Mat, Scaled(Mat, Wide, 1.2f, -0.3f), Scaled(Mat, Up, 0.7f))));
		UMaterialExpression* Base = From(Mat, Steel, Ash, Scaled(Mat, Lies, 0.8f));
		// soot: in big soft clouds, and black towards the road
		UMaterialExpression* Low = Within(Mat, Scaled(Mat, Of(Mat, Where, false, false, true), -1.f / 45.f, 1.25f));
		UMaterialExpression* Black = Within(Mat, Sum(Mat, Scaled(Mat, Wide, 2.1f, 0.12f), Low));
		Base = From(Mat, Base, Colour(Mat, 0.0095f, 0.009f, 0.0085f), Scaled(Mat, Black, 0.88f));
		Mat->GetEditorOnlyData()->BaseColor.Connect(0, Base);
		Mat->GetEditorOnlyData()->Roughness.Connect(0, Within(Mat, Scaled(Mat, Fine, 0.10f, 0.86f)));
		UMaterialExpressionConstant* Metal = Node<UMaterialExpressionConstant>(Mat);
		Metal->R = 0.12f;
		Mat->GetEditorOnlyData()->Metallic.Connect(0, Metal);

		UMaterialExpression* Spots = Within(Mat, Scaled(Mat, Both(Mat, Within(Mat, Scaled(Mat, Fine, 5.f, -2.1f)), Within(Mat, Scaled(Mat, Wide, 3.f, -0.4f))), 1.f));
		UMaterialExpression* Glow = Both(Mat, Both(Mat, Spots, Heat), Colour(Mat, 46.f, 9.f, 1.2f));
		Mat->GetEditorOnlyData()->EmissiveColor.Connect(0, Glow);
		Mat->PostEditChange();
		return Mat;
#else
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
#endif
	}

	// A place on a car: along it (1 the front bumper, -1 the back), across it, and up it (1 the roof, -1 the road).
	FVector OnCar(const AActor* Car, double Along, double Across, double Up)
	{
		const USceneComponent* Root = Car->GetRootComponent();
		FVector Mid(0.0, 0.0, 75.0), Half(230.0, 95.0, 75.0);
		if (Root)
		{
			const FBoxSphereBounds B = Root->CalcBounds(FTransform::Identity);
			if (B.BoxExtent.X > 100.0 && B.BoxExtent.X < 1500.0) { Mid = B.Origin; Half = B.BoxExtent; }
		}
		return Car->GetActorTransform().TransformPosition(Mid + Half * FVector(Along, Across, Up));
	}

	// Nothing: every bit of it cut away.
	UMaterialInterface* MakeGone()
	{
#if WITH_EDITOR
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->SetShadingModel(MSM_DefaultLit);
		Mat->BlendMode = BLEND_Masked;
		Mat->bUsedWithSkeletalMesh = true;
		Mat->bUsedWithNanite = true;
		Mat->bUsedWithInstancedStaticMeshes = true;
		UMaterialExpressionConstant* None = Node<UMaterialExpressionConstant>(Mat);
		None->R = 0.f;
		Mat->GetEditorOnlyData()->OpacityMask.Connect(0, None);
		Mat->PostEditChange();
		return Mat;
#else
		return nullptr;
#endif
	}

	bool Says(const FString& Name, const TCHAR* Word) { return Name.Contains(Word, ESearchCase::IgnoreCase); }
}

// ------------------------------------------------------------------------------------------------------------------------ what there is

bool FSunsetBlasts::Has(EFx Which) const { return Systems[Which].IsValid() && CVarScBlasts.GetValueOnGameThread() != 0; }
bool FSunsetBlasts::Hears(ESound Which) const { return Sounds[Which].Num() > 0 && CVarScBlasts.GetValueOnGameThread() != 0; }

void FSunsetBlasts::Start()
{
	const auto Ask = [this](const FString& Package, int32 Kind, int32 Which)
	{
		++NumAsked;
		const FString Object = Package + TEXT(".") + FPackageName::GetShortName(Package);
		LoadPackageAsync(Package, FLoadPackageAsyncDelegate::CreateLambda(
			[Weak = TWeakPtr<FSunsetBlasts>(AsShared()), Object, Kind, Which](const FName&, UPackage*, EAsyncLoadingResult::Type Result)
			{
				if (const TSharedPtr<FSunsetBlasts> Me = Weak.Pin())
					Me->Arrived(Kind, Which, Result == EAsyncLoadingResult::Succeeded ? FSoftObjectPath(Object).ResolveObject() : nullptr);
			}));
	};
	for (int32 i = 0; i < NumFx; ++i)
	{
		for (const TCHAR* Path : SunsetBlast::FxAt[i])
		{
			if (!Path || !FPackageName::DoesPackageExist(Path)) continue;
			Ask(Path, 0, i);
			break;
		}
	}
	if (FPackageName::DoesPackageExist(SunsetBlast::KnobsAt)) Ask(SunsetBlast::KnobsAt, 2, 0);
	for (int32 i = 0; i < NumSounds; ++i)
	{
		for (int32 n = 1; n <= SunsetBlast::SoundAt[i].Last; ++n)
		{
			const FString Package = FString::Printf(TEXT("%s%s_%02d"), SunsetBlast::SoundsIn, SunsetBlast::SoundAt[i].Name, n);
			if (FPackageName::DoesPackageExist(Package)) Ask(Package, 1, i);
		}
	}
	// (their shaders are got ready now, not when the first car burns)
	Burnt();
	Gone();
	UE_LOG(LogTemp, Log, TEXT("Sunset City effects: asked for %d"), NumAsked);
}

void FSunsetBlasts::Arrived(int32 Kind, int32 Which, UObject* Got)
{
	if (Got) ++NumIn; else ++NumFailed;
	if (Kind == 0)
	{
		if (UNiagaraSystem* S = Cast<UNiagaraSystem>(Got))
		{
			Systems[Which].Reset(S);
			if (Which == Plume || Which == Fire) Blacken(S);
		}
	}
	else if (Kind == 1)
	{
		if (USoundBase* S = Cast<USoundBase>(Got)) Sounds[Which].Emplace(S);
	}
	else if (UMaterialParameterCollection* M = Cast<UMaterialParameterCollection>(Got)) Knobs.Reset(M);
	if (NumIn + NumFailed == NumAsked)
	{
		int32 Fx = 0, Kinds = 0;
		for (const TStrongObjectPtr<UNiagaraSystem>& S : Systems) Fx += S.IsValid() ? 1 : 0;
		for (const TArray<TStrongObjectPtr<USoundBase>>& S : Sounds) Kinds += S.Num() > 0 ? 1 : 0;
		UE_LOG(LogTemp, Log, TEXT("Sunset City effects: %d of %d effects and %d of %d kinds of sound are in (%d files, %d would not load)"), Fx, int32(NumFx), Kinds, int32(NumSounds), NumIn, NumFailed);
	}
}

// Epic's smoke is the white of a chimney's: petrol, paint and tyres burn black, and thick. In the game's own copy of the effect only, by what it is
// drawn with.
void FSunsetBlasts::Blacken(UNiagaraSystem* S)
{
	int32 Done = 0, Fixed = 0;
	TArray<UObject*> Parts;
	GetObjectsWithOuter(S, Parts);
	for (UObject* O : Parts)
	{
		if (!O || !O->GetClass()->GetName().StartsWith(TEXT("NiagaraSpriteRenderer"))) continue;
		const FObjectProperty* Drawn = FindFProperty<FObjectProperty>(O->GetClass(), TEXT("Material"));
		UMaterialInterface* Was = Drawn ? Cast<UMaterialInterface>(Drawn->GetObjectPropertyValue_InContainer(O)) : nullptr;
		if (!Was || !SunsetBlast::Says(Was->GetName(), TEXT("Smoke")) || SunsetBlast::Says(Was->GetName(), TEXT("Emissive"))) continue;
		if (Cast<UMaterialInstanceDynamic>(Was)) { ++Done; continue; }          // (already)
		UMaterialInstanceDynamic* Now = UMaterialInstanceDynamic::Create(Was, GetTransientPackage());
		if (!Now) continue;
		Now->SetVectorParameterValue(TEXT("Base Color"), FLinearColor(0.050f, 0.046f, 0.043f, 1.f));
		Now->SetScalarParameterValue(TEXT("Opacity Gain"), 2.2f);
		Drawn->SetObjectPropertyValue_InContainer(O, Now);
		if (const FObjectProperty* Kept0 = FindFProperty<FObjectProperty>(O->GetClass(), TEXT("MICMaterial")))
		{
			if (Kept0->GetObjectPropertyValue_InContainer(O)) ++Fixed;
			Kept0->SetObjectPropertyValue_InContainer(O, nullptr);
		}
		Smokes.Emplace(Now);
		++Done;
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City effects: %s smokes black (%d of its parts, %d with settings of their own)"), *S->GetName(), Done, Fixed);
}

// The pack was made to have its brightness set to the place it is used in: these two numbers of its own say how.
void FSunsetBlasts::Brighten(UWorld* W)
{
	const float Stops = CVarScFireStops.GetValueOnGameThread(), Same = CVarScFireSame.GetValueOnGameThread();
	if (!Knobs.IsValid() || !W || (Stops == KnobStops && Same == KnobMix)) return;
	UMaterialParameterCollectionInstance* Set = W->GetParameterCollectionInstance(Knobs.Get());
	if (!Set) return;
	KnobStops = Stops;
	KnobMix = Same;
	for (const FCollectionScalarParameter& P : Knobs->ScalarParameters)
	{
		const FString Name = P.ParameterName.ToString();
		if (Name.StartsWith(TEXT("EmissiveExposure"))) Set->SetScalarParameterValue(P.ParameterName, Stops);
		else if (Name.StartsWith(TEXT("EmissiveAuto"))) Set->SetScalarParameterValue(P.ParameterName, Same);
		else continue;
		UE_LOG(LogTemp, Log, TEXT("Sunset City effects: \"%s\" was %.2f, now %.2f"), *Name, P.DefaultValue, Name.StartsWith(TEXT("EmissiveAuto")) ? Same : Stops);
	}
}

UMaterialInterface* FSunsetBlasts::Burnt()
{
	if (!BurntPaint.IsValid()) BurntPaint.Reset(SunsetBlast::MakeBurnt());
	return BurntPaint.Get();
}

UMaterialInterface* FSunsetBlasts::Gone()
{
	if (!NoPaint.IsValid()) NoPaint.Reset(SunsetBlast::MakeGone());
	return NoPaint.Get();
}

// ------------------------------------------------------------------------------------------------------------------------ seen

UNiagaraComponent* FSunsetBlasts::Show(UWorld* W, EFx Which, const FVector& At, const FRotator& Way, float Size, USceneComponent* On, bool bOften)
{
	if (!W || !Has(Which)) return nullptr;
	UNiagaraSystem* S = Systems[Which].Get();
	const ENCPoolMethod Pool = bOften ? ENCPoolMethod::AutoRelease : ENCPoolMethod::None;
	UNiagaraComponent* Made = On
		? UNiagaraFunctionLibrary::SpawnSystemAttached(S, On, NAME_None, At, Way, FVector(Size), EAttachLocation::KeepWorldPosition, true, Pool, true, true)
		: UNiagaraFunctionLibrary::SpawnSystemAtLocation(W, S, At, Way, FVector(Size), true, true, Pool, true);
	if (Made && Which == Muzzle)
	{
		// (it throws out cases of its own: the guns do that themselves, where they really come out)
		for (const FNiagaraEmitterHandle& Part : S->GetEmitterHandles())
			if (Part.GetName().ToString().Contains(TEXT("Shell"))) Made->SetEmitterEnable(Part.GetName(), false);
	}
	return Made;
}

UNiagaraComponent* FSunsetBlasts::Keep(UWorld* W, EFx Which, const FVector& At, const FRotator& Way, float Size, float Secs, bool bBurns, const AActor* With)
{
	// (not too many at once: the oldest of a kind goes out first)
	const int32 Most = Which == Fire ? 18 : Which == Plume ? 6 : 8;
	int32 Same = 0, Oldest = -1, Lamps = 0;
	for (int32 i = 0; i < Kept.Num(); ++i)
	{
		Lamps += Kept[i].Lamp.IsValid() ? 1 : 0;
		if (Kept[i].Which != Which) continue;
		++Same;
		if (Oldest < 0 || Kept[i].Left < Kept[Oldest].Left) Oldest = i;
	}
	if (Same >= Most && Oldest >= 0) Kept[Oldest].Left = 0.f;          // (out at the next Tick)
	UNiagaraComponent* Made = Show(W, Which, At, Way, Size);
	if (!Made) return nullptr;
	FKept& K = Kept.AddDefaulted_GetRef();
	K.Fx = Made;
	K.Left = Secs;
	K.Size = Size;
	K.bBurns = bBurns;
	K.Which = Which;
	K.bWith = With != nullptr;
	K.With = With;
	if (With) K.Off = With->GetActorTransform().InverseTransformPosition(At);
	AActor* Holder = Home.Get();
	if (Which == Fire && Size >= 1.2f && Lamps < 5 && Holder)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(Holder);
		L->SetMobility(EComponentMobility::Movable);
		L->SetupAttachment(Holder->GetRootComponent());
		L->SetUsingAbsoluteLocation(true);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetLightColor(FLinearColor(1.f, 0.44f, 0.13f));
		L->SetAttenuationRadius(1500.f);
		L->SetSourceRadius(30.f);
		L->SetCastShadows(false);
		L->SetAffectTranslucentLighting(false);
		L->RegisterComponent();
		L->SetWorldLocation(At + FVector(0.0, 0.0, 70.0 * Size));
		K.Lamp = L;
	}
	return Made;
}

void FSunsetBlasts::PutOut(const AActor* With)
{
	for (FKept& K : Kept) if (K.bWith && K.With.Get() == With) K.Left = 0.f;
}

void FSunsetBlasts::Flash(AActor* Owner, const FVector& At, float Peak, float Glow, float Secs, float Reach)
{
	if (!Owner) return;
	FFlash* F = nullptr;
	for (FFlash& X : Flashes) if (X.Age >= X.Secs && X.Light.IsValid()) { F = &X; break; }
	if (!F && Flashes.Num() >= 8)
	{
		F = &Flashes[0];
		for (FFlash& X : Flashes) if (X.Secs - X.Age < F->Secs - F->Age) F = &X;
	}
	if (!F)
	{
		F = &Flashes.AddDefaulted_GetRef();
		UPointLightComponent* L = NewObject<UPointLightComponent>(Owner);
		L->SetMobility(EComponentMobility::Movable);
		L->SetupAttachment(Owner->GetRootComponent());
		L->SetUsingAbsoluteLocation(true);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetSourceRadius(45.f);
		L->SetCastShadows(true);
		L->RegisterComponent();
		F->Light = L;
	}
	UPointLightComponent* L = F->Light.Get();
	if (!L) return;
	const float Bright = FMath::Max(0.f, CVarScFlashLight.GetValueOnGameThread());
	F->Age = 0.f;
	F->Secs = Secs;
	F->Peak = Peak * Bright;
	F->Glow = Glow * Bright;
	L->SetWorldLocation(At);
	L->SetAttenuationRadius(Reach);
	L->SetAffectTranslucentLighting(CVarScFlashSmoke.GetValueOnGameThread() != 0);
	L->SetIntensity(F->Peak);
	L->SetVisibility(true);
}

bool FSunsetBlasts::Burns(const FVector& Feet) const
{
	for (const FKept& K : Kept)
	{
		const UNiagaraComponent* C = K.bBurns ? K.Fx.Get() : nullptr;
		if (C && FVector::DistSquared2D(C->GetComponentLocation(), Feet) < FMath::Square(65.0 + 45.0 * K.Size) && FMath::Abs(C->GetComponentLocation().Z - Feet.Z) < 160.0) return true;
	}
	return false;
}

void FSunsetBlasts::Tick(UWorld* W, float Real)
{
	if (!W) return;
	Brighten(W);
	for (FFlash& F : Flashes)
	{
		UPointLightComponent* L = F.Light.Get();
		if (!L || F.Age >= F.Secs) continue;
		F.Age += Real;
		if (F.Age >= F.Secs) { L->SetIntensity(0.f); L->SetVisibility(false); continue; }
		// a white crack of light, then the orange of the fire as it rolls up and goes out
		const float T = F.Age, End = 1.f - FMath::Square(T / F.Secs);
		const float Flicker = 0.82f + 0.12f * FMath::Sin(T * 61.f) + 0.06f * FMath::Sin(T * 137.f);
		L->SetIntensity((F.Peak * FMath::Exp(-T / 0.035f) + F.Glow * FMath::Exp(-T / (0.35f * F.Secs)) * Flicker) * End);
		L->SetLightColor(FMath::Lerp(FLinearColor(1.f, 0.86f, 0.66f), FLinearColor(1.f, 0.42f, 0.13f), FMath::Clamp(T / 0.14f, 0.f, 1.f)));
	}
	for (int32 i = Kept.Num() - 1; i >= 0; --i)
	{
		FKept& K = Kept[i];
		K.Left -= Real;
		K.Age += Real;
		UNiagaraComponent* C = K.Fx.Get();
		const AActor* With = K.With.Get();
		if (K.bWith && !With) K.Left = 0.f;
		if (C && With) C->SetWorldLocation(With->GetActorTransform().TransformPosition(K.Off));
		UPointLightComponent* L = K.Lamp.Get();
		if (C && K.Left > 0.f)
		{
			if (!L) continue;
			// (it grows, flickers, and dies down over its last seconds)
			const float Share = FMath::Min(1.f, K.Age / 0.8f) * FMath::Min(1.f, K.Left / 4.f), T = K.Age + float(i) * 3.7f;
			const float Flicker = 0.78f + 0.11f * FMath::Sin(T * 17.f) + 0.07f * FMath::Sin(T * 29.f + 1.f) + 0.04f * FMath::Sin(T * 53.f);
			L->SetIntensity(1300.f * K.Size * Share * Flicker);
			L->SetWorldLocation(C->GetComponentLocation() + FVector(0.0, 0.0, 70.0 * K.Size));
			continue;
		}
		if (L) L->DestroyComponent();
		if (C) C->Deactivate();          // (what is in the air fades by itself, then it is gone)
		Kept.RemoveAt(i);
	}
	const float Loud = CVarScGunLoud.GetValueOnGameThread();
	for (int32 i = 0; i < Later.Num();)
	{
		FLater& L = Later[i];
		L.In -= Real;
		if (L.In > 0.f) { ++i; continue; }
		const TArray<TStrongObjectPtr<USoundBase>>& All = Sounds[L.Which];
		if (All.Num() > 0)
		{
			int32 n = FMath::RandRange(0, All.Num() - 1);
			if (n == LastOne[L.Which]) n = (n + 1) % All.Num();
			LastOne[L.Which] = n;
			UGameplayStatics::PlaySoundAtLocation(W, All[n].Get(), L.At, L.Loud * Loud, L.Pitch, 0.f, Attenuation(L.Reach));
		}
		Later.RemoveAt(i);
	}
}

void FSunsetBlasts::End()
{
	for (FKept& K : Kept)
	{
		if (UNiagaraComponent* C = K.Fx.Get()) C->DeactivateImmediate();
		if (UPointLightComponent* L = K.Lamp.Get()) L->DestroyComponent();
	}
	Kept.Reset();
	Later.Reset();
	Flashes.Reset();
	Wrecks.Reset();
}

// ------------------------------------------------------------------------------------------------------------------------ heard

USoundAttenuation* FSunsetBlasts::Attenuation(EReach Reach)
{
	TStrongObjectPtr<USoundAttenuation>& Kept0 = Reaches[Reach];
	if (!Kept0.IsValid())
	{
		static const float Inner[NumReaches] = { 1500.f, 700.f, 250.f }, Far[NumReaches] = { 90000.f, 40000.f, 5000.f }, Dull[NumReaches] = { 700.f, 1200.f, 3500.f };
		USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage(), NAME_None, RF_Transient);
		FSoundAttenuationSettings& S = A->Attenuation;
		S.bAttenuate = true;
		S.bSpatialize = true;
		S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		S.AttenuationShape = EAttenuationShape::Sphere;
		S.AttenuationShapeExtents = FVector(Inner[Reach], 0.0, 0.0);
		S.FalloffDistance = Far[Reach];
		S.dBAttenuationAtMax = -60.f;
		S.bAttenuateWithLPF = true;          // (the air takes the high notes away with distance)
		S.LPFRadiusMin = Inner[Reach];
		S.LPFRadiusMax = Far[Reach];
		S.LPFFrequencyAtMin = 20000.f;
		S.LPFFrequencyAtMax = Dull[Reach];
		Kept0.Reset(A);
	}
	return Kept0.Get();
}

void FSunsetBlasts::Play(ESound Which, const FVector& At, float Loud, float Pitch, EReach Reach, float In)
{
	if (Loud < 0.02f || Later.Num() > 90 || !Hears(Which)) return;
	FLater& L = Later.AddDefaulted_GetRef();
	L.Which = Which;
	L.At = At;
	L.Loud = Loud;
	L.Pitch = Pitch;
	L.Reach = Reach;
	L.In = In;
}

bool FSunsetBlasts::Shot(int32 Weapon, const FVector& At, const FVector& Ear, bool bInside)
{
	const ESound Near = Weapon == 3 ? ShotgunNear : Weapon == 2 ? RifleNear : PistolNear;
	if (!Hears(Near)) return false;
	const float Metres = float(FVector::Dist(At, Ear)) * 0.01f;
	const float Wait = Metres / SunsetBlast::SoundPerSecond;
	const float Close = 1.f - FMath::Clamp((Metres - 15.f) / 60.f, 0.f, 1.f), Away = 1.f - Close;
	const float Tune = FMath::FRandRange(0.97f, 1.03f) * (Weapon == 2 ? 1.06f : 1.f);
	const float Own = Weapon == 3 ? 1.f : Weapon == 2 ? 0.75f : 0.85f;
	Play(Near, At, Own * Close, Tune, ShotHeard, Wait);
	Play(Weapon == 3 ? ShotgunWorks : Weapon == 2 ? RifleWorks : PistolWorks, At, 0.45f * Close, Tune, NearHeard, Wait);
	if (Weapon != 2) Play(Weapon == 3 ? ShotgunWeight : PistolWeight, At, 0.55f * Close, Tune, ShotHeard, Wait);
	if (bInside) Play(Weapon == 3 ? ShotgunRoom : Weapon == 2 ? RifleRoom : PistolRoom, At, 0.6f * Close, Tune, ShotHeard, Wait);
	else Play(Weapon == 3 ? ShotgunStreet : StreetNear, At, (Weapon == 2 ? 0.4f : 0.6f) * Close, Tune, ShotHeard, Wait);
	Play(Weapon == 2 ? RifleFar : PistolFar, At, 0.8f * Away, Tune, FarHeard, Wait);
	Play(Weapon == 3 ? ShotgunStreetFar : StreetFar, At, 0.7f * Away, Tune, FarHeard, Wait + 0.03f);
	return true;
}

bool FSunsetBlasts::Boom(const FVector& At, const FVector& Ear, float Big, bool bInside, bool bGlass)
{
	if (!Hears(BoomPunch)) return false;
	const float Metres = float(FVector::Dist(At, Ear)) * 0.01f;
	const float Wait = Metres / SunsetBlast::SoundPerSecond;
	const float Close = 1.f - FMath::Clamp((Metres - 30.f) / 90.f, 0.f, 1.f), Away = FMath::Clamp((Metres - 12.f) / 60.f, 0.f, 1.f);
	const float Tune = FMath::FRandRange(0.93f, 1.02f) / FMath::Pow(FMath::Max(1.f, Big), 0.16f);          // (a bigger one is deeper)
	const float Own = FMath::Min(1.35f, 0.9f + 0.15f * Big);
	Play(BoomPunch, At, Own * Close, Tune, FarHeard, Wait);
	Play(BoomThump, At, 0.9f * Own * Close, Tune * 0.92f, FarHeard, Wait);
	Play(BoomBody, At, 0.8f * Own * Close, Tune, FarHeard, Wait);
	Play(bInside ? BoomRoom : BoomAir, At, 0.85f * Own * Close, Tune, FarHeard, Wait + 0.01f);
	Play(BoomFar, At, 0.9f * Own * Away, Tune, FarHeard, Wait);
	if (!bInside) Play(BoomFarAir, At, Own * FMath::Max(0.45f, Away), Tune, FarHeard, Wait + 0.12f);          // (the streets give it back)
	Play(Shrapnel, At, 0.5f * Close, FMath::FRandRange(0.9f, 1.1f), ShotHeard, Wait + FMath::FRandRange(0.05f, 0.18f));
	// what was thrown up comes down
	for (int32 i = 0; i < 3; ++i)
		Play(StoneRain, At + FMath::VRand() * FVector(450.0, 450.0, 0.0), 0.7f, FMath::FRandRange(0.85f, 1.1f), NearHeard, Wait + 0.45f + 0.33f * i + FMath::FRand() * 0.25f);
	for (int32 i = 0; bGlass && i < 2; ++i)
		Play(GlassRain, At + FMath::VRand() * FVector(350.0, 350.0, 0.0), 0.8f, FMath::FRandRange(0.9f, 1.1f), NearHeard, Wait + 0.3f + 0.4f * i + FMath::FRand() * 0.2f);
	return true;
}

// ------------------------------------------------------------------------------------------------------------------------ the guns and bullets

// A shot fired at At, with the recordings; without them, false (the gun makes its own bang).
bool ASunsetCityDirector::GunSound(int32 Which, const FVector& At)
{
	return Effects.IsValid() && Effects->Shot(Which, At, CamLoc, InRoom >= 0);
}

// The fire at a gun's muzzle.
void ASunsetCityDirector::MuzzleFlash(int32 Which, USceneComponent* On, const FVector& At, const FRotator& Way)
{
	if (!Effects.IsValid()) return;
	Effects->Show(GetWorld(), FSunsetBlasts::Muzzle, At, Way + FRotator(0.f, 0.f, FMath::FRand() * 360.f), Which == 3 ? 1.1f : Which == 2 ? 0.75f : 0.6f, On, true);
}

// What a bullet does to what it hits: dust and chips, sparks, glass; and the mark it leaves.
void ASunsetCityDirector::HitMark(const FHitResult& Hit, float Size)
{
	UWorld* W = GetWorld();
	if (!Effects.IsValid() || !W) return;
	const AActor* A = Hit.GetActor();
	const FVector At = FVector(Hit.ImpactPoint) + FVector(Hit.ImpactNormal) * 0.6;
	const float Wait = float(FVector::Dist(At, CamLoc)) * 0.01f / SunsetBlast::SoundPerSecond;
	FString Of = Hit.PhysMaterial.IsValid() ? Hit.PhysMaterial->GetName() : FString();
	const FString Bone = Hit.BoneName.ToString();
	FSunsetBlasts::EFx Fx = FSunsetBlasts::HitStone;
	FSunsetBlasts::ESound Sound = FSunsetBlasts::OnStone;
	if (IsCar(A))
	{
		const bool bPane = SunsetBlast::Says(Bone, TEXT("glass")) || SunsetBlast::Says(Bone, TEXT("wind")) || SunsetBlast::Says(Of, TEXT("glass"));
		Fx = bPane ? FSunsetBlasts::HitGlass : FSunsetBlasts::HitMetal;
		Sound = bPane ? FSunsetBlasts::OnGlass : FSunsetBlasts::Shrapnel;
	}
	else if (SunsetBlast::Says(Of, TEXT("glass"))) { Fx = FSunsetBlasts::HitGlass; Sound = FSunsetBlasts::OnGlass; }
	else if (SunsetBlast::Says(Of, TEXT("metal")) || SunsetBlast::Says(Of, TEXT("steel"))) { Fx = FSunsetBlasts::HitMetal; Sound = FSunsetBlasts::Shrapnel; }
	else if (SunsetBlast::Says(Of, TEXT("wood"))) Fx = FSunsetBlasts::HitWood;
	Effects->Show(W, Fx, At, FVector(Hit.ImpactNormal).Rotation(), Size, nullptr, true);
	Effects->Play(Sound, At, Sound == FSunsetBlasts::Shrapnel ? 0.35f : 0.6f, FMath::FRandRange(0.92f, 1.08f), FSunsetBlasts::NearHeard, Wait);
}

// ------------------------------------------------------------------------------------------------------------------------ explosions

// The look and the sound of one. Kind: 0 a grenade, 1 a rocket, 2 a car's tank.
void ASunsetCityDirector::ShowBlast(const FVector& At, float Radius, int32 Kind)
{
	UWorld* W = GetWorld();
	if (!Effects.IsValid() || !W) { PlainBlast(At, Radius); return; }
	const bool bInside = InRoom >= 0;
	const float Big = Kind == 0 ? 1.f : Kind == 1 ? 1.7f : 2.2f;

	// on the ground if it is near: the dust, the burnt mark and what lies about go there
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetBlastGround), false, PlayerPawn.Get());
	Q.AddIgnoredActor(this);
	FHitResult Floor;
	FCollisionObjectQueryParams Still(ECC_WorldStatic);
	const bool bFloor = W->LineTraceSingleByObjectType(Floor, At + FVector(0, 0, 30), At - FVector(0, 0, 260), Still, Q);
	const FVector Base = bFloor ? FVector(Floor.ImpactPoint) : At;

	const FSunsetBlasts::EFx First = Kind == 0 ? FSunsetBlasts::BlastMid : FSunsetBlasts::Blast;
	const FSunsetBlasts::EFx Fx = Effects->Has(First) ? First : FSunsetBlasts::Blast;
	const bool bShown = Effects->Show(W, Fx, Base + FVector(0, 0, 4), FRotator(0.f, FMath::FRand() * 360.f, 0.f), Kind == 0 ? 0.9f : Kind == 1 ? 1.f : 1.15f) != nullptr;
	if (!bShown) PlainBlast(At, Radius);
	else Effects->Flash(this, At + FVector(0, 0, 90), 75000.f * Big, 9000.f * Big, bInside ? 0.7f : 1.1f, bInside ? 2500.f : 6500.f);

	// walls near it: dust and chips fly out of them
	bool bGlass = Kind == 2;
	int32 Marks = 0;
	for (int32 i = 0; i < 12 && Marks < 5; ++i)
	{
		const float Turn = (float(i) + FMath::FRand() * 0.6f) * 2.f * PI / 12.f;
		const FVector Dir(FMath::Cos(Turn), FMath::Sin(Turn), FMath::FRandRange(-0.05f, 0.5f));
		FHitResult Wall;
		if (!W->LineTraceSingleByChannel(Wall, At + FVector(0, 0, 60), At + FVector(0, 0, 60) + Dir.GetSafeNormal() * Radius * 1.1f, ECC_Visibility, Q)) continue;
		if (!Wall.Component.IsValid() || Wall.Component->GetCollisionObjectType() != ECC_WorldStatic || Wall.ImpactNormal.Z > 0.7) continue;
		const FString Of = Wall.PhysMaterial.IsValid() ? Wall.PhysMaterial->GetName() : FString();
		const bool bPane = SunsetBlast::Says(Of, TEXT("glass"));
		bGlass |= bPane;
		Effects->Show(W, bPane ? FSunsetBlasts::HitGlass : FSunsetBlasts::HitStone, FVector(Wall.ImpactPoint) + FVector(Wall.ImpactNormal), FVector(Wall.ImpactNormal).Rotation(), 2.6f);
		++Marks;
	}

	// what goes on burning, and the smoke over it
	if (bFloor && Kind != 2)
	{
		const int32 Fires = Kind == 0 ? 1 : 3;
		for (int32 i = 0; i < Fires; ++i)
		{
			const float Turn = FMath::FRand() * 2.f * PI;
			const FVector Out = FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0) * FMath::FRandRange(40.f, i == 0 ? 80.f : 260.f);
			FHitResult Spot;
			if (!W->LineTraceSingleByObjectType(Spot, Base + Out + FVector(0, 0, 90), Base + Out - FVector(0, 0, 120), Still, Q)) continue;
			Effects->Keep(W, FSunsetBlasts::Fire, Spot.ImpactPoint, FRotator(0.f, FMath::FRand() * 360.f, 0.f), FMath::FRandRange(0.6f, 1.1f), FMath::FRandRange(6.f, 13.f), true);
		}
		if (!bInside) Effects->Keep(W, FSunsetBlasts::Plume, Base, FRotator::ZeroRotator, Kind == 0 ? 0.8f : 1.5f, Kind == 0 ? 5.f : 13.f);
	}

	if (!Effects->Boom(At, CamLoc, Big, bInside, bGlass) && PlayerGun) PlayerGun->Bang(FMath::Clamp(2.5f - float(FVector::Dist(At, PlayerLoc)) / 3000.f, 0.4f, 2.5f));
	Rumble(1.f - float(FVector::Dist(At, PlayerLoc)) / 5000.f, 0.5f, true);
}

// Kind: 0 a grenade, 1 a rocket, 2 a car's tank.
void ASunsetCityDirector::Explode(const FVector& At, float Radius, float Damage, int32 Kind)
{
	UWorld* W = GetWorld();
	ShowBlast(At, Radius, Kind);

	// what it hits: people, cars, anything loose, and you
	TArray<FOverlapResult> Hit;
	FCollisionObjectQueryParams O;
	O.AddObjectTypesToQuery(ECC_Pawn);
	O.AddObjectTypesToQuery(ECC_PhysicsBody);
	O.AddObjectTypesToQuery(ECC_Vehicle);
	O.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetBlast), false, this);
	W->OverlapMultiByObjectType(Hit, At, FQuat::Identity, O, FCollisionShape::MakeSphere(Radius), Q);
	TSet<AActor*> Done;
	for (const FOverlapResult& R : Hit)
	{
		AActor* A = R.GetActor();
		if (!A || Done.Contains(A)) continue;
		Done.Add(A);
		const FVector L = A->GetActorLocation();
		const FVector Out = ((L - At).GetSafeNormal() + FVector(0, 0, 0.6f)).GetSafeNormal();
		if (IsCar(A))
		{
			// (how near its body is, not its middle)
			const FBox Body = A->GetComponentsBoundingBox(false);
			const float Near = 1.f - FMath::Clamp(float(FMath::Sqrt(Body.ComputeSquaredDistanceToPoint(At))) / Radius, 0.f, 1.f);
			if (bInCar && A == PlayerPawn.Get()) Hurt(Damage * 0.35f * Near);
			HitCar(A, Near, At);
			continue;
		}
		const float K = 1.f - FMath::Clamp(float(FVector::Dist(L, At)) / Radius, 0.f, 1.f);
		if (A == PlayerPawn.Get())
		{
			if (!Clear(At + FVector(0, 0, 40), PlayerEye, PlayerPawn.Get(), nullptr) && !Clear(At + FVector(0, 0, 40), PlayerLoc, PlayerPawn.Get(), nullptr)) continue;          // (a wall between you and it)
			Hurt(Damage * (0.25f + 0.75f * K));
			if (ACharacter* Me = Cast<ACharacter>(A); Me && bOnFoot && K > 0.2f && Health > 0.f) Me->LaunchCharacter(Out * (260.f + 420.f * K), true, true);
			continue;
		}
		if (IsPerson(A)) { HurtPerson(A, Damage * (0.4f + 0.6f * K), Out * (700.f + 900.f * K), At, false); continue; }
		if (UPrimitiveComponent* Prim = R.GetComponent())
		{
			if (Prim->IsSimulatingPhysics()) Prim->AddRadialImpulse(At, Radius * 1.6f, 1200.f, ERadialImpulseFalloff::RIF_Linear, true);
		}
	}
	Alarm(At, 3, TEXT("An explosion: the police are on their way"));
}

// The plain way, where the effects are not there: a ball of light that grows and goes out.
void ASunsetCityDirector::PlainBlast(const FVector& At, float Radius)
{
	FSunsetBlast* B = nullptr;
	for (FSunsetBlast& X : Blasts) if (X.Life <= 0.f) { B = &X; break; }
	if (!B) B = &Blasts.AddDefaulted_GetRef();
	if (!B->Mesh)
	{
		B->Mesh = NewObject<UStaticMeshComponent>(this);
		B->Mesh->SetStaticMesh(Sphere ? Sphere.Get() : Cube.Get());
		B->Mesh->SetMobility(EComponentMobility::Movable);
		B->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		B->Mesh->SetCastShadow(false);
		B->Mesh->SetupAttachment(GetRootComponent());
		B->Mesh->SetUsingAbsoluteLocation(true);
		B->Mesh->SetUsingAbsoluteScale(true);
		if (UMaterialInstanceDynamic* Bright = GlowAdd ? UMaterialInstanceDynamic::Create(GlowAdd, this) : nullptr)
		{
			Bright->SetVectorParameterValue(TEXT("Color"), FLinearColor(60.f, 18.f, 3.f));
			B->Mesh->SetMaterial(0, Bright);
		}
		B->Mesh->RegisterComponent();
		B->Light = NewObject<UPointLightComponent>(this);
		B->Light->SetMobility(EComponentMobility::Movable);
		B->Light->SetupAttachment(GetRootComponent());
		B->Light->SetUsingAbsoluteLocation(true);
		B->Light->SetIntensityUnits(ELightUnits::Candelas);
		B->Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.22f));
		B->Light->SetCastShadows(false);
		B->Light->RegisterComponent();
	}
	B->Pos = At;
	B->Radius = Radius;
	B->Life = 0.7f;
	B->Mesh->SetWorldLocation(At);
	B->Mesh->SetVisibility(true);
	B->Light->SetWorldLocation(At + FVector(0, 0, 80));
	B->Light->SetAttenuationRadius(Radius * 7.f);
}

void ASunsetCityDirector::UpdateBlasts(float Real)
{
	for (FSunsetBlast& B : Blasts)
	{
		if (B.Life <= 0.f) continue;
		B.Life -= Real;
		const float T = 1.f - FMath::Clamp(B.Life / 0.7f, 0.f, 1.f);          // 0 at the bang, 1 when it is gone
		if (B.Life <= 0.f)
		{
			if (B.Mesh) B.Mesh->SetVisibility(false);
			if (B.Light) B.Light->SetIntensity(0.f);
			continue;
		}
		const float Grow = FMath::Sqrt(FMath::Clamp(T * 3.f, 0.f, 1.f));
		const float Shrink = 1.f - FMath::Clamp((T - 0.35f) / 0.65f, 0.f, 1.f);
		if (B.Mesh) B.Mesh->SetWorldScale3D(FVector(FMath::Max(0.01f, B.Radius / 50.f * 0.55f * Grow * (0.4f + 0.6f * Shrink))));
		if (B.Light) B.Light->SetIntensity(120000.f * Shrink * Shrink);
	}

	if (!Effects.IsValid())
	{
		// (once the city is up: the start has enough to load)
		if (GetWorld()->GetTimeSeconds() < 5.0) return;
		Effects = MakeShared<FSunsetBlasts>();
		Effects->Home = this;
		Effects->Start();
	}
	Effects->Tick(GetWorld(), Real);
	UpdateWrecks(Real);

	// standing in a fire hurts
	BurnIn -= Real;
	if (BurnIn <= 0.f && bOnFoot && CustodyKind == 0 && Effects->Burns(PlayerGround))
	{
		BurnIn = 0.45f;
		Hurt(6.f);
	}
}

// ------------------------------------------------------------------------------------------------------------------------ cars

bool ASunsetCityDirector::IsCar(const AActor* A) const
{
	return A && A != this && A->FindComponentByClass<UChaosVehicleMovementComponent>() != nullptr;
}

// An explosion Near a car (1: at it, 0: at the edge of its reach): thrown aside; near enough, its tank goes at once; a little further off it
// catches fire first.
void ASunsetCityDirector::HitCar(AActor* Car, float Near, const FVector& From)
{
	if (!Car) return;
	const FBox Body = Car->GetComponentsBoundingBox(false);
	const FVector Middle = Body.IsValid ? Body.GetCenter() : Car->GetActorLocation();
	const FVector Out = ((Middle - From).GetSafeNormal2D() + FVector(0, 0, 0.55)).GetSafeNormal();
	UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Car->GetRootComponent());
	if (Root && Root->IsSimulatingPhysics())
	{
		Root->WakeAllRigidBodies();
		Root->AddImpulse(Out * (120.f + 620.f * Near), NAME_None, true);
		const FVector Over = FVector::CrossProduct(FVector::UpVector, Out).GetSafeNormal();          // (it rolls away from the blast)
		Root->AddAngularImpulseInRadians(Over * (0.3f + 1.6f * Near) + FMath::VRand() * 0.3f, NAME_None, true);
	}
	if (!Effects.IsValid()) { if (FSunsetCop* C = CopOf(Car)) if (!C->bWrecked) WreckCop(*C); return; }

	int32 n = Effects->Wrecks.IndexOfByPredicate([Car](const FSunsetWreck& X) { return X.Car.Get() == Car; });
	if (n >= 0 && Effects->Wrecks[n].bBlown) return;
	const bool bYours = bInCar && Car == PlayerPawn.Get();
	float Fuse = Near > 0.42f ? FMath::FRandRange(0.05f, 0.2f) : Near > 0.1f ? FMath::FRandRange(3.5f, 7.f) : -1.f;
	if (bYours && Near <= 0.8f && Fuse > 0.f) Fuse = FMath::Max(Fuse, 3.8f);          // (time to get out)
	if (Fuse < 0.f) return;
	if (n < 0)
	{
		n = Effects->Wrecks.AddDefaulted();
		Effects->Wrecks[n].Car = Car;
	}
	FSunsetWreck& Wreck = Effects->Wrecks[n];
	const bool bWasAlight = Wreck.Fuse >= 0.f;
	Wreck.Fuse = bWasAlight ? FMath::Min(Wreck.Fuse, Fuse) : Fuse;
	Wreck.Last = Car->GetActorLocation();
	if (bWasAlight || Wreck.Fuse < 0.5f) return;
	// alight: flames out of the bonnet and from under the front of it, and black smoke
	Effects->Keep(GetWorld(), FSunsetBlasts::Fire, SunsetBlast::OnCar(Car, 0.60, 0.1, 0.12), FRotator::ZeroRotator, 1.7f, Wreck.Fuse + 1.f, true, Car);
	Effects->Keep(GetWorld(), FSunsetBlasts::Fire, SunsetBlast::OnCar(Car, 0.78, -0.45, -0.7), FRotator::ZeroRotator, 1.f, Wreck.Fuse + 1.f, true, Car);
	Effects->Keep(GetWorld(), FSunsetBlasts::Plume, SunsetBlast::OnCar(Car, 0.55, 0.0, 0.3), FRotator::ZeroRotator, 1.1f, Wreck.Fuse + 1.f, false, Car);
	if (bYours) Say(TEXT("GET OUT"), TEXT("The car is on fire: it is about to blow up"));
}

// Its tank goes.
void ASunsetCityDirector::BlowCar(int32 Index)
{
	if (!Effects.IsValid() || !Effects->Wrecks.IsValidIndex(Index)) return;
	AActor* Car = Effects->Wrecks[Index].Car.Get();
	Effects->Wrecks[Index].bBlown = true;
	Effects->Wrecks[Index].Since = 0.f;
	if (!Car) return;
	UWorld* W = GetWorld();
	const bool bYours = bInCar && Car == PlayerPawn.Get();
	if (FSunsetCop* C = CopOf(Car)) { if (!C->bWrecked) WreckCop(*C); }
	const FBox Body = Car->GetComponentsBoundingBox(false);
	const FVector Middle = Body.IsValid ? Body.GetCenter() : Car->GetActorLocation() + FVector(0, 0, 70);

	// burnt from end to end, and its windows gone
	UMaterialInterface* Burnt = Effects->Burnt();
	UMaterialInterface* Gone = Effects->Gone();
	{
		FSunsetWreck& Wreck = Effects->Wrecks[Index];
		UMaterialInstanceDynamic* Hot = Burnt ? UMaterialInstanceDynamic::Create(Burnt, this) : nullptr;
		if (Hot) { Hot->SetScalarParameterValue(TEXT("Heat"), 1.f); Wreck.Hot.Add(Hot); }
		TArray<UMeshComponent*> Meshes;
		Car->GetComponents<UMeshComponent>(Meshes);
		for (UMeshComponent* M : Meshes)
		{
			if (!M || !M->IsRegistered()) continue;
			const bool bPane = SunsetBlast::Says(M->GetName(), TEXT("glass")) || SunsetBlast::Says(M->GetName(), TEXT("window"));
			for (int32 s = 0; s < M->GetNumMaterials(); ++s)
			{
				UMaterialInterface* Was = M->GetMaterial(s);
				const FString Name = Was ? Was->GetName() : FString();
				FSunsetWreck::FPaint& P = Wreck.Paints.AddDefaulted_GetRef();
				P.Mesh = M;
				P.Slot = s;
				P.Was.Reset(Was);
				UMaterialInterface* Now = (bPane || SunsetBlast::Says(Name, TEXT("glass")) || SunsetBlast::Says(Name, TEXT("window"))) && Gone ? Gone : Hot ? static_cast<UMaterialInterface*>(Hot) : Burnt;
				if (Now) M->SetMaterial(s, Now);
			}
		}
	}
	Effects->PutOut(Car);
	Effects->Show(W, FSunsetBlasts::Shards, Middle + FVector(0, 0, 40), FRotator::ZeroRotator, 1.5f);
	Effects->Show(W, FSunsetBlasts::Burst, Middle, FRotator::ZeroRotator, 2.f);

	// up it goes
	if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Car->GetRootComponent()))
	{
		if (Root->IsSimulatingPhysics())
		{
			Root->WakeAllRigidBodies();
			Root->AddImpulse(FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(430.f, 640.f)), NAME_None, true);
			Root->AddAngularImpulseInRadians(Car->GetActorForwardVector() * FMath::FRandRange(-1.5f, 1.5f) + Car->GetActorRightVector() * FMath::FRandRange(-0.9f, 0.9f), NAME_None, true);
		}
	}
	Explode(Middle, 560.f, 170.f, 2);

	// it goes on burning
	if (Effects.IsValid() && Effects->Wrecks.IsValidIndex(Index) && Effects->Wrecks[Index].Car.Get() == Car)
	{
		// (out of the windows, the engine and the boot; the smoke stands over the street for a good while)
		Effects->Keep(W, FSunsetBlasts::Fire, SunsetBlast::OnCar(Car, -0.05, 0.0, -0.1), FRotator::ZeroRotator, 2.7f, FMath::FRandRange(26.f, 34.f), true, Car);
		Effects->Keep(W, FSunsetBlasts::Fire, SunsetBlast::OnCar(Car, 0.62, 0.0, 0.05), FRotator::ZeroRotator, 2.f, FMath::FRandRange(20.f, 30.f), true, Car);
		Effects->Keep(W, FSunsetBlasts::Fire, SunsetBlast::OnCar(Car, -0.72, 0.2, -0.1), FRotator::ZeroRotator, 1.6f, FMath::FRandRange(16.f, 26.f), true, Car);
		Effects->Keep(W, FSunsetBlasts::Plume, SunsetBlast::OnCar(Car, 0.1, 0.0, 0.6), FRotator::ZeroRotator, 2.2f, FMath::FRandRange(36.f, 48.f), false, Car);
	}
	if (bYours) Hurt(400.f);
}

void ASunsetCityDirector::UpdateWrecks(float Real)
{
	if (!Effects.IsValid()) return;
	for (int32 i = Effects->Wrecks.Num() - 1; i >= 0; --i)
	{
		AActor* Car = Effects->Wrecks[i].Car.Get();
		if (!Car) { Effects->Wrecks.RemoveAt(i); continue; }
		FSunsetWreck& Wreck = Effects->Wrecks[i];
		if (!Wreck.bBlown)
		{
			Wreck.Fuse -= Real;
			if (Wreck.Fuse <= 0.f) BlowCar(i);          // (Wreck may have moved: more cars may have been added)
			continue;
		}
		Wreck.Since += Real;
		// it goes nowhere under its own power
		if (UChaosVehicleMovementComponent* Move = Car->FindComponentByClass<UChaosVehicleMovementComponent>())
		{
			Move->SetThrottleInput(0.f);
			Move->SetSteeringInput(0.f);
			Move->SetHandbrakeInput(true);
		}
		const float Heat = FMath::Clamp(1.f - Wreck.Since / 14.f, 0.f, 1.f);
		for (const TWeakObjectPtr<UMaterialInstanceDynamic>& H : Wreck.Hot) if (UMaterialInstanceDynamic* D = H.Get()) D->SetScalarParameterValue(TEXT("Heat"), Heat * Heat);
		// City Sample took it back (put away, or used as another car somewhere else): it looks as it did again
		const FVector Now = Car->GetActorLocation();
		const bool bTaken = Car->IsHidden() || FVector::Dist(Now, Wreck.Last) > 2500.0;
		Wreck.Last = Now;
		if (!bTaken) continue;
		for (const FSunsetWreck::FPaint& P : Wreck.Paints) if (UMeshComponent* M = P.Mesh.Get()) M->SetMaterial(P.Slot, P.Was.Get());
		Effects->PutOut(Car);
		Effects->Wrecks.RemoveAt(i);
	}
}
