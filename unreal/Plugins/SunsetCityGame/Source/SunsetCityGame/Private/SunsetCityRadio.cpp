#include "SunsetCityRadio.h"

namespace SunsetRadio
{
	enum { Sunset = 0, LowTide = 1, NightShift = 2 };
	struct FStation
	{
		const TCHAR* Name;
		float Bpm;
		int32 Root;
		int32 Scale[7];
		int32 Prog[4][4];
		int32 Notes;          // in each chord
		float Swing;          // (how late the off sixteenths are, as a share of a sixteenth)
	};
	static const FStation Stations[3] = {
		{ TEXT("SUNSET FM"), 100.f, 45, { 0, 2, 3, 5, 7, 8, 10 }, { { 0, 3, 7, 0 }, { 8, 12, 15, 0 }, { 3, 7, 10, 0 }, { 10, 14, 17, 0 } }, 3, 0.f },
		{ TEXT("LOW TIDE"), 78.f, 50, { 0, 2, 3, 5, 7, 9, 10 }, { { 0, 3, 7, 10 }, { 5, 9, 12, 15 }, { 10, 14, 17, 21 }, { 3, 7, 10, 14 } }, 4, 0.16f },
		{ TEXT("NIGHT SHIFT"), 120.f, 41, { 0, 2, 3, 5, 7, 8, 10 }, { { 0, 3, 7, 10 }, { 0, 3, 7, 10 }, { 8, 12, 15, 19 }, { 7, 10, 14, 17 } }, 4, 0.f },
	};
	static float Mtof(float Note) { return 440.f * FMath::Pow(2.f, (Note - 69.f) / 12.f); }
}
using namespace SunsetRadio;

USunsetCityRadio::USunsetCityRadio(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bAutoActivate = false;
	bAllowSpatialization = false;          // (heard the same everywhere: it is in the car with you)
}

int32 USunsetCityRadio::NumStations() { return 3; }

FString USunsetCityRadio::StationName(int32 InStation)
{
	return (InStation >= 0 && InStation < 3) ? FString(Stations[InStation].Name) : FString(TEXT("RADIO OFF"));
}

bool USunsetCityRadio::Init(int32& SampleRate)
{
	NumChannels = 1;
	Rate = SampleRate > 0 ? float(SampleRate) : 48000.f;
	return true;
}

float USunsetCityRadio::Rnd()
{
	Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5;
	return float(Seed & 0xFFFFFF) / 16777216.f;
}

USunsetCityRadio::FVoice& USunsetCityRadio::Take()
{
	int32 Quietest = 0;
	for (int32 i = 0; i < NumVoices; ++i)
	{
		if (!Voices[i].bOn) return Voices[i];
		if (Voices[i].Amp < Voices[Quietest].Amp) Quietest = i;
	}
	return Voices[Quietest];          // (all busy: the quietest one gives way)
}

// A note: Wave at F Hz, Dur seconds long (its release starts at Dur - Release), up to Vol, through a low-pass filter at Cut Hz.
USunsetCityRadio::FVoice& USunsetCityRadio::Voice(uint8 Wave, float F, float Dur, float Vol, float Cut, float Damp, float Attack, float Release, int32 Delay)
{
	FVoice& V = Take();
	V = FVoice();
	V.bOn = true;
	V.Wave = Wave;
	V.Delay = Delay;
	V.Freq = V.FreqEnd = F;
	V.Cut = V.CutEnd = Cut;
	V.Fc = 2.f * FMath::Sin(PI * FMath::Min(Cut, Rate / 7.f) / Rate);
	V.Damp = Damp;
	V.Peak = Vol;
	const float AttackSamples = FMath::Max(1.f, Attack * Rate);
	V.AttackStep = Vol / AttackSamples;
	V.Hold = FMath::Max(0.f, (FMath::Max(Attack, Dur - Release) - Attack) * Rate);
	V.ReleaseK = FMath::Exp(-3.f / FMath::Max(1.f, Release * Rate));
	V.Stage = 0;
	V.Phase = Rnd();
	return V;
}

