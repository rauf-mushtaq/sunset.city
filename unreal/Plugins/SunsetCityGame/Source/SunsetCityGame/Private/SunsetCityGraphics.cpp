#include "SunsetCityGraphics.h"
#include "SunsetCitySteady.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "DynamicRHI.h"
#include "UObject/EnumProperty.h"
#include "UObject/UnrealType.h"
#include "EngineUtils.h"
#include "HAL/PlatformTime.h"
#include "RenderTimer.h"
#include "RHI.h"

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

	void Set(const TCHAR* Name, float Value) { Set(Name, *FString::Printf(TEXT("%g"), Value)); }

	// City Sample's sun is low and most of its streets lie in the shade of their buildings, which its camera leaves dark.
	TAutoConsoleVariable<float> CVarScBright(TEXT("sc.Bright"), 0.8f, TEXT("How much brighter the street is drawn than City Sample has it, in stops (0: as it comes)."), ECVF_Default);
	TAutoConsoleVariable<float> CVarScShade(TEXT("sc.Shade"), 0.66f, TEXT("How dark the street's shade stays against the rest of the picture: 1 as it comes, less lifts it."), ECVF_Default);
	float LitBright = -100.f, LitShade = -100.f;           // (what the look has of them now)

	// City Sample's sun stands 13 degrees over the horizon: hardly any of it comes down into the streets. Higher up it falls on the pavements and
	// the fronts of the houses, with the shadows of the trees; and the sky, which is all that lights the shade, gives more.
	TAutoConsoleVariable<float> CVarScSunHigh(TEXT("sc.SunHigh"), 35.f, TEXT("How high the city's sun stands, in degrees (0: where City Sample has it)."), ECVF_Default);
	TAutoConsoleVariable<float> CVarScSunLight(TEXT("sc.SunLight"), 0.47f, TEXT("How strong the sun is against City Sample's own (1), where sc.SunHigh has moved it."), ECVF_Default);
	TAutoConsoleVariable<float> CVarScSunWarm(TEXT("sc.SunWarm"), 5450.f, TEXT("The colour of the sun, in kelvin (0: City Sample's own, 4500, which turns skin orange once the sun is high)."), ECVF_Default);
	TAutoConsoleVariable<float> CVarScSkyLight(TEXT("sc.SkyLight"), 3.f, TEXT("How strong the light of the sky is against City Sample's own (1)."), ECVF_Default);

	TAutoConsoleVariable<float> CVarScSunSoft(TEXT("sc.SunSoft"), 2.5f, TEXT("How wide the sun is, in degrees: how soft the edges of its shadows are, further from what throws them (the real one is half a degree wide; haze widens it)."), ECVF_Default);

	struct FCityDay
	{
		TWeakObjectPtr<UDirectionalLightComponent> Sun;
		TWeakObjectPtr<USkyLightComponent> Sky;
		float SunWas = 0.f, SkyWas = 0.f, WarmWas = 0.f;        // (as City Sample has them)
		FRotator TurnWas = FRotator::ZeroRotator;
		float High = -1.f, SunBy = -1.f, SkyBy = -1.f, Warm = -1.f, Soft = -1.f;          // (as they are set now)
		double Looked = -10.0;
	};
	FCityDay CityDay;

	// The sun and the sky as sc.SunHigh, sc.SunLight and sc.SkyLight say; again when the city has new ones, or one of the three is changed.
	void FitSun(UWorld* World)
	{
		const double Now = FPlatformTime::Seconds();
		if ((!CityDay.Sun.IsValid() || !CityDay.Sky.IsValid()) && World && Now - CityDay.Looked > 1.0)
		{
			CityDay.Looked = Now;
			if (!CityDay.Sun.IsValid())
			{
				for (TActorIterator<ADirectionalLight> It(World); It; ++It)
				{
					UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(It->GetLightComponent());
					if (!L || L->Intensity <= CityDay.SunWas * 0.01f || (CityDay.Sun.IsValid() && L->Intensity <= CityDay.SunWas)) continue;
					CityDay.Sun = L;
					CityDay.SunWas = L->Intensity;
					CityDay.WarmWas = L->Temperature;
					CityDay.TurnWas = L->GetComponentRotation();
					CityDay.High = -1.f;
				}
			}
			if (!CityDay.Sky.IsValid())
			{
				for (TActorIterator<ASkyLight> It(World); It; ++It)
				{
					USkyLightComponent* L = It->GetLightComponent();
					if (!L) continue;
					CityDay.Sky = L;
					CityDay.SkyWas = L->Intensity;
					CityDay.SkyBy = -1.f;
					break;
				}
			}
		}
		const float High = CVarScSunHigh.GetValueOnGameThread(), SunBy = CVarScSunLight.GetValueOnGameThread(), SkyBy = CVarScSkyLight.GetValueOnGameThread(), Warm = CVarScSunWarm.GetValueOnGameThread(), Soft = CVarScSunSoft.GetValueOnGameThread();
		UDirectionalLightComponent* Sun = CityDay.Sun.Get();
		if (Sun && (High != CityDay.High || SunBy != CityDay.SunBy || Warm != CityDay.Warm || Soft != CityDay.Soft))
		{
			CityDay.High = High;
			CityDay.SunBy = SunBy;
			CityDay.Warm = Warm;
			CityDay.Soft = Soft;
			if (Soft > 0.f) Sun->SetLightSourceAngle(FMath::Min(Soft, 5.f));
			Sun->SetUseTemperature(true);
			Sun->SetTemperature(Warm > 1500.f ? Warm : CityDay.WarmWas);
			if (Sun->Mobility != EComponentMobility::Movable) Sun->SetMobility(EComponentMobility::Movable);
			FRotator Turn = CityDay.TurnWas;
			if (High > 0.f) Turn.Pitch = -FMath::Clamp(High, 1.f, 89.f);
			Sun->SetWorldRotation(Turn);
			Sun->SetIntensity(CityDay.SunWas * (High > 0.f ? FMath::Max(0.f, SunBy) : 1.f));
			UE_LOG(LogTemp, Log, TEXT("Sunset City: the sun was %.0f lux at %.1f degrees, now %.0f at %.1f."), CityDay.SunWas, -CityDay.TurnWas.Pitch, Sun->Intensity, -Turn.Pitch);
		}
		USkyLightComponent* Sky = CityDay.Sky.Get();
		if (Sky && SkyBy != CityDay.SkyBy)
		{
			CityDay.SkyBy = SkyBy;
			if (Sky->Mobility != EComponentMobility::Movable) Sky->SetMobility(EComponentMobility::Movable);
			Sky->SetIntensity(CityDay.SkyWas * FMath::Max(0.f, SkyBy));
			UE_LOG(LogTemp, Log, TEXT("Sunset City: the light of the sky was %.1f, now %.1f."), CityDay.SkyWas, Sky->Intensity);
		}
	}

	int32 NowPreset = -1;                                  // (the one applied last)
	TWeakObjectPtr<APostProcessVolume> LookVolume;         // the city's look, over the whole map
	SunsetSteady::FSteady Steady, CardSteady;                    // how long the frames take, and how long the graphics card takes of them

	// Lumen's own quality: how many rays, and how finely the city is lit for them. (Each costs as much as it says: 2 is twice 1.)
	void FitLook()
	{
		APostProcessVolume* V = LookVolume.Get();
		if (!V || NowPreset < 0) return;
		const bool bSmall = FSunsetCityGraphics::SmallCard();
		const float Q = NowPreset == FSunsetCityGraphics::Cinematic ? 2.f : NowPreset == FSunsetCityGraphics::Ultra ? (bSmall ? 1.25f : 2.f) : 1.f;
		FPostProcessSettings& S = V->Settings;
		S.bOverride_LumenFinalGatherQuality = true;    S.LumenFinalGatherQuality = Q;
		S.bOverride_LumenReflectionQuality = true;     S.LumenReflectionQuality = Q;
		S.bOverride_LumenSceneLightingQuality = true;  S.LumenSceneLightingQuality = Q;
		S.bOverride_LumenSceneDetail = true;           S.LumenSceneDetail = Q;
	}

	// The street's light in the camera: City Sample's own exposure, brighter (sc.Bright), with what lies in the shade lifted (sc.Shade).
	void FitLight(bool bAgain)
	{
		APostProcessVolume* V = LookVolume.Get();
		const float Bright = CVarScBright.GetValueOnGameThread(), Shade = CVarScShade.GetValueOnGameThread();
		if (!V || (!bAgain && Bright == LitBright && Shade == LitShade)) return;
		LitBright = Bright;
		LitShade = Shade;
		FPostProcessSettings& S = V->Settings;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = FSunsetCityGraphics::StreetBias(V->GetWorld());
		S.bOverride_AutoExposureMaxBrightness = true;
		S.AutoExposureMaxBrightness = FSunsetCityGraphics::StreetMost(V->GetWorld());
		// (the eye gets used to the light quickly and to the dark slowly: black smoke in front of you must not turn the street behind it white)
		S.bOverride_AutoExposureSpeedUp = true;
		S.AutoExposureSpeedUp = 5.f;
		S.bOverride_AutoExposureSpeedDown = true;
		S.AutoExposureSpeedDown = 0.9f;
		FSunsetCityGraphics::Grade(S, TEXT("LocalExposureShadowContrastScale"), FMath::Clamp(Shade, 0.3f, 1.f));
		FSunsetCityGraphics::Grade(S, TEXT("LocalExposureHighlightContrastScale"), 0.75);          // (the sky and the sunlit fronts kept in hand as the rest goes up)
		FSunsetCityGraphics::Grade(S, TEXT("LocalExposureDetailStrength"), 1.0);
	}

	// The screen's height in lines.
	int32 ScreenLines()
	{
		FVector2D ViewSize(0.0, 0.0);
		if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(ViewSize);
		return ViewSize.Y >= 360.0 ? int32(ViewSize.Y) : 1080;          // (no window yet: as for a 1080p screen)
	}

	// The PS5 graphics with some steps off (SunsetCitySteady.h says when): Trim, of what the processor has to go through (how far things are
	// drawn); CardTrim, of what the graphics card draws finely (only when it is the card that is slow: less detail does nothing for a busy
	// processor but make the picture worse). First what is missed least. All of these can change as the game runs.
	void TrimTo(int32 Trim, int32 CardTrim)
	{
		const int32 T = FMath::Clamp(Trim, 0, SunsetSteady::MaxTrim), C = FMath::Clamp(CardTrim, 0, SunsetSteady::MaxTrim);
		const bool bLow = FSunsetCityGraphics::LowMemory();
		static const float Shadows[4] = { -1.f, -0.5f, 0.5f, 1.25f },          // (the first: a jumper's folds are not jagged in the shade)
			 Far[4] = { 1.f, 0.85f, 0.7f, 0.6f }, Edge[4] = { 1.f, 1.15f, 1.3f, 1.6f }, Rough[4] = { 0.4f, 0.4f, 0.3f, 0.2f };
		static const float Fronts[4] = { 28.f, 24.f, 18.f, 12.f };
		Set(TEXT("r.ViewDistanceScale"), Far[T] * (bLow ? 0.8f : 1.f));
		Set(TEXT("foliage.LODDistanceScale"), Far[T]);
		Set(TEXT("sc.Fronts"), Fronts[T]);
		Set(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), Shadows[C] - (FSunsetCityGraphics::SmallCard() ? 0.f : 0.25f));
		Set(TEXT("r.Nanite.MaxPixelsPerEdge"), Edge[C]);
		Set(TEXT("r.Lumen.Reflections.MaxRoughnessToTrace"), Rough[C]);
		Set(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"), C >= 3 ? 32.f : 16.f);
		Set(TEXT("r.SkeletalMeshLODBias"), C >= 3 || bLow ? 1.f : 0.f);          // (people look worse for it: the last thing to go)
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
	int32 P = PS5;
	if (GConfig)
	{
		// (once: the game is made for the PS5 graphics now, so it starts from them even if another was chosen before there were any)
		bool bMoved = false;
		GConfig->GetBool(Section, TEXT("StartedFromPS5"), bMoved, GGameUserSettingsIni);
		if (!bMoved)
		{
			GConfig->SetBool(Section, TEXT("StartedFromPS5"), true, GGameUserSettingsIni);
			GConfig->SetInt(Section, TEXT("GraphicsPreset"), PS5, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
		GConfig->GetInt(Section, TEXT("GraphicsPreset"), P, GGameUserSettingsIni);
	}
	return FMath::Clamp(P, 0, NumPresets - 1);
}

// The next one as they stand in SETTINGS, from the cheapest up: Fast, PS5, Ultra, Cinematic, and round again.
int32 FSunsetCityGraphics::Next(int32 Preset, bool bBack)
{
	static const int32 Order[NumPresets] = { Fast, PS5, Ultra, Cinematic };
	int32 At = 1;
	for (int32 i = 0; i < NumPresets; ++i) if (Order[i] == Preset) At = i;
	return Order[(At + (bBack ? NumPresets - 1 : 1)) % NumPresets];
}

const TCHAR* FSunsetCityGraphics::Name(int32 Preset)
{
	switch (Preset)
	{
	case Fast: return TEXT("Fast");
	case Cinematic: return TEXT("Cinematic");
	case PS5: return TEXT("PS5 (steady, 30 fps or more)");
	default: return TEXT("Ultra (ray traced)");
	}
}

// Every frame (Seconds: how long it took): with the PS5 graphics, detail comes off when the game stays under 30 a second, and goes back on when
// there is room again.
void FSunsetCityGraphics::Hold(float Seconds)
{
	FitLight(false);
	if (const APostProcessVolume* Look = LookVolume.Get()) FitSun(Look->GetWorld());
	if (NowPreset != PS5) return;
	const float CardSeconds = 0.001f * FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	const bool bFrames = Steady.Frame(Seconds), bCard = CardSteady.Frame(CardSeconds);
	if (!bFrames && !bCard) return;
	TrimTo(Steady.Trim, CardSteady.Trim);
	UE_LOG(LogTemp, Log, TEXT("Sunset City: %.0f frames a second, the graphics card takes %.0f ms, so the PS5 graphics are now %d (how far) and %d (how fine) of %d steps down."),
		1000.f / FMath::Max(1.f, Steady.Mean), CardSteady.Mean, Steady.Trim, CardSteady.Trim, SunsetSteady::MaxTrim);
}

// City Sample's own volume over the whole map that says how its camera takes the light (not this game's look over it), or none.
const APostProcessVolume* FSunsetCityGraphics::CityVolume(const UWorld* World)
{
	const APostProcessVolume* City = nullptr;
	if (World)
	{
		for (TActorIterator<APostProcessVolume> It(World); It; ++It)
		{
			const APostProcessVolume* V = *It;
			if (V != LookVolume.Get() && V->bEnabled && V->bUnbound && V->BlendWeight > 0.f && (V->Settings.bOverride_AutoExposureMinBrightness || V->Settings.bOverride_AutoExposureMaxBrightness || V->Settings.bOverride_AutoExposureBias)
				&& (!City || V->Priority >= City->Priority)) City = V;
		}
	}
	return City;
}

// How much brighter than its middle grey the street is drawn, in stops: as City Sample has it, and sc.Bright more.
float FSunsetCityGraphics::StreetBias(const UWorld* World)
{
	const APostProcessVolume* City = CityVolume(World);
	return (City && City->Settings.bOverride_AutoExposureBias ? City->Settings.AutoExposureBias : FPostProcessSettings().AutoExposureBias) + CVarScBright.GetValueOnGameThread();
}

// The brightest its camera takes the street to be (in EV100, or in luminance where the project counts in that): a stop more than City Sample's,
// whose own sun hardly reaches the ground.
float FSunsetCityGraphics::StreetMost(const UWorld* World)
{
	const APostProcessVolume* City = CityVolume(World);
	const IConsoleVariable* Ext = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"));
	const bool bEv = !Ext || Ext->GetInt() != 0;
	if (!City || !City->Settings.bOverride_AutoExposureMaxBrightness) return bEv ? 20.f : 8.f;
	const float Own = City->Settings.AutoExposureMaxBrightness;
	return CVarScSunHigh.GetValueOnGameThread() <= 0.f ? Own : bEv ? Own + 1.f : Own * 2.f;
}

void FSunsetCityGraphics::Apply(UWorld* World, int32 Preset)
{
	Preset = FMath::Clamp(Preset, 0, NumPresets - 1);
	const bool bPS5 = Preset == PS5, bRich = Preset == Ultra || Preset == Cinematic;
	NowPreset = Preset;
	// (Unreal's dynamic resolution, on the PS5 graphics only: the share of the screen drawn goes up and down with what the card has time for)
	Set(TEXT("r.DynamicRes.OperationMode"), bPS5 ? TEXT("2") : TEXT("0"));
	if (GEngine)
	{
		if (UGameUserSettings* S = GEngine->GetGameUserSettings())
		{
			S->SetOverallScalabilityLevel(Preset == Cinematic ? 4 : 3);
			if (bPS5)
			{
				// (what a console leaves at High, where Epic costs a good deal and is hardly seen)
				S->SetShadowQuality(2);
				S->SetVisualEffectQuality(2);
				S->SetPostProcessingQuality(2);
				S->SetFoliageQuality(2);
			}
			S->SetDynamicResolutionEnabled(bPS5);
			S->SetVSyncEnabled(bPS5);          // (no tearing)
			S->ApplyNonResolutionSettings();
		}
	}
	Set(TEXT("t.MaxFPS"), bPS5 ? TEXT("60") : TEXT("0"));
	Set(TEXT("sc.DoorView"), Preset == Fast ? TEXT("0") : TEXT("1"));
	Set(TEXT("sc.Fronts"), Preset == Fast ? TEXT("20") : TEXT("32"));
	// Parts of the city coming in as you drive: a few milliseconds of each frame at the most, or it catches (the engine's own limits are for a
	// slower game with more time to spare in each frame).
	Set(TEXT("s.AsyncLoadingTimeLimit"), bPS5 ? TEXT("3") : TEXT("5"));
	Set(TEXT("s.PriorityAsyncLoadingExtraTime"), bPS5 ? TEXT("6") : TEXT("15"));
	Set(TEXT("s.LevelStreamingActorsUpdateTimeLimit"), bPS5 ? TEXT("3") : TEXT("5"));
	// (City Sample's lighting needs ray tracing: the project has no mesh distance fields, so software Lumen has nothing to trace and the
	// screen fills with red warnings. Every preset keeps hardware ray tracing on; Fast lights from Lumen's cheaper surface cache.)
	const bool bRT = true;
	const bool bSmall = SmallCard();
	// Lighting: Lumen everywhere; with ray tracing on the card, hit lighting (reflections show real lit surfaces, not a rough copy).
	Set(TEXT("r.DynamicGlobalIlluminationMethod"), TEXT("1"));
	Set(TEXT("r.ReflectionMethod"), TEXT("1"));
	Set(TEXT("r.Lumen.HardwareRayTracing"), bRT ? TEXT("1") : TEXT("0"));
	Set(TEXT("r.RayTracing.Enable"), TEXT("1"));
	Set(TEXT("r.Lumen.HardwareRayTracing.LightingMode"), bRich && (!bSmall || Preset == Cinematic) ? TEXT("2") : TEXT("0"));          // (hit lighting costs too much on an 8 GB card, but on Cinematic)
	Set(TEXT("r.Lumen.Reflections.HardwareRayTracing.Translucent.Refraction.EnableForProject"), bRich ? TEXT("1") : TEXT("0"));
	Set(TEXT("r.Lumen.TranslucencyReflections.FrontLayer.Enable"), bRich && !bSmall ? TEXT("1") : TEXT("0"));          // (glass and windscreens reflect properly)
	Set(TEXT("r.Lumen.Reflections.MaxRoughnessToTrace"), bRich ? TEXT("0.6") : TEXT("0.4"));
	Set(TEXT("r.Lumen.Reflections.DownsampleFactor"), Preset == Cinematic ? TEXT("1") : TEXT("2"));
	Set(TEXT("r.Lumen.ScreenProbeGather.ScreenTraces"), TEXT("1"));
	// Shadows: virtual shadow maps (sharp, detailed shadows from the sun on every brick).
	Set(TEXT("r.Shadow.Virtual.Enable"), TEXT("1"));
	Set(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), bSmall ? (Preset == Cinematic ? TEXT("-1.25") : Preset == Fast ? TEXT("0") : TEXT("-1")) : Preset == Cinematic ? TEXT("-1.5") : TEXT("-1"));
	Set(TEXT("r.MegaLights.Enable"), Preset == Cinematic ? TEXT("1") : TEXT("0"));          // (the street's lamps; before Unreal 5.7)
	Set(TEXT("r.MegaLights.Allowed"), Preset == Fast ? TEXT("0") : TEXT("1"));               // (the rooms' lamps: Indoors)
	Set(TEXT("r.MegaLights.NumSamplesPerPixel"), Preset == Cinematic ? TEXT("16") : TEXT("4"));
	Set(TEXT("r.MegaLights.DownsampleMode"), Preset == Cinematic ? TEXT("0") : Preset == Ultra ? TEXT("1") : TEXT("2"));
	Set(TEXT("r.Shadow.Virtual.MaxPhysicalPages"), bSmall ? TEXT("2048") : TEXT("4096"));          // (the shadow maps' memory)
	if (bSmall)
	{
		// (not r.Nanite.Streaming.StreamingPoolSize: changing it while the game runs stops the engine with an assertion)
		Set(TEXT("r.Lumen.SurfaceCache.CardTexelDensityScale"), Preset == Fast ? TEXT("0.5") : TEXT("0.75"));
		Set(TEXT("r.SkinCache.SceneMemoryLimitInMB"), TEXT("96"));
	}
	// Detail: Nanite at full detail, further view distance.
	Set(TEXT("r.Nanite.MaxPixelsPerEdge"), Preset == Fast ? TEXT("2") : TEXT("1"));
	Set(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"), Preset == Cinematic && !bSmall ? TEXT("8") : TEXT("16"));
	Set(TEXT("r.ViewDistanceScale"), Preset == Fast ? TEXT("1") : bSmall ? TEXT("1.2") : TEXT("1.5"));
	Set(TEXT("foliage.LODDistanceScale"), Preset == Fast ? TEXT("1") : bSmall ? TEXT("1.5") : TEXT("2"));
	Set(TEXT("r.SkeletalMeshLODBias"), Preset == Fast || bSmall ? TEXT("0") : TEXT("-1"));
	// Texture memory: the engine's default pool is far too small for City Sample ("Texture streaming pool over budget, expect extremely poor
	// performance"): textures thrash in and out every frame, which stutters and smears. Give it a share of the card's own memory instead
	// (about half, a little more on Cinematic), never less than 2 GB or more than 16 GB; if the card's memory is not known, 5 GB.
	{
		// (on an 8 GB card a smaller share: Nanite, Lumen and the shadow maps need the rest)
		const int64 Vram = VramMB();
		const float Share = bSmall ? (Preset == Fast ? 0.28f : 0.32f) : Preset == Fast ? 0.45f : bPS5 ? 0.5f : Preset == Ultra ? 0.55f : 0.6f;
		const int64 PoolMB = Vram > 0 ? FMath::Clamp<int64>((int64)(Vram * Share), 2000, 16000) : 5000;
		Set(TEXT("r.Streaming.PoolSize"), *FString::Printf(TEXT("%lld"), PoolMB));
		Set(TEXT("r.Streaming.LimitPoolSizeToVRAM"), TEXT("1"));
		UE_LOG(LogTemp, Log, TEXT("Sunset City: graphics card memory %lld MB, texture pool %lld MB."), Vram, PoolMB);
	}
	// A PC with 16 GB of memory (City Sample wants 32): less of the city is kept loaded around the player (the rest is drawn as distant
	// simplified blocks, as it is anyway), and fine detail is not drawn as far, so the game does not run out of memory.
	if (LowMemory())
	{
		Set(TEXT("r.ViewDistanceScale"), Preset == Cinematic ? TEXT("1") : TEXT("0.8"));
		Set(TEXT("foliage.LODDistanceScale"), TEXT("1"));
		Set(TEXT("r.SkeletalMeshLODBias"), TEXT("1"));
		if (World && GEngine)
		{
			GEngine->Exec(World, TEXT("wp.Runtime.OverrideRuntimeSpatialHashLoadingRange -grid=0 -range=20000"));
		}
	}
	// Image: Temporal Super Resolution, which draws a share of the screen's pixels and brings the picture up to full size. Too small a share
	// and the whole game is soft (a fixed 58% drew a 1080p screen from 626 lines), so the share comes from the screen's height: enough for
	// about 860 lines on Fast, 1080 on Ultra and 1440 on Cinematic (810, 940 and 1080 on an 8 GB card), never under half, never over all. The PS5
	// graphics go up and down round 1080 (where the engine cannot do that, they stay at 1080).
	const int32 OutHeight = ScreenLines();
	const float WantLines = bPS5 ? 1080.f : bSmall ? (Preset == Fast ? 810.f : Preset == Ultra ? 940.f : 1080.f) : Preset == Fast ? 860.f : Preset == Ultra ? 1080.f : 1440.f;
	const int32 Percent = FMath::Clamp(FMath::RoundToInt(WantLines / float(OutHeight) * 100.f), 50, 100);
	if (bPS5)
	{
		// As a PS5 draws it: up to 1440 lines when the card has time to spare, down to about 720 when a street is busy (never under 42% of the
		// screen), so that each frame is drawn within 28 ms and a 30 a second has a little over.
		const int32 Least = FMath::Clamp(FMath::RoundToInt(720.f / float(OutHeight) * 100.f), 42, 67);
		const int32 Most = FMath::Clamp(FMath::RoundToInt((bSmall ? 1200.f : 1440.f) / float(OutHeight) * 100.f), Least + 10, 100);
		Set(TEXT("r.DynamicRes.FrameTimeBudget"), TEXT("28"));
		Set(TEXT("r.DynamicRes.MinScreenPercentage"), float(Least));
		Set(TEXT("r.DynamicRes.MaxScreenPercentage"), float(Most));
	}
	Set(TEXT("r.AntiAliasingMethod"), TEXT("4"));
	Set(TEXT("r.ScreenPercentage"), *FString::FromInt(Percent));
	Set(TEXT("r.TSR.History.ScreenPercentage"), Preset == Cinematic && !bSmall ? TEXT("200") : TEXT("100"));
	Set(TEXT("r.Tonemapper.Sharpen"), OutHeight > 1200 ? TEXT("0.45") : TEXT("0.3"));          // (a touch, to give back what TSR takes: more than this and every edge looks drawn)
	// No motion blur and no depth of field: both smear the picture (turning the camera blurred the whole street).
	Set(TEXT("r.MotionBlurQuality"), TEXT("0"));
	Set(TEXT("r.DepthOfFieldQuality"), TEXT("0"));
	FitLook();
	FitLight(true);
	if (bPS5) TrimTo(Steady.Trim, CardSteady.Trim);
	Steady.Forget();
	CardSteady.Forget();
	if (GConfig)
	{
		GConfig->SetInt(Section, TEXT("GraphicsPreset"), Preset, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City: graphics preset %s%s%s, drawn at %d%% of a %d-line screen."), Name(Preset), bSmall ? TEXT(", fitted to an 8 GB card") : TEXT(""),
		LowMemory() ? TEXT(", fitted to 16 GB of memory") : TEXT(""), Percent, OutHeight);
}

int32 FSunsetCityGraphics::Now() { return NowPreset < 0 ? Saved() : NowPreset; }

bool FSunsetCityGraphics::SoftLamps()
{
	static const IConsoleVariable* May = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MegaLights.Allowed"));
	return Now() != Fast && May && May->GetInt() != 0;
}

// (these come and go between engine versions: one that is not there is left as it is)
bool FSunsetCityGraphics::Grade(FPostProcessSettings& S, const TCHAR* Name, double Value)
{
	const UScriptStruct* T = FPostProcessSettings::StaticStruct();
	const FProperty* P = T->FindPropertyByName(FName(Name));
	const FBoolProperty* On = CastField<FBoolProperty>(T->FindPropertyByName(FName(*(FString(TEXT("bOverride_")) + Name))));
	if (!P || !On) { UE_LOG(LogTemp, Verbose, TEXT("Sunset City: this engine's camera has no %s."), Name); return false; }
	void* At = P->ContainerPtrToValuePtr<void>(&S);
	if (const FBoolProperty* B = CastField<FBoolProperty>(P)) B->SetPropertyValue(At, Value != 0.0);
	else if (const FEnumProperty* E = CastField<FEnumProperty>(P)) E->GetUnderlyingProperty()->SetIntPropertyValue(At, int64(Value));
	else if (const FNumericProperty* N = CastField<FNumericProperty>(P))
	{
		if (N->IsFloatingPoint()) N->SetFloatingPointPropertyValue(At, Value);
		else N->SetIntPropertyValue(At, int64(Value));
	}
	else return false;
	On->SetPropertyValue_InContainer(&S, true);
	return true;
}

// The camera's settings in a room (its exposure aside: SunsetRooms::RoomExposure). A room is small and the city over it is not drawn, so there is
// time for what a street cannot have: reflections of the room as it is really lit (Ultra's and Cinematic's in the street), glass that mirrors it,
// every lamp's own soft shadow, finer light in the corners and under things. Fast keeps to Lumen's plainer copy of the room.
void FSunsetCityGraphics::Indoors(FPostProcessSettings& S, float WhiteKelvin)
{
	const int32 P = Now();
	const bool bFast = P == Fast, bFilm = P == Cinematic, bUltra = P == Ultra;
	Grade(S, TEXT("bMegaLights"), SoftLamps() ? 1 : 0);
	Grade(S, TEXT("LumenRayLightingMode"), bFast ? 1 : 2);                                   // (1: Lumen's copy, 2: reflections lit as the room is)
	Grade(S, TEXT("LumenFrontLayerTranslucencyReflections"), bFast ? 0 : 1);
	Grade(S, TEXT("LumenMaxReflectionBounces"), bFilm ? 3 : bUltra ? 2 : 1);                 // (a mirror in a mirror)
	Grade(S, TEXT("LumenSkylightLeaking"), 0.0);
	Grade(S, TEXT("LumenFinalGatherQuality"), bFilm ? 4.0 : bUltra ? 2.5 : bFast ? 1.0 : 1.5);
	Grade(S, TEXT("LumenReflectionQuality"), bFilm ? 4.0 : bUltra ? 2.0 : bFast ? 0.75 : 1.0);
	Grade(S, TEXT("LumenSceneLightingQuality"), bFilm ? 4.0 : bUltra ? 2.0 : bFast ? 1.0 : 1.5);
	Grade(S, TEXT("LumenSceneDetail"), bFilm ? 4.0 : bUltra ? 3.0 : bFast ? 1.0 : 2.0);      // (how small a thing may be and still give its colour to what is by it)
	Grade(S, TEXT("LumenSurfaceCacheResolution"), bFast ? 0.75 : 1.0);
	Grade(S, TEXT("LumenSceneLightingUpdateSpeed"), 2.0);
	// The eye's own way with a lamp and a dark corner in one look: each held back a little, so that neither is lost.
	Grade(S, TEXT("LocalExposureHighlightContrastScale"), 0.72);
	Grade(S, TEXT("LocalExposureShadowContrastScale"), 0.82);
	Grade(S, TEXT("LocalExposureDetailStrength"), 1.0);
	// A lens, not a filter: a little glow round what is really bright, corners a touch darker, nothing that blurs.
	Grade(S, TEXT("BloomIntensity"), 0.3);
	Grade(S, TEXT("BloomThreshold"), -1.0);
	Grade(S, TEXT("VignetteIntensity"), 0.22);
	Grade(S, TEXT("SceneFringeIntensity"), 0.0);
	Grade(S, TEXT("FilmGrainIntensity"), bFilm ? 0.06 : 0.0);
	Grade(S, TEXT("MotionBlurAmount"), 0.0);
	Grade(S, TEXT("DepthOfFieldFocalDistance"), 0.0);
	S.bOverride_ColorSaturation = true;       S.ColorSaturation = FVector4(1.0, 1.0, 1.0, 0.98);
	S.bOverride_ColorContrast = true;         S.ColorContrast = FVector4(1.0, 1.0, 1.0, 1.04);
	S.bOverride_ColorGain = true;             S.ColorGain = FVector4(1.0, 1.0, 1.0, 1.0);
	S.bOverride_ColorGainHighlights = true;   S.ColorGainHighlights = FVector4(1.0, 1.0, 1.0, 1.0);
	S.bOverride_ColorGainShadows = true;      S.ColorGainShadows = FVector4(1.0, 1.0, 1.0, 1.0);
	WhiteBalance(S, WhiteKelvin);
}

// What the camera takes for white: between a room's lamps and the daylight in its windows, as whoever photographs it would set it (else lamps are
// orange and nothing white is white).
void FSunsetCityGraphics::WhiteBalance(FPostProcessSettings& S, float Kelvin)
{
	if (Kelvin < 1500.f) return;
	Grade(S, TEXT("TemperatureType"), 0);          // (0: as a camera's white balance)
	Grade(S, TEXT("WhiteTemp"), Kelvin);
	Grade(S, TEXT("WhiteTint"), 0.0);
}

void FSunsetCityGraphics::SpawnLook(UWorld* World)
{
	if (!World) return;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APostProcessVolume* V = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!V) return;
	V->bUnbound = true;
	V->Priority = SunsetCityLook::City;
	V->BlendWeight = 1.f;
	// (the world took it in as it was made, with no priority yet, under the city's own: in again, in its place over them)
	World->RemovePostProcessVolume(V);
	World->InsertPostProcessVolume(V);
	FPostProcessSettings& S = V->Settings;
	// A little bloom round bright lights, the least darker corners and a warm, rich grade. Nothing that softens the picture: no lens fringe
	// (it smears the edges of the screen), no film grain, no motion blur, and no depth of field (over whatever City Sample's own camera has).
	S.bOverride_BloomIntensity = true;        S.BloomIntensity = 0.6f;
	S.bOverride_VignetteIntensity = true;     S.VignetteIntensity = 0.16f;
	S.bOverride_SceneFringeIntensity = true;  S.SceneFringeIntensity = 0.f;
	S.bOverride_FilmGrainIntensity = true;    S.FilmGrainIntensity = 0.f;
	S.bOverride_ColorSaturation = true;       S.ColorSaturation = FVector4(1.06, 1.04, 1.0, 1.08);
	S.bOverride_ColorContrast = true;         S.ColorContrast = FVector4(1.0, 1.0, 1.0, 1.01);
	S.bOverride_ColorGain = true;             S.ColorGain = FVector4(1.03, 1.0, 0.96, 1.0);
	S.bOverride_MotionBlurAmount = true;      S.MotionBlurAmount = 0.f;
	S.bOverride_DepthOfFieldFocalDistance = true;  S.DepthOfFieldFocalDistance = 0.f;          // (0: depth of field off)
	LookVolume = V;
	FitLook();
	FitLight(true);
}
