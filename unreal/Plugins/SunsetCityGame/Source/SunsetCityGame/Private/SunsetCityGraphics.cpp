#include "SunsetCityGraphics.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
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

	// The graphics card's own memory in MB (0 if the engine cannot tell).
	int64 VramMB()
	{
		FTextureMemoryStats Stats; RHIGetTextureMemoryStats(Stats);
		return Stats.DedicatedVideoMemory > 0 ? Stats.DedicatedVideoMemory / (1024 * 1024) : 0;
	}
}

// A card with 8 GB or less (an RTX 4060 or 5060, say): City Sample at full Ultra fills its memory and stutters, so every preset is
// trimmed to fit (see Apply), and the first start uses Fast.
bool FSunsetCityGraphics::LowMemory()
{
	return FPlatformMemory::GetConstants().TotalPhysicalGB <= 24;
}

bool FSunsetCityGraphics::SmallCard()
{
	const int64 V = VramMB();
	return V > 0 && V <= 9 * 1024;
}

int32 FSunsetCityGraphics::Saved()
{
	int32 P = SmallCard() ? 0 : 1;
	if (GConfig)
	{
		// (once, on an 8 GB card: start again from Fast, even if Ultra was chosen before this was made to fit)
		bool bFitted = false;
		GConfig->GetBool(Section, TEXT("FittedSmallCard"), bFitted, GGameUserSettingsIni);
		if (SmallCard() && !bFitted)
		{
			GConfig->SetBool(Section, TEXT("FittedSmallCard"), true, GGameUserSettingsIni);
			GConfig->SetInt(Section, TEXT("GraphicsPreset"), 0, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
		GConfig->GetInt(Section, TEXT("GraphicsPreset"), P, GGameUserSettingsIni);
	}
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
	// (City Sample's lighting needs ray tracing: the project has no mesh distance fields, so software Lumen has nothing to trace and the
	// screen fills with red warnings. Every preset keeps hardware ray tracing on; Fast lights from Lumen's cheaper surface cache.)
	const bool bRT = true;
	const bool bSmall = SmallCard();
	// Lighting: Lumen everywhere; with ray tracing on the card, hit lighting (reflections show real lit surfaces, not a rough copy).
	Set(TEXT("r.DynamicGlobalIlluminationMethod"), TEXT("1"));
	Set(TEXT("r.ReflectionMethod"), TEXT("1"));
	Set(TEXT("r.Lumen.HardwareRayTracing"), bRT ? TEXT("1") : TEXT("0"));
	Set(TEXT("r.RayTracing.Enable"), TEXT("1"));
	Set(TEXT("r.Lumen.HardwareRayTracing.LightingMode"), Preset >= 1 && (!bSmall || Preset == 2) ? TEXT("2") : TEXT("0"));          // (hit lighting costs too much on an 8 GB card, but on Cinematic)
	Set(TEXT("r.Lumen.Reflections.HardwareRayTracing.Translucent.Refraction.EnableForProject"), Preset >= 1 ? TEXT("1") : TEXT("0"));
	Set(TEXT("r.Lumen.TranslucencyReflections.FrontLayer.Enable"), Preset >= 1 && !bSmall ? TEXT("1") : TEXT("0"));          // (glass and windscreens reflect properly)
	Set(TEXT("r.Lumen.Reflections.MaxRoughnessToTrace"), Preset >= 1 ? TEXT("0.6") : TEXT("0.4"));
	Set(TEXT("r.Lumen.Reflections.DownsampleFactor"), Preset == 2 ? TEXT("1") : TEXT("2"));
	Set(TEXT("r.Lumen.ScreenProbeGather.ScreenTraces"), TEXT("1"));
	// Shadows: virtual shadow maps (sharp, detailed shadows from the sun on every brick).
	Set(TEXT("r.Shadow.Virtual.Enable"), TEXT("1"));
	Set(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), bSmall ? (Preset == 2 ? TEXT("-0.5") : TEXT("0")) : Preset == 2 ? TEXT("-1.5") : TEXT("-0.5"));
	Set(TEXT("r.MegaLights.Enable"), Preset == 2 ? TEXT("1") : TEXT("0"));
	Set(TEXT("r.Shadow.Virtual.MaxPhysicalPages"), bSmall ? TEXT("2048") : TEXT("4096"));          // (the shadow maps' memory)
	if (bSmall)
	{
		// (not r.Nanite.Streaming.StreamingPoolSize: changing it while the game runs stops the engine with an assertion)
		Set(TEXT("r.Lumen.SurfaceCache.CardTexelDensityScale"), Preset == 0 ? TEXT("0.5") : TEXT("0.75"));
		Set(TEXT("r.SkinCache.SceneMemoryLimitInMB"), TEXT("96"));
	}
	// Detail: Nanite at full detail, further view distance.
	Set(TEXT("r.Nanite.MaxPixelsPerEdge"), Preset == 0 ? TEXT("2") : TEXT("1"));
	Set(TEXT("r.ViewDistanceScale"), Preset == 0 ? TEXT("1") : bSmall ? TEXT("1.2") : TEXT("1.5"));
	Set(TEXT("foliage.LODDistanceScale"), Preset == 0 ? TEXT("1") : bSmall ? TEXT("1.5") : TEXT("2"));
	Set(TEXT("r.SkeletalMeshLODBias"), Preset == 0 || bSmall ? TEXT("0") : TEXT("-1"));
	// Texture memory: the engine's default pool is far too small for City Sample ("Texture streaming pool over budget, expect extremely poor
	// performance"): textures thrash in and out every frame, which stutters and smears. Give it a share of the card's own memory instead
	// (about half, a little more on Cinematic), never less than 2 GB or more than 16 GB; if the card's memory is not known, 5 GB.
	{
		// (on an 8 GB card a smaller share: Nanite, Lumen and the shadow maps need the rest)
		const int64 Vram = VramMB();
		const float Share = bSmall ? (Preset == 0 ? 0.28f : 0.32f) : Preset == 0 ? 0.45f : Preset == 1 ? 0.55f : 0.6f;
		const int64 PoolMB = Vram > 0 ? FMath::Clamp<int64>((int64)(Vram * Share), 2000, 16000) : 5000;
		Set(TEXT("r.Streaming.PoolSize"), *FString::Printf(TEXT("%lld"), PoolMB));
		Set(TEXT("r.Streaming.LimitPoolSizeToVRAM"), TEXT("1"));
		UE_LOG(LogTemp, Log, TEXT("Sunset City: graphics card memory %lld MB, texture pool %lld MB."), Vram, PoolMB);
	}
	// A PC with 16 GB of memory (City Sample wants 32): less of the city is kept loaded around the player (the rest is drawn as distant
	// simplified blocks, as it is anyway), and fine detail is not drawn as far, so the game does not run out of memory.
	if (LowMemory())
	{
		Set(TEXT("r.ViewDistanceScale"), Preset == 2 ? TEXT("1") : TEXT("0.8"));
		Set(TEXT("foliage.LODDistanceScale"), TEXT("1"));
		Set(TEXT("r.SkeletalMeshLODBias"), TEXT("1"));
		if (World && GEngine)
		{
			GEngine->Exec(World, TEXT("wp.Runtime.OverrideRuntimeSpatialHashLoadingRange -grid=0 -range=20000"));
		}
	}
	// Image: Temporal Super Resolution, which draws a share of the screen's pixels and brings the picture up to full size. Too small a share
	// and the whole game is soft (a fixed 58% drew a 1080p screen from 626 lines), so the share comes from the screen's height: enough for
	// about 860 lines on Fast, 1080 on Ultra and 1440 on Cinematic (810, 940 and 1080 on an 8 GB card), never under half, never over all.
	int32 OutHeight = 0;
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D ViewSize(0.0, 0.0);
		GEngine->GameViewport->GetViewportSize(ViewSize);
		OutHeight = int32(ViewSize.Y);
	}
	if (OutHeight < 360) OutHeight = 1080;          // (no window yet: as for a 1080p screen)
	const float WantLines = bSmall ? (Preset == 0 ? 810.f : Preset == 1 ? 940.f : 1080.f) : Preset == 0 ? 860.f : Preset == 1 ? 1080.f : 1440.f;
	const int32 Percent = FMath::Clamp(FMath::RoundToInt(WantLines / float(OutHeight) * 100.f), 50, 100);
	Set(TEXT("r.AntiAliasingMethod"), TEXT("4"));
	Set(TEXT("r.ScreenPercentage"), *FString::FromInt(Percent));
	Set(TEXT("r.TSR.History.ScreenPercentage"), Preset == 2 && !bSmall ? TEXT("200") : TEXT("100"));
	Set(TEXT("r.Tonemapper.Sharpen"), TEXT("0.8"));
	// No motion blur and no depth of field: both smear the picture (turning the camera blurred the whole street).
	Set(TEXT("r.MotionBlurQuality"), TEXT("0"));
	Set(TEXT("r.DepthOfFieldQuality"), TEXT("0"));
	if (GConfig)
	{
		GConfig->SetInt(Section, TEXT("GraphicsPreset"), Preset, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City: graphics preset %s%s%s, drawn at %d%% of a %d-line screen."), Name(Preset), bSmall ? TEXT(", fitted to an 8 GB card") : TEXT(""),
		LowMemory() ? TEXT(", fitted to 16 GB of memory") : TEXT(""), Percent, OutHeight);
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
	// A little bloom round bright lights, slightly darker corners and a warm, rich grade. Nothing that softens the picture: no lens fringe
	// (it smears the edges of the screen), no film grain, no motion blur, and no depth of field (over whatever City Sample's own camera has).
	S.bOverride_BloomIntensity = true;        S.BloomIntensity = 0.6f;
	S.bOverride_VignetteIntensity = true;     S.VignetteIntensity = 0.32f;
	S.bOverride_SceneFringeIntensity = true;  S.SceneFringeIntensity = 0.f;
	S.bOverride_FilmGrainIntensity = true;    S.FilmGrainIntensity = 0.f;
	S.bOverride_ColorSaturation = true;       S.ColorSaturation = FVector4(1.06, 1.04, 1.0, 1.08);
	S.bOverride_ColorContrast = true;         S.ColorContrast = FVector4(1.0, 1.0, 1.0, 1.06);
	S.bOverride_ColorGain = true;             S.ColorGain = FVector4(1.03, 1.0, 0.96, 1.0);
	S.bOverride_MotionBlurAmount = true;      S.MotionBlurAmount = 0.f;
	S.bOverride_DepthOfFieldFocalDistance = true;  S.DepthOfFieldFocalDistance = 0.f;          // (0: depth of field off)
	// Lumen at its best quality (these only cost more on a card that can take it).
	S.bOverride_LumenFinalGatherQuality = true;    S.LumenFinalGatherQuality = 2.f;
	S.bOverride_LumenReflectionQuality = true;     S.LumenReflectionQuality = 2.f;
	S.bOverride_LumenSceneLightingQuality = true;  S.LumenSceneLightingQuality = 2.f;
	S.bOverride_LumenSceneDetail = true;           S.LumenSceneDetail = 2.f;
}