// A drum hit or a crackle: noise through the filter (Out 1 band-pass, 2 high-pass), Vol at once, down to almost nothing after Dur seconds.
void USunsetCityRadio::Hit(float Dur, float Vol, uint8 Out, float F, float Damp, int32 Delay)
{
	FVoice& V = Voice(4, 0.f, Dur, Vol, F, Damp, 0.f, Dur, Delay);
	V.Out = Out;
	V.Amp = Vol;
	V.Stage = 2;
	V.ReleaseK = FMath::Pow(0.0008f / FMath::Max(0.001f, Vol), 1.f / FMath::Max(1.f, Dur * Rate));
}

void USunsetCityRadio::Kick(float Vol, float F0, int32 Delay)
{
	FVoice& V = Voice(2, F0, 0.35f, Vol, 6000.f, 1.4f, 0.f, 0.35f, Delay);
	V.FreqEnd = 42.f;
	V.FreqK = FMath::Pow(42.f / F0, 1.f / (0.12f * Rate));
	V.Amp = Vol;
	V.Stage = 2;
	V.ReleaseK = FMath::Pow(0.001f / Vol, 1.f / (0.35f * Rate));
}

void USunsetCityRadio::NewBar()
{
	++Bar;
	// every four bars the arrangement changes a little: the lead comes in or drops out, the drums take a bar off, the arpeggio rests
	if (Bar % 4 == 0)
	{
		bLead = Rnd() < 0.55f;
		bArp = Rnd() < 0.75f;
		bDrums = Bar % 32 != 28 || Rnd() < 0.2f;
		bPad = Rnd() < 0.9f;
		if (Rnd() < 0.3f) Mel = 0;
	}
}

