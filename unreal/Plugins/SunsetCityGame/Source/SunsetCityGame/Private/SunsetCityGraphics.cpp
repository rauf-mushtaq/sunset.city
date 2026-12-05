#include "SunsetCityGraphics.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/PostProcessVolume.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "DynamicRHI.h"

namespace
{
	const TCHAR* Section = TEXT("SunsetCity");

	// A console variable the engine may or may not have (they come and go between engine versions): set it if it is there.
	void Set(const TCHAR* Name, const TCHAR* Value)
	{
		IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name);
		if (!V) { UE_LOG(LogTemp, Verbose, TEXT("Sunset City: this engine has no %s."), Name); return; }
		if (V->TestFlags(ECVF_ReadOnly)) return;
		V->Set(Value, ECVF_SetByCode);
	}
}

int32 FSunsetCityGraphics::Saved()
{
	int32 P = 1;
	if (GConfig) GConfig->GetInt(Section, TEXT("GraphicsPreset"), P, GGameUserSettingsIni);
	return FMath::Clamp(P, 0, 2);
}

const TCHAR* FSunsetCityGraphics::Name(int32 Preset)
{
	switch (Preset)
	{
	case 0: return TEXT("Fast");
	case 2: return TEXT("Cinematic");
	default: return TEXT("Ultra (ray traced)");
	}
}

