#include "SunsetCityStudio.h"

#include "Camera/CameraComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"

namespace SunsetStudioSteps
{
	// (the backdrop's brightness, as shares of the grey)
	static const float Levels[] = { 0.f, 0.02f, 0.05f, 0.1f, 0.2f, 0.35f, 0.5f, 0.75f, 1.f, 1.5f, 2.2f, 3.4f };
	static const int32 NumLevels = int32(UE_ARRAY_COUNT(Levels));
	static const float Still = 0.0001f;          // (the least the engine takes: a second of the world lasts hours)
}

void FSunsetStudio::Shade(float Nits)
{
	if (UMaterialInstanceDynamic* P = Paint.Get()) P->SetVectorParameterValue(TEXT("Color"), FLinearColor(Nits, Nits, Nits, 1.f));
}

void FSunsetStudio::Backdrop(AActor* Owner, UMaterialInterface* Plain, const FVector& Who, const FVector& Eye, float Behind, float Nits)
{
	UStaticMeshComponent* B = Back.Get();
	if (!B && Owner)
	{
		B = NewObject<UStaticMeshComponent>(Owner);
		B->SetMobility(EComponentMobility::Movable);
		B->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		B->SetCastShadow(false);
		B->bAffectDynamicIndirectLighting = false;
		B->bAffectDistanceFieldLighting = false;
		B->bVisibleInRayTracing = false;
		B->bVisibleInReflectionCaptures = false;
		B->bVisibleInRealTimeSkyCaptures = false;
		B->SetUsingAbsoluteLocation(true);
		B->SetUsingAbsoluteRotation(true);
		B->SetUsingAbsoluteScale(true);
		UMaterialInstanceDynamic* P = Plain ? UMaterialInstanceDynamic::Create(Plain, B) : nullptr;
		if (P) B->SetMaterial(0, P);
		Paint = P;
		B->RegisterComponent();
		Back = B;
	}
	if (!B) return;
	const FVector Way = (Who - Eye).GetSafeNormal();
	B->SetWorldLocationAndRotation(Who + Way * Behind, FRotationMatrix::MakeFromZ(-Way).Rotator());
	B->SetWorldScale3D(FVector(60.f, 60.f, 1.f));          // (60 m each way)
	B->SetVisibility(true);
	Shade(Nits);
}

void FSunsetStudio::Lamp(AActor* Owner, const FVector& Who, const FVector& Eye, const FVector& Where, float Candela, float Kelvin, float Size)
{
	if (!Owner) return;
	const FVector Away = (Who - Eye).GetSafeNormal2D(), Right = FVector::CrossProduct(FVector::UpVector, Away);
	const FVector At = Who + Away * Where.X + Right * Where.Y + FVector(0, 0, Where.Z);
	URectLightComponent* L = NewObject<URectLightComponent>(Owner);
	L->SetMobility(EComponentMobility::Movable);
	L->SetUsingAbsoluteLocation(true);
	L->SetUsingAbsoluteRotation(true);
	L->SetSourceWidth(Size);
	L->SetSourceHeight(Size);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Candela);
	L->SetAttenuationRadius(1200.f);
	L->SetUseTemperature(true);
	L->SetTemperature(Kelvin);
	L->SetCastShadows(true);
	L->RegisterComponent();
	L->SetWorldLocationAndRotation(At, (Who - At).Rotation());
	Lamps.Add(L);
}

void FSunsetStudio::Clear()
{
	for (const TWeakObjectPtr<URectLightComponent>& L : Lamps) if (URectLightComponent* X = L.Get()) X->DestroyComponent();
	Lamps.Reset();
	if (UStaticMeshComponent* B = Back.Get()) B->SetVisibility(false);
}

void FSunsetStudio::Begin(UCameraComponent* Camera, const FString& Name, int32 Many, float Fps, float Ev, float Grey, int32 Settle)
{
	if (!Camera || !Back.IsValid()) return;
	Eyepiece = Camera;
	// (the same brightness whatever is behind them, and nothing that spreads from there over them)
	FPostProcessSettings& S = Camera->PostProcessSettings;
	S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias = true;
	S.AutoExposureMinBrightness = S.AutoExposureMaxBrightness = Ev;
	S.AutoExposureBias = 0.f;
	S.bOverride_BloomIntensity = S.bOverride_LensFlareIntensity = S.bOverride_VignetteIntensity = S.bOverride_MotionBlurAmount = S.bOverride_FilmGrainIntensity = true;
	S.BloomIntensity = S.LensFlareIntensity = S.VignetteIntensity = S.MotionBlurAmount = S.FilmGrainIntensity = 0.f;
	S.bOverride_LocalExposureHighlightContrastScale = S.bOverride_LocalExposureShadowContrastScale = true;
	S.LocalExposureHighlightContrastScale = S.LocalExposureShadowContrastScale = 1.f;
	Camera->PostProcessBlendWeight = 1.f;
	Called = Name;
	Of = FMath::Max(1, Many);
	Step = 1.f / FMath::Max(1.f, Fps);
	White = 1.2f * FMath::Pow(2.f, Ev) * Grey;
	Wait = FMath::Clamp(Settle, 2, 200);
	Half = Frame = 0;
}

bool FSunsetStudio::Tick(UWorld* World, bool bTaken, FString& Take)
{
	using namespace SunsetStudioSteps;
	if (!World || Half < 0) return false;
	if (Frame > Wait)
	{
		if (!bTaken && Frame < Wait + 200) { ++Frame; return false; }
		++Half;
		Frame = 0;
	}
	const int32 At = Half - NumLevels;
	if (At >= 2 * Of) { End(World); return false; }
	if (Frame <= 1)
	{
		// (one frame that is a step of the world, then it stands still)
		const bool bOn = Frame == 0 && At > 0 && At % 2 == 0;
		FApp::SetUseFixedTimeStep(true);
		FApp::SetFixedDeltaTime(bOn ? Step : 0.001);
		UGameplayStatics::SetGlobalTimeDilation(World, bOn ? 1.f : Still);
		if (Frame == 0) Shade(At < 0 ? Levels[Half] * White : At % 2 ? White : 0.f);
	}
	if (++Frame <= Wait) return false;
	Take = At < 0 ? FString::Printf(TEXT("%s_s_%02d"), *Called, Half) : FString::Printf(TEXT("%s_%03d_%s"), *Called, At / 2, At % 2 ? TEXT("g") : TEXT("b"));
	return true;
}

void FSunsetStudio::End(UWorld* World)
{
	Half = -1;
	FApp::SetUseFixedTimeStep(false);
	UGameplayStatics::SetGlobalTimeDilation(World, 1.f);
	if (UCameraComponent* C = Eyepiece.Get()) C->PostProcessSettings = FPostProcessSettings();
}