void USunsetCityRadio::PlayStep(int32 S, float Len, int32 Delay)
{
	const FStation& St = Stations[Station];
	const int32* Chord = St.Prog[(Step / 16) % 4];
	const int32 Cn = St.Notes;
	const float Root = float(St.Root);
	const int32 Sixteenth = int32(Len * Rate);

	if (bDrums)
	{
		if (Station == Sunset)
		{
			if (S == 0 || S == 8 || (S == 10 && (Bar % 2))) Kick(0.5f, 140.f, Delay);
			if (S == 4 || S == 12) { Hit(0.25f, 0.3f, 1, 1800.f, 1.25f, Delay); Hit(0.08f, 0.15f, 2, 5000.f, 1.4f, Delay); }      // a big gated snare
			if (S % 2 == 0) Hit(0.04f, 0.05f, 2, 8000.f, 1.4f, Delay);
		}
		else if (Station == LowTide)
		{
			if (S == 0 || S == 7 || S == 10) Kick(0.35f, 110.f, Delay);
			if (S == 4 || S == 12) Hit(0.16f, 0.16f, 1, 1400.f, 0.7f, Delay);
			if (S % 2 == 0) Hit(0.03f, 0.035f + (S % 4 ? 0.f : 0.015f), 2, 7000.f, 1.4f, Delay);
		}
		else
		{
			if (S % 4 == 0) Kick(0.55f, 150.f, Delay);
			if (S == 4 || S == 12) Hit(0.12f, 0.12f, 1, 2200.f, 1.f, Delay);           // a clap
			if (S % 4 == 2) Hit(0.12f, 0.07f, 2, 7500.f, 1.4f, Delay);                 // the open hat on the off-beat
			else if (S % 2 == 1) Hit(0.03f, 0.03f, 2, 9000.f, 1.4f, Delay);
		}
	}
	if (Station == LowTide && S % 4 == 0)          // vinyl crackle
	{
		for (int32 i = 0; i < 3; ++i) if (Rnd() < 0.7f) Hit(0.01f, 0.02f + Rnd() * 0.03f, 2, 3000.f, 1.4f, Delay + int32(Rnd() * float(Sixteenth * 4)));
	}

	// chords: a long pad (synthwave), a soft electric piano (lo-fi), short stabs (house)
	if (bPad)
	{
		for (int32 c = 0; c < Cn; ++c)
		{
			const float F = Mtof(Root + 12.f + float(Chord[c]));
			if (Station == Sunset && S == 0)
			{
				for (const float Cents : { -9.f, 9.f })
				{
					FVoice& V = Voice(0, F * FMath::Pow(2.f, Cents / 1200.f), Len * 16.f * 0.98f, 0.045f, 500.f, 1.25f, 0.6f, 0.6f, Delay);
					V.CutEnd = 1300.f;
					V.CutK = FMath::Pow(1300.f / 500.f, 1.f / (Len * 8.f * Rate));
				}
			}
			if (Station == LowTide && (S == 0 || S == 10))
			{
				const float Dur = Len * (S == 0 ? 10.f : 6.f);
				Voice(2, F, Dur, 0.05f, 2400.f, 2.f, 0.005f, 0.4f, Delay);
				Voice(3, F * 2.f, Dur * 0.4f, 0.0125f, 3000.f, 2.f, 0.003f, 0.2f, Delay);
			}
			if (Station == NightShift && (S == 2 || S == 7 || S == 10))
			{
				const float Hz = Mtof(Root + 24.f + float(Chord[c]));
				FVoice& V = Voice(0, Hz, Len * 1.4f, 0.04f, 2600.f, 0.33f, 0.003f, 0.06f, Delay);
				V.CutEnd = 500.f;
				V.CutK = FMath::Pow(500.f / 2600.f, 1.f / (Len * 1.4f * Rate));
			}
		}
	}

	// bass
	if (bBass)
	{
		const float B = Mtof(Root - 12.f + float(Chord[0]));
		if (Station == Sunset && S % 2 == 0)
		{
			FVoice& V = Voice(0, B * (S % 8 == 6 ? 2.f : 1.f), Len * 1.6f, 0.16f, 900.f, 0.25f, 0.005f, 0.06f, Delay);
			V.CutEnd = 220.f;
			V.CutK = FMath::Pow(220.f / 900.f, 1.f / (Len * 1.6f * Rate));
		}
		if (Station == LowTide && (S == 0 || S == 7 || S == 10)) Voice(2, B, Len * 3.f, 0.2f, 800.f, 0.25f, 0.005f, 0.06f, Delay);
		if (Station == NightShift && S % 4 == 2) Voice(2, B, Len * 1.8f, 0.2f, 800.f, 0.25f, 0.005f, 0.06f, Delay);
	}

	// an arpeggio (synthwave and house): up and down the chord, an octave above
	if (bArp && Station != LowTide && S % (Station == Sunset ? 1 : 2) == 0)
	{
		static const int32 Seq[8] = { 0, 1, 2, 1, 2, 3, 2, 1 };
		const int32 N = Chord[Seq[S % 8] % Cn];
		const float F = Mtof(Root + 24.f + float(N) + (S >= 8 && Station == Sunset ? 12.f : 0.f));
		FVoice& V = Voice(1, F, Len * 0.9f, Station == Sunset ? 0.035f : 0.03f, 3200.f, 0.5f, 0.002f, 0.05f, Delay);
		V.CutEnd = 600.f;
		V.CutK = FMath::Pow(600.f / 3200.f, 1.f / (Len * 0.9f * Rate));
	}

	// the lead: a walk over the scale, in and out of the chord, on some of the eighths
	if (bLead && S % 2 == 0 && Rnd() < (Station == LowTide ? 0.35f : 0.5f))
	{
		static const int32 Walk[7] = { -2, -1, -1, 0, 1, 1, 2 };
		Mel = FMath::Clamp(Mel + Walk[FMath::Min(6, int32(Rnd() * 7.f))], -3, 9);
		const int32 Deg = ((Mel % 7) + 7) % 7, Oct = FMath::FloorToInt(float(Mel) / 7.f);
		const float F = Mtof(Root + 24.f + float(St.Scale[Deg] + 12 * Oct));
		const float Dur = Len * (Rnd() < 0.3f ? 4.f : 2.f);
		FVoice& V = Voice(Station == LowTide ? 3 : 0, F, Dur, Station == LowTide ? 0.045f : 0.05f, Station == LowTide ? 1800.f : 2600.f, 1.f, 0.02f, 0.15f, Delay);
		if (Dur > 0.4f) V.Vib = 9.f;          // (a slow vibrato on the longer notes)
	}
}