void FSunsetCityGraphics::Apply(UWorld* World, int32 Preset)
{
	Preset = FMath::Clamp(Preset, 0, 2);
	if (GEngine)
	{
		if (UGameUserSettings* S = GEngine->GetGameUserSettings())
		{
			S->SetOverallScalabilityLevel(Preset == 2 ? 4 : 3);
			S->ApplyNonResolutionSettings();
		}
	}
	const bool bRT = Preset >= 1;
	// Lighting: Lumen everywhere; with ray tracing on the card, hit lighting (reflections show real lit surfaces, not a rough copy).
	Set(TEXT("r.DynamicGlobalIlluminationMethod"), TEXT("1"));
	Set(TEXT("r.ReflectionMethod"), TEXT("1"));
	Set(TEXT("r.Lumen.HardwareRayTracing"), bRT ? TEXT("1") : TEXT("0"));
	Set(TEXT("r.Lumen.HardwareRayTracing.LightingMode"), bRT ? TEXT("2") : TEXT("0"));
	Set(TEXT("r.Lumen.Reflections.HardwareRayTracing.Translucent.Refraction.EnableForProject"), bRT ? TEXT("1") : TEXT("0"));
	Set(TEXT("r.Lumen.TranslucencyReflections.FrontLayer.Enable"), bRT ? TEXT("1") : TEXT("0"));          // (glass and windscreens reflect properly)
	Set(TEXT("r.Lumen.Reflections.MaxRoughnessToTrace"), bRT ? TEXT("0.6") : TEXT("0.4"));
	Set(TEXT("r.Lumen.Reflections.DownsampleFactor"), Preset == 2 ? TEXT("1") : TEXT("2"));
	Set(TEXT("r.Lumen.ScreenProbeGather.ScreenTraces"), TEXT("1"));
	// Shadows: virtual shadow maps (sharp, detailed shadows from the sun on every brick).
	Set(TEXT("r.Shadow.Virtual.Enable"), TEXT("1"));
	Set(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), Preset == 2 ? TEXT("-1.5") : TEXT("-0.5"));
	Set(TEXT("r.MegaLights.Enable"), Preset == 2 ? TEXT("1") : TEXT("0"));
	// Detail: Nanite at full detail, further view distance.
	Set(TEXT("r.Nanite.MaxPixelsPerEdge"), Preset == 0 ? TEXT("2") : TEXT("1"));
	Set(TEXT("r.ViewDistanceScale"), Preset == 0 ? TEXT("1") : TEXT("1.5"));
	Set(TEXT("foliage.LODDistanceScale"), Preset == 0 ? TEXT("1") : TEXT("2"));
	Set(TEXT("r.SkeletalMeshLODBias"), Preset == 0 ? TEXT("0") : TEXT("-1"));
	// Texture memory: the engine's default pool is far too small for City Sample ("Texture streaming pool over budget, expect extremely poor
	// performance"): textures thrash in and out every frame, which stutters and smears. Give it a share of the card's own memory instead
	// (about half, a little more on Cinematic), never less than 2 GB or more than 16 GB; if the card's memory is not known, 5 GB.
	{
		int64 VramMB = 0;
		FTextureMemoryStats Stats; RHIGetTextureMemoryStats(Stats);
		if (Stats.DedicatedVideoMemory > 0) VramMB = Stats.DedicatedVideoMemory / (1024 * 1024);
		const float Share = Preset == 0 ? 0.45f : Preset == 1 ? 0.55f : 0.6f;
		const int64 PoolMB = VramMB > 0 ? FMath::Clamp<int64>((int64)(VramMB * Share), 2000, 16000) : 5000;
		Set(TEXT("r.Streaming.PoolSize"), *FString::Printf(TEXT("%lld"), PoolMB));
		Set(TEXT("r.Streaming.LimitPoolSizeToVRAM"), TEXT("1"));
		UE_LOG(LogTemp, Log, TEXT("Sunset City: graphics card memory %lld MB, texture pool %lld MB."), VramMB, PoolMB);
	}
	// Image: Temporal Super Resolution.
	Set(TEXT("r.AntiAliasingMethod"), TEXT("4"));
	Set(TEXT("r.ScreenPercentage"), Preset == 0 ? TEXT("67") : Preset == 1 ? TEXT("75") : TEXT("100"));
	Set(TEXT("r.TSR.History.ScreenPercentage"), Preset == 2 ? TEXT("200") : TEXT("100"));
	Set(TEXT("r.Tonemapper.Sharpen"), TEXT("0.6"));
	Set(TEXT("r.MotionBlurQuality"), TEXT("4"));
	Set(TEXT("r.DepthOfFieldQuality"), Preset == 0 ? TEXT("2") : TEXT("4"));
	if (GConfig)
	{
		GConfig->SetInt(Section, TEXT("GraphicsPreset"), Preset, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City: graphics preset %s."), Name(Preset));
}

void FSunsetCityGraphics::SpawnLook(UWorld* World)
{
	if (!World) return;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APostProcessVolume* V = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!V) return;
	V->bUnbound = true;
	V->Priority = 50.f;
	V->BlendWeight = 1.f;
	FPostProcessSettings& S = V->Settings;
	// A film camera: a little bloom round bright lights, slightly darker corners, a touch of lens fringe and grain, and a warm, rich grade.
	S.bOverride_BloomIntensity = true;        S.BloomIntensity = 0.6f;
	S.bOverride_VignetteIntensity = true;     S.VignetteIntensity = 0.32f;
	S.bOverride_SceneFringeIntensity = true;  S.SceneFringeIntensity = 0.3f;
	S.bOverride_FilmGrainIntensity = true;    S.FilmGrainIntensity = 0.06f;
	S.bOverride_ColorSaturation = true;       S.ColorSaturation = FVector4(1.06, 1.04, 1.0, 1.08);
	S.bOverride_ColorContrast = true;         S.ColorContrast = FVector4(1.0, 1.0, 1.0, 1.06);
	S.bOverride_ColorGain = true;             S.ColorGain = FVector4(1.03, 1.0, 0.96, 1.0);
	S.bOverride_MotionBlurAmount = true;      S.MotionBlurAmount = 0.35f;
	// Lumen at its best quality (these only cost more on a card that can take it).
	S.bOverride_LumenFinalGatherQuality = true;    S.LumenFinalGatherQuality = 2.f;
	S.bOverride_LumenReflectionQuality = true;     S.LumenReflectionQuality = 2.f;
	S.bOverride_LumenSceneLightingQuality = true;  S.LumenSceneLightingQuality = 2.f;
	S.bOverride_LumenSceneDetail = true;           S.LumenSceneDetail = 2.f;
}
