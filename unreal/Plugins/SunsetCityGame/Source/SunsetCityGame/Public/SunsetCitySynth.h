// Sounds made by code rather than recordings: a police siren (wail and yelp, from a car, heard in 3D) and gunshots.
#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include <atomic>
#include "SunsetCitySynth.generated.h"

UCLASS()
class SUNSETCITYGAME_API USunsetCitySynth : public USynthComponent
{
	GENERATED_BODY()

public:
	USunsetCitySynth(const FObjectInitializer& ObjectInitializer);

	// Before RegisterComponent: a siren (or only gunshots), heard from where it is (or the same everywhere, for the player's own gun).
	void Setup(bool bIsSiren, bool b3D, float HeardUpTo);
	void SetSiren(bool bOn) { SirenOn.store(bOn); }
	void Bang(float Loudness = 1.f) { PendingBang.store(Loudness); }
	// A door: 0 its latch and hinges as it opens, 1 shutting, 2 the click of a safe's dial. And a pane of glass going.
	void DoorSound(int32 Which) { PendingDoor.store(Which + 1); }
	void Smash() { PendingSmash.store(true); }
	// The air of a place, going on until it is changed: 1 waves on a beach, 2 wind over the desert (0 to 1 loud).
	void SetAir(int32 Kind, float Loud) { AirKind.store(Kind); AirLoud.store(Loud); }

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	bool bSiren = false;
	std::atomic<bool> SirenOn{ false };
	std::atomic<float> PendingBang{ 0.f };
	std::atomic<int32> PendingDoor{ 0 };
	std::atomic<bool> PendingSmash{ false };
	std::atomic<int32> AirKind{ 0 };
	std::atomic<float> AirLoud{ 0.f };
	// (only touched on the audio thread)
	float Rate = 48000.f, T = 0.f, Phase = 0.f, Level = 0.f;
	float Crack = 0.f, Tail = 0.f, Thump = 0.f, ThumpPhase = 0.f, Lp1 = 0.f, Lp2 = 0.f;
	float CrackK = 0.f, TailK = 0.f, ThumpK = 0.f;
	uint32 Seed = 0x9E3779B9u;
	int32 DoorKind = 0;          // (the door sound under way: 1 opening, 2 shutting, 3 the dial)
	float DoorT = 0.f, DoorPhaseA = 0.f, DoorLp = 0.f, GlassT = -1.f;
	float GlassPhase[7] = {};
	float AirNow = 0.f, AirA = 0.f, AirB = 0.35f, AirHiss = 0.f, AirRumble = 0.f;
};
