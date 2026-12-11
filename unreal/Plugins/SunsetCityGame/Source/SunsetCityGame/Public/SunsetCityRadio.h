// The car radio: music made as it plays (oscillators, filters and noise, worked out sample by sample on the audio thread), so it is never the
// same twice and nothing has to be downloaded. The same three stations as the web version:
//   SUNSET FM    synthwave: a minor progression on a wide saw pad, a pulsing bass, an arpeggio, a gated snare, 100 beats a minute
//   LOW TIDE     lo-fi: soft seventh chords on an electric piano, a lazy swung beat, vinyl crackle, 78 a minute
//   NIGHT SHIFT  deep house: four on the floor, open hats on the off-beat, stabbed chords and a sub bass, 120 a minute
// Each bar the chord comes from the station's progression; the melody walks the scale, and parts drop in and out every few bars. It plays in a
// car and fades out on foot. N (changeable in SETTINGS) goes to the next station; the choice is kept.
#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include <atomic>
#include "SunsetCityRadio.generated.h"

UCLASS()
class SUNSETCITYGAME_API USunsetCityRadio : public USynthComponent
{
	GENERATED_BODY()

public:
	USunsetCityRadio(const FObjectInitializer& ObjectInitializer);

	static int32 NumStations();
	static FString StationName(int32 InStation);          // ("RADIO OFF" for -1)
	void Tune(int32 InStation) { WantStation.store(InStation); }
	void SetLoudness(float L) { WantLoud.store(L); }    // 0 (silent) to 1

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	std::atomic<int32> WantStation{ -1 };
	std::atomic<float> WantLoud{ 0.f };

	// (everything below is only touched on the audio thread)
	struct FVoice
	{
		bool bOn = false;
		uint8 Wave = 0;                 // 0 saw, 1 square, 2 sine, 3 triangle, 4 noise
		uint8 Out = 0;                  // the filter's output: 0 low, 1 band, 2 high
		int32 Delay = 0;                // samples before it starts (swing, crackle)
		float Freq = 440.f, FreqK = 1.f, FreqEnd = 440.f;          // pitch, sliding by FreqK each sample towards FreqEnd (the kick)
		float Phase = 0.f;
		float Cut = 2000.f, CutK = 1.f, CutEnd = 2000.f, Damp = 1.f;          // the filter: cutoff (Hz) sliding towards CutEnd, damping (1/Q)
		float Fc = 0.5f;                // (the filter's coefficient for Cut)
		float Lo = 0.f, Band = 0.f;
		float Amp = 0.f, Peak = 0.f, AttackStep = 0.f, Hold = 0.f, ReleaseK = 0.f;
		uint8 Stage = 0;                // 0 attack, 1 hold, 2 release
		float Vib = 0.f, VibPhase = 0.f;
	};
	static constexpr int32 NumVoices = 56;
	FVoice Voices[NumVoices];
	float Rate = 48000.f;
	int32 Station = -1;
	float Loud = 0.f, ToneLp = 0.f;
	int32 Step = 0, Bar = 0, Mel = 0;
	double UntilStep = 0.0;
	bool bLead = false, bArp = true, bDrums = true, bPad = true, bBass = true;
	uint32 Seed = 0x2545F491u;

	float Rnd();
	FVoice& Take();
	FVoice& Voice(uint8 Wave, float F, float Dur, float Vol, float Cut, float Damp, float Attack, float Release, int32 Delay);
	void Hit(float Dur, float Vol, uint8 Out, float F, float Damp, int32 Delay);
	void Kick(float Vol, float F0, int32 Delay);
	void PlayStep(int32 S, float Len, int32 Delay);
	void NewBar();
};