int32 USunsetCityRadio::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	const int32 Want = WantStation.load();
	if (Want != Station)
	{
		Station = (Want >= 0 && Want < 3) ? Want : -1;
		Step = 0; Bar = 0; Mel = 0;
		bLead = false; bArp = true; bDrums = true; bPad = true; bBass = true;
		UntilStep = 0.08 * double(Rate);
		for (FVoice& V : Voices) { V.Stage = 2; V.ReleaseK = 0.995f; }          // (the last station's notes stop quickly)
	}
	const float Target = Station >= 0 ? FMath::Clamp(WantLoud.load(), 0.f, 1.f) : 0.f;
	if (Target <= 0.f && Loud < 1e-3f)
	{
		Loud = 0.f;
		for (FVoice& V : Voices) V.bOn = false;
		UntilStep = 0.08 * double(Rate);          // (starts again at a bar when it is turned up)
		Step = (Step / 16) * 16;
		FMemory::Memzero(OutAudio, sizeof(float) * NumSamples);
		return NumSamples;
	}
	const float Up = 1.f - FMath::Exp(-1.f / (0.6f * Rate)), Down = 1.f - FMath::Exp(-1.f / (0.35f * Rate));
	const float TwoPi = 2.f * PI, Nyquist7 = Rate / 7.f;
	// (a gentle top end: it sits behind the engine rather than on top of it)
	const float ToneK = 1.f - FMath::Exp(-TwoPi * 6500.f / Rate);
	for (int32 n = 0; n < NumSamples; ++n)
	{
		if (Station >= 0)
		{
			UntilStep -= 1.0;
			if (UntilStep <= 0.0)
			{
				const FStation& St = Stations[Station];
				const float Len = 60.f / St.Bpm / 4.f;
				const int32 S = Step % 16;
				PlayStep(S, Len, (S % 2 == 1) ? int32(St.Swing * Len * Rate) : 0);
				++Step;
				if (Step % 16 == 0) NewBar();
				UntilStep += double(Len) * double(Rate);
			}
		}
		float Mix = 0.f;
		for (FVoice& V : Voices)
		{
			if (!V.bOn) continue;
			if (V.Delay > 0) { --V.Delay; continue; }
			// the envelope
			if (V.Stage == 0) { V.Amp += V.AttackStep; if (V.Amp >= V.Peak) { V.Amp = V.Peak; V.Stage = 1; } }
			else if (V.Stage == 1) { V.Hold -= 1.f; if (V.Hold <= 0.f) V.Stage = 2; }
			else { V.Amp *= V.ReleaseK; if (V.Amp < 1e-4f) { V.bOn = false; continue; } }
			// the oscillator
			float F = V.Freq;
			if (V.FreqK != 1.f) { V.Freq = V.FreqK < 1.f ? FMath::Max(V.FreqEnd, V.Freq * V.FreqK) : FMath::Min(V.FreqEnd, V.Freq * V.FreqK); }
			if (V.Vib > 0.f) { V.VibPhase += 5.2f / Rate; F *= 1.f + V.Vib * 0.000578f * FMath::Sin(TwoPi * V.VibPhase); }
			V.Phase += F / Rate;
			V.Phase -= FMath::FloorToFloat(V.Phase);
			float X;
			switch (V.Wave)
			{
			case 0: X = 2.f * V.Phase - 1.f; break;
			case 1: X = V.Phase < 0.5f ? 1.f : -1.f; break;
			case 2: X = FMath::Sin(TwoPi * V.Phase); break;
			case 3: X = 4.f * FMath::Abs(V.Phase - 0.5f) - 1.f; break;
			default: X = Rnd() * 2.f - 1.f; break;
			}
			// the filter (a state-variable one: low, band and high from the same two sums)
			if (V.CutK != 1.f && V.Cut != V.CutEnd)
			{
				V.Cut = V.CutK < 1.f ? FMath::Max(V.CutEnd, V.Cut * V.CutK) : FMath::Min(V.CutEnd, V.Cut * V.CutK);
				V.Fc = 2.f * FMath::Sin(PI * FMath::Min(V.Cut, Nyquist7) / Rate);
			}
			V.Lo += V.Fc * V.Band;
			const float Hi = X - V.Lo - V.Damp * V.Band;
			V.Band += V.Fc * Hi;
			const float Y = V.Out == 0 ? V.Lo : V.Out == 1 ? V.Band : Hi;
			Mix += Y * V.Amp;
		}
		Loud += (Target - Loud) * (Target > Loud ? Up : Down);
		ToneLp += (Mix * 0.9f - ToneLp) * ToneK;
		const float Outp = FMath::Clamp(ToneLp * 0.9f * Loud, -3.f, 3.f);
		OutAudio[n] = Outp * (27.f + Outp * Outp) / (27.f + 9.f * Outp * Outp);          // (soft clipping: loud peaks are rounded off, never past full scale)
	}
	return NumSamples;
}
