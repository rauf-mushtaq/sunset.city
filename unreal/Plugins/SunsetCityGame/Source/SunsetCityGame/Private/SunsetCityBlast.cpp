// Explosions: a rocket's, a grenade's, a car's tank. The fireball, the thick smoke, the sparks and what is thrown about, a flash that lights the
// street, fires and smoke that stay for a while, people and cars thrown, cars that catch fire and blow up (and take the next one with them), and
// the bang, which takes its time to arrive from far off. And, from the same place, what the guns sound like and what bullets knock out of walls.
//
// The effects are Epic's own (its free Niagara Examples Pack) and City Sample's, the recordings Lyra's: both are looked for in the game's project
// as it starts and come in quietly. What is not there is done the plain way (ShowBlast).
#include "SunsetCityBlast.h"
#include "SunsetCityDirector.h"
#include "SunsetCityGunModel.h"
#include "SunsetCityHurt.h"
#include "SunsetCityMass.h"
#include "SunsetCitySynth.h"

#include "Camera/PlayerCameraManager.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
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
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionDepthFade.h"
#include "Materials/MaterialExpressionDivide.h"
#include "Materials/MaterialExpressionDotProduct.h"
#include "Materials/MaterialExpressionEyeAdaptationInverse.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNoise.h"
#include "Materials/MaterialExpressionPower.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#endif

static TAutoConsoleVariable<int32> CVarScBlasts(TEXT("sc.Blasts"), 1, TEXT("Explosions, flashes and bullets with Epic's effects (1) or the plain way (0)."));
static TAutoConsoleVariable<float> CVarScFireStops(TEXT("sc.FireStops"), 0.f, TEXT("How bright fire and flashes are, in stops more (or less) than the effects were made."));
static TAutoConsoleVariable<float> CVarScFireSame(TEXT("sc.FireSame"), 1.f,
	TEXT("How far fire and flashes look as bright on screen in full sun as they do indoors (1), rather than the same in the street whatever the light (0)."));
static TAutoConsoleVariable<float> CVarScFlashLight(TEXT("sc.FlashLight"), 1.f, TEXT("How strongly an explosion lights the street round it (1: as it is made, 0: not at all)."));
static TAutoConsoleVariable<int32> CVarScFlashSmoke(TEXT("sc.FlashSmoke"), 0, TEXT("Whether that light falls on the explosion's own smoke too (1: it goes white) or not (0)."));
static TAutoConsoleVariable<float> CVarScBallFire(TEXT("sc.BallFire"), 1.7f, TEXT("How bright a ball of fire is on screen."));
static TAutoConsoleVariable<float> CVarScBallSmoke(TEXT("sc.BallSmoke"), 2.4f, TEXT("How bright the smoke is that it turns into."));
static TAutoConsoleVariable<float> CVarScWreckRust(TEXT("sc.WreckRust"), 1.f, TEXT("How rusty a burnt-out car is."));
static TAutoConsoleVariable<float> CVarScWreckAsh(TEXT("sc.WreckAsh"), 1.f, TEXT("How much pale ash lies on it."));
static TAutoConsoleVariable<float> CVarScWreckSoot(TEXT("sc.WreckSoot"), 1.f, TEXT("How black it is with soot."));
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
		{ TEXT("SFX/Lyra_MeleeWhoosh"), 4 },
		{ TEXT("SFX/Lyra_MeleeImpact"), 3 },
		{ TEXT("Footsteps/Lyra_Plyr_Land_Generic"), 4 },
	};
	static const TCHAR* const SoundsIn = TEXT("/Game/Audio/Sounds/");
	static const TCHAR* const KnobsAt = TEXT("/Game/NiagaraExamples/MPC_NiagaraExamples");
	// (Unity Labs' simulated explosions, CC0: 64 moments of each on a sheet, brought in with the rooms' pictures)
	static const TCHAR* const BallsAt[3] = { TEXT("/Game/SunsetCity/Interiors/Pictures/T_SC_sc_fire_ball"), TEXT("/Game/SunsetCity/Interiors/Pictures/T_SC_sc_fire_roll"),
		TEXT("/Game/SunsetCity/Interiors/Pictures/T_SC_sc_fire_burst") };
	static constexpr float BallLasts = 5.f;          // (seconds)

	// Which of the 64 it has got to after so many seconds: fast while it burns, slower once it is smoke. (The first 40 are the simulation's own
	// frames 3 to 42, then every 2.35th.)
	float MomentOf(float T)
	{
		const float Fast = 46.f, Slow = 13.f;
		const float F = T * Fast < 40.f ? 2.f + T * Fast : 42.f + (T - 40.f / Fast) * Slow;
		return FMath::Clamp(F <= 42.f ? F - 3.f : F < 44.f ? 39.f + (F - 42.f) * 0.5f : 40.f + (F - 44.f) * (23.f / 54.f), 0.f, 62.99f);
	}

	static constexpr float SoundPerSecond = 343.f;          // (metres)

