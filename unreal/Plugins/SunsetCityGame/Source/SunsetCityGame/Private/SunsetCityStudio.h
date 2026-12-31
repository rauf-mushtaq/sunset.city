// A photographer's studio for the photo tour (SunsetCityTour.cpp; never on while playing): lamps, a plain backdrop, and somebody photographed in front
// of black and again in front of grey while the world stands still, so that they can be cut out to the last hair and put in another picture: the title,
// a poster, a phone's contact.
#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class APlayerController;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class URectLightComponent;
class UStaticMeshComponent;
class UWorld;

struct FSunsetStudio
{
	// Behind Who as seen from Eye, so far off; so many nits bright. Seen by the camera only: it lights nobody and takes no light from anybody.
	void Backdrop(AActor* Owner, UMaterialInterface* Plain, const FVector& Who, const FVector& Eye, float Behind, float Nits);
	// A soft lamp shining at Who. Where: away from the camera, to its right, up, from Who.
	void Lamp(AActor* Owner, const FVector& Who, const FVector& Eye, const FVector& Where, float Candela, float Kelvin, float Size);
	void Clear();

	// So many moments of them, 1/Fps apart, twice each: <Name>_<n>_b (black) and <Name>_<n>_g (grey). Before those the backdrop alone gets brighter step
	// by step (<Name>_s_<n>): what the camera makes of each brightness, to be undone afterwards. Grey: how bright, as a share of what comes out white.
	void Begin(UCameraComponent* Camera, const FString& Name, int32 Many, float Fps, float Ev, float Grey, int32 Settle);
	bool IsBusy() const { return Half >= 0; }
	// Every frame while busy. True: take a picture now, called Take. (bTaken: the last one has been.)
	bool Tick(UWorld* World, bool bTaken, FString& Take);

private:
	void Shade(float Nits);
	void End(UWorld* World);

	TWeakObjectPtr<UStaticMeshComponent> Back;
	TWeakObjectPtr<UMaterialInstanceDynamic> Paint;
	TArray<TWeakObjectPtr<URectLightComponent>> Lamps;
	TWeakObjectPtr<UCameraComponent> Eyepiece;
	FString Called;
	int32 Half = -1, Of = 0, Frame = 0, Wait = 20;
	float Step = 1.f / 24.f, White = 60.f;
};