#if WITH_EDITOR
	template <typename T> T* Node(UMaterial* Mat)
	{
		T* Made = NewObject<T>(Mat);
		Mat->GetExpressionCollection().AddExpression(Made);
		return Made;
	}

	// ... one whose class the engine keeps to itself: by its name. (Its fields can be set all the same.)
	template <typename T> T* NodeCalled(UMaterial* Mat, const TCHAR* Class)
	{
		UClass* Kind = FindObject<UClass>(nullptr, *(FString(TEXT("/Script/Engine.")) + Class));
		if (!Kind || !Kind->IsChildOf(UMaterialExpression::StaticClass())) return nullptr;
		UMaterialExpression* Made = NewObject<UMaterialExpression>(Mat, Kind);
		Mat->GetExpressionCollection().AddExpression(Made);
		return static_cast<T*>(Made);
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

		const auto Share01 = [Mat](const TCHAR* Name)
		{
			UMaterialExpressionScalarParameter* P = Node<UMaterialExpressionScalarParameter>(Mat);
			P->ParameterName = Name;
			P->DefaultValue = 1.f;
			return P;
		};
		UMaterialExpression* Wide = Blotches(Mat, Where, 0.018f, 3);
		UMaterialExpression* Fine = Blotches(Mat, Where, 0.11f, 3);
		// (City Sample's scans: a dark red rust with black streaks, and a worn, scratched mask; else the rooms' concrete, and flat colours)
		UTexture2D* Rust = FirstOf({ TEXT("/Game/Material/MaterialLayer/Textures/T_Corrosion_Rust_01_C") });
		UTexture2D* Worn = FirstOf({ TEXT("/Game/Effect/Vehicle/Textures/T_tile_GrungeScratches"), TEXT("/Game/SunsetCity/Interiors/Pictures/T_SC_hangar_concrete_floor_diff_2k") });
		UMaterialExpression* Scuff = Worn ? Of(Mat, Round(Mat, Worn, Where, Share, 170.f), true, false, false) : Scaled(Mat, Fine, 0.4f, 0.45f);
		// bare steel, dark and scratched, gone brown in patches (none of it while it is still hot: that comes as it cools)
		UMaterialExpression* Dull = Both(Mat, Colour(Mat, 0.040f, 0.037f, 0.035f), Scaled(Mat, Scuff, 0.8f, 0.55f));
		UMaterialExpression* Brown = Rust ? Both(Mat, Round(Mat, Rust, Where, Share, 110.f), Colour(Mat, 0.31f, 0.44f, 0.62f)) : Both(Mat, Colour(Mat, 0.040f, 0.024f, 0.016f), Scaled(Mat, Fine, 0.5f, 1.f));
		UMaterialExpression* Gone0 = Both(Mat, Within(Mat, Sum(Mat, Scaled(Mat, Wide, 1.0f, 0.5f), Scaled(Mat, Fine, 0.5f))), Scaled(Mat, Heat, -0.85f, 1.f));
		UMaterialExpression* Steel = From(Mat, Dull, Brown, Within(Mat, Both(Mat, Scaled(Mat, Gone0, 0.8f), Share01(TEXT("Rust")))));
		// ash: thin, in patches, on what faces up
		UMaterialExpression* Ash = Both(Mat, Colour(Mat, 0.082f, 0.079f, 0.074f), Scaled(Mat, Scuff, 0.9f, 0.55f));
		UMaterialExpression* Up = Within(Mat, Of(Mat, Faces, false, false, true));
		UMaterialExpression* Lies = Within(Mat, Sum(Mat, Sum(Mat, Scaled(Mat, Fine, 0.8f), Scaled(Mat, Scuff, 0.8f, -0.40f)), Sum(Mat, Scaled(Mat, Wide, 0.6f), Scaled(Mat, Up, 1.25f, -0.62f))));
		UMaterialExpression* Base = From(Mat, Steel, Ash, Within(Mat, Both(Mat, Both(Mat, Scaled(Mat, Lies, 0.62f), Scaled(Mat, Heat, -0.8f, 1.f)), Share01(TEXT("Ash")))));
		// soot: in big soft clouds, black towards the road, and all over it at first
		UMaterialExpression* Low = Within(Mat, Scaled(Mat, Of(Mat, Where, false, false, true), -1.f / 45.f, 1.25f));
		UMaterialExpression* Black = Within(Mat, Sum(Mat, Sum(Mat, Scaled(Mat, Wide, 1.3f, 0.46f), Low), Scaled(Mat, Heat, 0.8f)));
		Base = From(Mat, Base, Colour(Mat, 0.0095f, 0.009f, 0.0085f), Within(Mat, Both(Mat, Scaled(Mat, Black, 0.86f), Share01(TEXT("Soot")))));
		Mat->GetEditorOnlyData()->BaseColor.Connect(0, Base);
		Mat->GetEditorOnlyData()->Roughness.Connect(0, Within(Mat, Scaled(Mat, Fine, 0.10f, 0.86f)));
		UMaterialExpressionConstant* Metal = Node<UMaterialExpressionConstant>(Mat);
		Metal->R = 0.12f;
		Mat->GetEditorOnlyData()->Metallic.Connect(0, Metal);

		UMaterialExpression* Spots = Within(Mat, Scaled(Mat, Both(Mat, Within(Mat, Scaled(Mat, Fine, 2.6f, -1.2f)), Within(Mat, Scaled(Mat, Wide, 2.4f, -0.5f))), 1.f));
		UMaterialExpression* Glow = Both(Mat, Both(Mat, Spots, Heat), Colour(Mat, 30.f, 3.8f, 0.4f));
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

	// Nothing: clear as air. (Cut away instead, City Sample's panes came out black.)
	UMaterialInterface* MakeGone()
	{
#if WITH_EDITOR
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->SetShadingModel(MSM_Unlit);
		Mat->BlendMode = BLEND_Translucent;
		Mat->bUsedWithSkeletalMesh = true;
		Mat->bUsedWithInstancedStaticMeshes = true;
		UMaterialExpressionConstant* None = Node<UMaterialExpressionConstant>(Mat);
		None->R = 0.f;
		Mat->GetEditorOnlyData()->Opacity.Connect(0, None);
		Mat->PostEditChange();
		return Mat;
#else
		return nullptr;
#endif
	}

	// One moment of a ball of fire and the next, laid over each other: how bright the smoke is (red), the fire's own light (green, by its stops) and
	// how thick it is (alpha). At: over the sheet, cm from its middle.
	static const TCHAR* const BallLook =
		TEXT("float K = clamp(Moment, 0, 62.99), I = floor(K), A = K - I;\n")
		TEXT("float2 P = saturate(At.xy / 100 + 0.5);\n")
		TEXT("float High = dot(At.xy / 100, Ground.xy) + Ground.z;\n")          // (over the road, in widths of the picture)
		TEXT("if (Flip > 0.5) P.x = 1 - P.x;\n")
		TEXT("P = P * 0.99 + 0.005;\n")
		TEXT("float2 Cell = float2(I - 8 * floor(I / 8), floor(I / 8));\n")
		TEXT("float4 Row = Texture2DSampleLevel(Pictures, PicturesSampler, (Cell + float2(P.x, 0.42)) / 8, 4);\n")
		TEXT("float Rough = saturate(1.2 * (0.6 * Row.g + 0.4 * Row.r));\n")          // (how far up it is torn there: more where it burns)
		TEXT("float4 Out = 0;\n")
		TEXT("[unroll] for (int n = 0; n < 2; n++)\n")
		TEXT("{\n")
		TEXT("  float C = I + n;\n")
		TEXT("  float4 T = Texture2DSample(Pictures, PicturesSampler, (float2(C - 8 * floor(C / 8), floor(C / 8)) + P) / 8);\n")
		TEXT("  float S = T.r * T.r * 0.12;\n")
		TEXT("  float F = 0.08 * (exp2(9.65 * T.g) - 1);\n")
		TEXT("  F = F / (1 + F / 14);\n")
		TEXT("  float G = saturate(log2(max(F, 0.001) / 0.4) / 6);\n")
		TEXT("  float3 Of = float3(1, 0.23 + 0.42 * G, 0.03 + 0.26 * G * G);\n")
		TEXT("  Out += float4((S * Smoke * float3(1, 0.96, 0.92) + F * Fire * Of) * T.a, T.a) * (n == 0 ? 1 - A : A);\n")
		TEXT("}\n")
		TEXT("return Out * smoothstep(0, 1, saturate(High / (0.025 + 0.13 * Rough)));\n");

	// The paint of a ball of fire: as bright on screen whatever the light (no camera is set for a fire), soft where it meets the road and the walls.
	UMaterialInterface* MakeBall(UTexture2D* Sheet)
	{
#if WITH_EDITOR
		if (!Sheet) return nullptr;
		UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		Mat->SetShadingModel(MSM_Unlit);
		Mat->BlendMode = BLEND_AlphaComposite;
		Mat->TwoSided = true;
		Mat->bEnableResponsiveAA = true;
		const auto Number = [Mat](const TCHAR* Name, float Value)
		{
			UMaterialExpressionScalarParameter* P = Node<UMaterialExpressionScalarParameter>(Mat);
			P->ParameterName = Name;
			P->DefaultValue = Value;
			return P;
		};
		UMaterialExpressionTextureObjectParameter* Pictures = Node<UMaterialExpressionTextureObjectParameter>(Mat);
		Pictures->ParameterName = TEXT("Pictures");
		Pictures->Texture = Sheet;
		Pictures->AutoSetSampleType();
		UMaterialExpressionTransformPosition* Where = Node<UMaterialExpressionTransformPosition>(Mat);
		Where->Input.Connect(0, Node<UMaterialExpressionWorldPosition>(Mat));
		Where->TransformSourceType = TRANSFORMPOSSOURCE_World;
		Where->TransformType = TRANSFORMPOSSOURCE_Local;
		UMaterialExpressionCustom* Look = Node<UMaterialExpressionCustom>(Mat);
		Look->Description = TEXT("SunsetFireball");
		Look->OutputType = CMOT_Float4;
		Look->Code = BallLook;
		Look->Inputs.Reset();
		const auto Give = [Look](const TCHAR* Name, UMaterialExpression* E)
		{
			FCustomInput& In = Look->Inputs.AddDefaulted_GetRef();
			In.InputName = Name;
			In.Input.Connect(0, E);
		};
		Give(TEXT("Pictures"), Pictures);
		Give(TEXT("At"), Where);
		Give(TEXT("Moment"), Number(TEXT("Moment"), 0.f));
		Give(TEXT("Flip"), Number(TEXT("Flip"), 0.f));
		Give(TEXT("Smoke"), Number(TEXT("Smoke"), 2.4f));
		Give(TEXT("Fire"), Number(TEXT("Fire"), 1.7f));
		UMaterialExpressionVectorParameter* Ground = Node<UMaterialExpressionVectorParameter>(Mat);
		Ground->ParameterName = TEXT("Ground");
		Ground->DefaultValue = FLinearColor(0.f, 0.f, 10.f, 0.f);
		Give(TEXT("Ground"), Ground);
		UMaterialExpressionDepthFade* Soft = NodeCalled<UMaterialExpressionDepthFade>(Mat, TEXT("MaterialExpressionDepthFade"));
		if (!Soft) return nullptr;
		Soft->FadeDistance.Connect(0, Number(TEXT("Soft"), 90.f));
		UMaterialExpression* There = Both(Mat, Soft, Number(TEXT("Fade"), 1.f));
		UMaterialExpressionComponentMask* Thick = Node<UMaterialExpressionComponentMask>(Mat);
		Thick->Input.Connect(0, Look);
		Thick->R = Thick->G = Thick->B = false;
		Thick->A = true;
		UMaterialExpressionEyeAdaptationInverse* Seen = NodeCalled<UMaterialExpressionEyeAdaptationInverse>(Mat, TEXT("MaterialExpressionEyeAdaptationInverse"));
		if (!Seen) return nullptr;
		Seen->LightValueInput.Connect(0, Both(Mat, Of(Mat, Look, true, true, true), There));
		Seen->AlphaInput.Connect(0, Number(TEXT("Same"), 1.f));
		Mat->GetEditorOnlyData()->EmissiveColor.Connect(0, Seen);
		Mat->GetEditorOnlyData()->Opacity.Connect(0, Both(Mat, Thick, There));
		Mat->PostEditChange();
		return Mat;
#else
		return nullptr;
#endif
	}

	bool Says(const FString& Name, const TCHAR* Word) { return Name.Contains(Word, ESearchCase::IgnoreCase); }

	// A push from an explosion. (In a row of parked cars each one that goes up pushes the others: none of them faster than one blast could throw it.)
	void Throw(UPrimitiveComponent* Root, const FVector& By)
	{
		const FVector Has = Root->GetPhysicsLinearVelocity();
		const FVector Flat = FVector(Has.X + By.X, Has.Y + By.Y, 0.0).GetClampedToMaxSize(FMath::Max(Has.Size2D(), 560.0));
		Root->AddImpulse(FVector(Flat.X, Flat.Y, FMath::Min(Has.Z + By.Z, FMath::Max(Has.Z, 540.0))) - Has, NAME_None, true);
	}

	// Glass, a lamp's cover, the blur of a wheel that turns: what is seen through.
	bool IsClear(const UMaterialInterface* M)
	{
		if (!M) return false;
		const EBlendMode Blend = M->GetBlendMode();
		const FString Name = M->GetName();
		return (Blend != BLEND_Opaque && Blend != BLEND_Masked) || Says(Name, TEXT("glass")) || Says(Name, TEXT("window")) || Says(Name, TEXT("windshield")) || Says(Name, TEXT("blur"));
	}

	// Burnt from end to end, and its windows gone: every part it has by now that is not yet.
	void PaintWreck(FSunsetBlasts& Fx, FSunsetWreck& Wreck, UObject* Outer)
	{
		AActor* Car = Wreck.Car.Get();
		UMaterialInterface* Burnt = Fx.Burnt();
		UMaterialInterface* Gone = Fx.Gone();
		if (!Car || !Burnt) return;
		if (Wreck.Hot.Num() == 0)
		{
			for (const bool bRubber : { false, true })          // (its steel; and what is left of the tyres, which is black)
			{
				UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Burnt, Outer);
				if (!Made) continue;
				Made->SetScalarParameterValue(TEXT("Heat"), 1.f);
				Made->SetScalarParameterValue(TEXT("Rust"), CVarScWreckRust.GetValueOnGameThread() * (bRubber ? 0.3f : 1.f));
				Made->SetScalarParameterValue(TEXT("Ash"), CVarScWreckAsh.GetValueOnGameThread() * (bRubber ? 0.35f : 1.f));
				Made->SetScalarParameterValue(TEXT("Soot"), CVarScWreckSoot.GetValueOnGameThread() * (bRubber ? 1.2f : 1.f));
				Wreck.Hot.Add(Made);
			}
		}
		const auto PaintOf = [&Wreck, Burnt](int32 n) { return Wreck.Hot.IsValidIndex(n) && Wreck.Hot[n].IsValid() ? static_cast<UMaterialInterface*>(Wreck.Hot[n].Get()) : Burnt; };
		UMaterialInterface* Steel = PaintOf(0);
		UMaterialInterface* Rubber = PaintOf(1);
		TArray<UMeshComponent*> Meshes;
		Car->GetComponents<UMeshComponent>(Meshes);
		for (UMeshComponent* M : Meshes)
		{
			if (!M || !M->IsRegistered()) continue;
			const UStaticMeshComponent* Fixed = Cast<UStaticMeshComponent>(M);
			const FString Called = M->GetName() + TEXT(" ") + (Fixed && Fixed->GetStaticMesh() ? Fixed->GetStaticMesh()->GetName() : FString());
			const int32 Slots = M->GetNumMaterials();
			int32 Clear = 0;
			for (int32 s = 0; s < Slots; ++s) if (IsClear(M->GetMaterial(s))) ++Clear;
			if (Says(Called, TEXT("glass")) || Says(Called, TEXT("_trans")) || Says(Called, TEXT("blur")) || (Slots > 0 && Clear == Slots))
			{
				if (!M->IsVisible()) continue;
				M->SetVisibility(false);
				Wreck.Away.AddUnique(M);
				continue;
			}
			UMaterialInterface* Hot = Says(Called, TEXT("wheel_")) && !Says(Called, TEXT("steering")) ? Rubber : Steel;
			for (int32 s = 0; s < Slots; ++s)
			{
				UMaterialInterface* Was = M->GetMaterial(s);
				if (Was == Steel || Was == Rubber || (Gone && Was == Gone)) continue;
				const bool bKnown = Wreck.Paints.ContainsByPredicate([M, s](const FSunsetWreck::FPaint& P) { return P.Mesh.Get() == M && P.Slot == s; });
				if (!bKnown)
				{
					FSunsetWreck::FPaint& P = Wreck.Paints.AddDefaulted_GetRef();
					P.Mesh = M;
					P.Slot = s;
					P.Was.Reset(Was);
				}
				M->SetMaterial(s, Gone && IsClear(Was) ? Gone : Hot);
			}
		}
	}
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
	for (int32 i = 0; i < 3; ++i) if (FPackageName::DoesPackageExist(SunsetBlast::BallsAt[i])) Ask(SunsetBlast::BallsAt[i], 3, i);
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
	else if (Kind == 3)
	{
		BallSheets[Which].Reset(Cast<UTexture2D>(Got));
		if (!BallPaint.IsValid()) BallPaint.Reset(SunsetBlast::MakeBall(BallSheets[Which].Get()));
	}
	else if (UMaterialParameterCollection* M = Cast<UMaterialParameterCollection>(Got)) Knobs.Reset(M);
	if (NumIn + NumFailed == NumAsked)
	{
		int32 Fx = 0, Kinds = 0;
		for (const TStrongObjectPtr<UNiagaraSystem>& S : Systems) Fx += S.IsValid() ? 1 : 0;
		for (const TArray<TStrongObjectPtr<USoundBase>>& S : Sounds) Kinds += S.Num() > 0 ? 1 : 0;
		int32 Fires = 0;
		for (const TStrongObjectPtr<UTexture2D>& S : BallSheets) Fires += S.IsValid() ? 1 : 0;
		UE_LOG(LogTemp, Log, TEXT("Sunset City effects: %d of %d effects, %d of 3 balls of fire and %d of %d kinds of sound are in (%d files, %d would not load)"), Fx, int32(NumFx), Fires, Kinds,
			int32(NumSounds), NumIn, NumFailed);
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
		Now->SetVectorParameterValue(TEXT("Base Color"), FLinearColor(0.105f, 0.099f, 0.093f, 1.f));
		Now->SetScalarParameterValue(TEXT("Opacity Gain"), 1.3f);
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

bool FSunsetBlasts::Fireball(const FVector& At, float Size, bool bOnRoad)
{
	AActor* Holder = Home.Get();
	if (!Holder || !BallPaint.IsValid() || CVarScBlasts.GetValueOnGameThread() == 0) return false;
	if (!Flat.IsValid()) Flat.Reset(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	if (!Flat.IsValid()) return false;
	// the big one, two that roll out low on either side of it, and one that breaks out of its top
	struct FPart { int32 Sheet; float In, Cm, Out, Up, Rise, Rate; };
	static const FPart Parts[] = {
		{ 0, 0.f, 1050.f, 0.f, 210.f, 270.f, 1.f },
		{ 1, 0.05f, 760.f, 210.f, 130.f, 210.f, 1.1f },
		{ 2, 0.09f, 700.f, 230.f, 120.f, 180.f, 1.15f },
		{ 1, 0.16f, 640.f, 70.f, 330.f, 360.f, 0.9f },
	};
	float Turn = FMath::FRand() * 360.f;
	for (const FPart& P : Parts)
	{
		UTexture2D* Pictures = BallSheets[P.Sheet].IsValid() ? BallSheets[P.Sheet].Get() : nullptr;
		if (!Pictures) continue;
		FBall* B = nullptr;
		for (FBall& X : Balls) if (X.Age >= SunsetBlast::BallLasts) { B = &X; break; }
		if (!B && Balls.Num() >= 32)
		{
			B = &Balls[0];
			for (FBall& X : Balls) if (X.Age > B->Age) B = &X;
		}
		if (!B) B = &Balls.AddDefaulted_GetRef();
		UStaticMeshComponent* C = B->Sheet.Get();
		UMaterialInstanceDynamic* Look = B->Look.Get();
		if (!C || !Look)
		{
			if (C) C->DestroyComponent();
			C = NewObject<UStaticMeshComponent>(Holder);
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(Flat.Get());
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->SetReceivesDecals(false);
			C->bAffectDynamicIndirectLighting = false;
			C->bAffectDistanceFieldLighting = false;
			C->bVisibleInRayTracing = false;
			C->SetupAttachment(Holder->GetRootComponent());
			C->SetUsingAbsoluteLocation(true);
			C->SetUsingAbsoluteRotation(true);
			C->SetUsingAbsoluteScale(true);
			C->SetVisibility(false);
			Look = UMaterialInstanceDynamic::Create(BallPaint.Get(), C);
			C->SetMaterial(0, Look);
			C->RegisterComponent();
			B->Sheet = C;
			B->Look = Look;
		}
		if (!Look) continue;
		Turn += 140.f + FMath::FRand() * 50.f;
		B->At = At + (FRotator(0.f, Turn, 0.f).Vector() * P.Out + FVector(0.0, 0.0, P.Up)) * Size;
		B->Road = bOnRoad ? At.Z : -1.e9;
		B->In = P.In;
		B->Age = 0.f;
		B->Cm = P.Cm * Size * FMath::FRandRange(0.94f, 1.08f);
		B->Rise = P.Rise * Size;
		B->Rate = P.Rate * FMath::FRandRange(0.94f, 1.06f) / FMath::Sqrt(FMath::Clamp(Size, 0.45f, 1.3f));          // (a small one is over sooner)
		B->Lean = P.Sheet == 0 ? FMath::FRandRange(-5.f, 5.f) : FMath::FRandRange(-14.f, 14.f);
		Look->SetTextureParameterValue(TEXT("Pictures"), Pictures);
		Look->SetScalarParameterValue(TEXT("Flip"), FMath::RandBool() ? 1.f : 0.f);
		Look->SetScalarParameterValue(TEXT("Moment"), 0.f);
		Look->SetScalarParameterValue(TEXT("Soft"), 0.11f * B->Cm);
		Look->SetScalarParameterValue(TEXT("Same"), CVarScFireSame.GetValueOnGameThread());
		Look->SetScalarParameterValue(TEXT("Fire"), CVarScBallFire.GetValueOnGameThread());
		Look->SetScalarParameterValue(TEXT("Smoke"), CVarScBallSmoke.GetValueOnGameThread());
		C->SetVisibility(false);
	}
	return true;
}

// Each on, in the game's own time (slow motion too): up, wider, thinner, and turned to the camera.
void FSunsetBlasts::RollBalls(UWorld* W)
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(W, 0);
	if (!Cam) return;
	const FVector Eye = Cam->GetCameraLocation(), Over = FRotationMatrix(Cam->GetCameraRotation()).GetUnitAxis(EAxis::Z);
	const float Step = W->GetDeltaSeconds();
	for (FBall& B : Balls)
	{
		if (B.Age >= SunsetBlast::BallLasts) continue;
		UStaticMeshComponent* C = B.Sheet.Get();
		UMaterialInstanceDynamic* Look = B.Look.Get();
		if (!C || !Look) { B.Age = 1000.f; continue; }
		if (B.In > 0.f) { B.In -= Step; continue; }
		B.Age += Step * B.Rate;
		if (B.Age >= SunsetBlast::BallLasts) { C->SetVisibility(false); continue; }
		const float Wide = B.Cm * (1.f + 0.28f * (1.f - FMath::Exp(-B.Age / 1.2f)));
		FVector Here = B.At + FVector(0.0, 0.0, B.Rise * (1.f - FMath::Exp(-B.Age / 1.4f)));
		const FVector Front = (Eye - Here).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		FVector Up = FVector::UpVector - Front * Front.Z;
		if (Up.SizeSquared() < 0.02) Up = Over - Front * FVector::DotProduct(Over, Front);          // (from right above it)
		Up = Up.GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector).RotateAngleAxis(B.Lean, Front);
		const FVector Right = FVector::CrossProduct(Front, Up);
		// (towards you, by about how deep it is, and as big to the eye as before: what stands inside the fire is swallowed by it, and it
		// comes down on the road in front of its middle, as a ball does)
		const double Away = FMath::Max(1.0, FVector::Dist(Eye, Here)), Near = FMath::Min(0.24 * double(Wide), 0.4 * Away);
		Here += Front * Near;
		const double Now = double(Wide) * (Away - Near) / Away;
		C->SetWorldLocationAndRotation(Here, FRotationMatrix::MakeFromXY(Right, -Up).Rotator());
		C->SetWorldScale3D(FVector(Now / 100.0, Now / 100.0, 1.0));
		// (its lowest edge is torn, not cut along the road)
		Look->SetVectorParameterValue(TEXT("Ground"), B.Road > -1.e8 ? FLinearColor(float(Right.Z), float(-Up.Z), float((Here.Z - B.Road) / Now), 0.f) : FLinearColor(0.f, 0.f, 10.f, 0.f));
		Look->SetScalarParameterValue(TEXT("Moment"), SunsetBlast::MomentOf(B.Age));
		Look->SetScalarParameterValue(TEXT("Fade"), FMath::Clamp((SunsetBlast::BallLasts - B.Age) / 2.2f, 0.f, 1.f));
		C->SetVisibility(true);
	}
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
	RollBalls(W);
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
			L->SetIntensity(700.f * K.Size * Share * Flicker);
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
	for (FBall& B : Balls) if (UStaticMeshComponent* C = B.Sheet.Get()) C->DestroyComponent();
	Balls.Reset();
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
	// the ball of fire; Epic's effect round it: stones, sparks, dust and the flare (and its own small puff of fire where the pictures are missing)
	const float Size = (Kind == 0 ? 0.52f : Kind == 1 ? 1.f : 1.2f) * (bInside ? 0.5f : 1.f);
	const bool bBall = Effects->Fireball(bFloor ? Base : At - FVector(0, 0, 170.0 * Size), Size, bFloor);
	UNiagaraComponent* Round = Effects->Show(W, Fx, Base + FVector(0, 0, 4), FRotator(0.f, FMath::FRand() * 360.f, 0.f), (Kind == 0 ? 1.f : Kind == 1 ? 1.45f : 1.7f) * (bInside ? 0.7f : 1.f));
	if (Round && bBall) Round->SetEmitterEnable(TEXT("NE_Explosion"), false);
	if (!Round && !bBall) PlainBlast(At, Radius);
	else Effects->Flash(this, At + FVector(0, 0, 90), 75000.f * Big, 9000.f * Big, bInside ? 0.8f : 1.5f, bInside ? 2500.f : 6500.f);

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
			if (bInCar && A == PlayerPawn.Get()) HurtMe(Damage * 0.35f * Near, Out * 300.0, At, SunsetHurt::Blast);
			HitCar(A, Near, At);
			continue;
		}
		const float K = 1.f - FMath::Clamp(float(FVector::Dist(L, At)) / Radius, 0.f, 1.f);
		if (A == PlayerPawn.Get())
		{
			if (!Clear(At + FVector(0, 0, 40), PlayerEye, PlayerPawn.Get(), nullptr) && !Clear(At + FVector(0, 0, 40), PlayerLoc, PlayerPawn.Get(), nullptr)) continue;          // (a wall between you and it)
			HurtMe(Damage * (0.25f + 0.75f * K), Out * (350.f + 750.f * K), At, SunsetHurt::Blast);          // (thrown off your feet, near enough)
			continue;
		}
		if (IsPerson(A))
		{
			// (as it gets to them, one after the other: SunsetCityHurt.cpp)
			const FVector Push = Out * (700.f + 900.f * K);
			const float Hurts = Damage * (0.4f + 0.6f * K);
			if (Bodies.IsValid()) Bodies->Later.Add({ A, Hurts, float(FVector::Dist(L, At)) / 34300.f, Push, At, SunsetHurt::Blast });
			else HurtPerson(A, Hurts, Push, At, false, SunsetHurt::Blast);
			continue;
		}
		if (UPrimitiveComponent* Prim = R.GetComponent())
		{
			if (Prim->IsSimulatingPhysics()) Prim->AddRadialImpulse(At, Radius * 1.6f, 1200.f, ERadialImpulseFalloff::RIF_Linear, true);
		}
	}
	Alarm(At, 3, TEXT("An explosion: the police are on their way"));
	Panic(At, 4500.f, 20.f);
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
		HurtMe(6.f, FVector::ZeroVector, PlayerLoc, SunsetHurt::Blast);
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
		SunsetBlast::Throw(Root, Out * (120.f + 620.f * Near));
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

	SunsetBlast::PaintWreck(*Effects, Effects->Wrecks[Index], this);
	SunsetMass::NoDriver(W, Car);
	Effects->PutOut(Car);
	Effects->Show(W, FSunsetBlasts::Shards, Middle + FVector(0, 0, 40), FRotator::ZeroRotator, 1.5f);
	Effects->Show(W, FSunsetBlasts::Burst, Middle, FRotator::ZeroRotator, 2.f);

	// up it goes
	if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Car->GetRootComponent()))
	{
		if (Root->IsSimulatingPhysics())
		{
			Root->WakeAllRigidBodies();
			SunsetBlast::Throw(Root, FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(400.f, 540.f)));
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
	if (bYours) HurtMe(400.f, FVector(0, 0, 500), Middle, SunsetHurt::Blast);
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
		Wreck.PaintIn -= Real;
		if (Wreck.PaintIn <= 0.f)
		{
			Wreck.PaintIn = Wreck.Since < 4.f ? 0.15f : 1.f;
			SunsetBlast::PaintWreck(*Effects, Wreck, this);
			SunsetMass::NoDriver(GetWorld(), Car);
		}
		const float Heat = FMath::Clamp(1.f - Wreck.Since / 40.f, 0.f, 1.f);
		for (const TWeakObjectPtr<UMaterialInstanceDynamic>& H : Wreck.Hot) if (UMaterialInstanceDynamic* D = H.Get()) D->SetScalarParameterValue(TEXT("Heat"), Heat * Heat);
		// City Sample took it back (put away, or used as another car somewhere else): it looks as it did again
		const FVector Now = Car->GetActorLocation();
		const bool bTaken = Car->IsHidden() || FVector::Dist(Now, Wreck.Last) > 2500.0;
		Wreck.Last = Now;
		if (!bTaken) continue;
		for (const FSunsetWreck::FPaint& P : Wreck.Paints) if (UMeshComponent* M = P.Mesh.Get()) M->SetMaterial(P.Slot, P.Was.Get());
		for (const TWeakObjectPtr<UMeshComponent>& M : Wreck.Away) if (M.IsValid()) M->SetVisibility(true);
		Effects->PutOut(Car);
		Effects->Wrecks.RemoveAt(i);
	}
}
