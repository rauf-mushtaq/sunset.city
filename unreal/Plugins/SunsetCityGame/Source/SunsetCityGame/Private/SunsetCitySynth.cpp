#include "SunsetCitySynth.h"

USunsetCitySynth::USunsetCitySynth(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bAutoActivate = false;
}

void USunsetCitySynth::Setup(bool bIsSiren, bool b3D, float HeardUpTo)
{
	bSiren = bIsSiren;
	bAllowSpatialization = b3D;
	bOverrideAttenuation = b3D;
	if (b3D)
	{
		AttenuationOverrides.bAttenuate = true;
		AttenuationOverrides.bSpatialize = true;
		AttenuationOverrides.AttenuationShapeExtents = FVector(300.f, 0.f, 0.f);
		AttenuationOverrides.FalloffDistance = HeardUpTo;
	}
}

bool USunsetCitySynth::Init(int32& SampleRate)
{
	NumChannels = 1;
	Rate = SampleRate > 0 ? float(SampleRate) : 48000.f;
	CrackK = FMath::Exp(-1.f / (0.03f * Rate));     // the crack: 30 ms
	TailK = FMath::Exp(-1.f / (0.32f * Rate));      // the echo off the buildings: a third of a second
	ThumpK = FMath::Exp(-1.f / (0.07f * Rate));     // the low thump
	return true;
}

int32 USunsetCitySynth::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	const float B = PendingBang.exchange(0.f);
	if (B > 0.f) { Crack = B; Tail = 0.45f * B; Thump = B; ThumpPhase = 0.f; }
	if (const int32 Which = PendingDoor.exchange(0)) { DoorKind = Which; DoorT = 0.f; DoorPhaseA = 0.f; DoorLp = 0.f; }
	if (PendingSmash.exchange(false)) GlassT = 0.f;
	const float Want = (bSiren && SirenOn.load()) ? 1.f : 0.f;
	const int32 Air = AirKind.load();
	const float AirWant = Air != 0 ? AirLoud.load() : 0.f;
	const float Dt = 1.f / Rate;
	for (int32 i = 0; i < NumSamples; ++i)
	{
		float S = 0.f;
		if (bSiren)
		{
			Level += (Want - Level) * 0.0004f;
			if (Level > 1e-4f)
			{
				T += Dt;
				// 8.8 s of wail (a slow rise and fall), then 4.4 s of yelp (fast rising sweeps), over and over
				const float C = FMath::Fmod(T, 13.2f);
				float F;
				if (C < 8.8f) { const float U = FMath::Fmod(C, 4.4f) / 4.4f; F = 620.f + 760.f * (0.5f - 0.5f * FMath::Cos(2.f * PI * U)); }
				else { const float U = FMath::Fmod(C - 8.8f, 0.3f) / 0.3f; F = 640.f + 740.f * FMath::Sqrt(U); }
				Phase += F * Dt;
				if (Phase > 1.f) Phase -= 1.f;
				const float W = 0.6f * FMath::Sin(2.f * PI * Phase) + 0.22f * FMath::Sin(4.f * PI * Phase) + 0.12f * FMath::Sin(6.f * PI * Phase);
				S += FMath::Clamp(W * 1.5f, -1.f, 1.f) * 0.3f * Level;            // (a horn speaker clips a little)
			}
		}
		if (Crack > 1e-4f || Tail > 1e-4f || Thump > 1e-4f)
		{
			Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5;
			const float N = float(Seed & 0xFFFF) / 32767.5f - 1.f;
			Lp1 += (N - Lp1) * 0.45f;
			Lp2 += (N - Lp2) * 0.06f;
			ThumpPhase += 68.f * Dt;
			S += (0.55f * N + 0.7f * Lp1) * Crack + 1.6f * Lp2 * Tail + 0.8f * FMath::Sin(2.f * PI * ThumpPhase) * Thump;
			Crack *= CrackK; Tail *= TailK; Thump *= ThumpK;
		}
		if (DoorKind != 0)
		{
			Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5;
			const float N = float(Seed & 0xFFFF) / 32767.5f - 1.f;
			DoorLp += (N - DoorLp) * 0.12f;
			// a click of metal, twice as the latch goes in and springs back
			auto Click = [&](float At, float Loud) { const float D = DoorT - At; return D < 0.f || D > 0.09f ? 0.f
				: Loud * FMath::Exp(-D * 70.f) * (0.5f * FMath::Sin(2.f * PI * 2350.f * D) + 0.35f * FMath::Sin(2.f * PI * 3870.f * D) + 0.4f * N); };
			if (DoorKind == 1)
			{
				S += Click(0.f, 0.2f) + Click(0.11f, 0.26f);
				// the hinges: a faint, wavering rub as it swings
				if (DoorT > 0.22f && DoorT < 1.f)
				{
					const float U = (DoorT - 0.22f) / 0.78f;
					DoorPhaseA += (190.f + 60.f * U + 22.f * FMath::Sin(2.f * PI * 7.f * DoorT)) * Dt;
					if (DoorPhaseA > 1.f) DoorPhaseA -= 1.f;
					S += FMath::Sin(PI * U) * (0.018f * (2.f * DoorPhaseA - 1.f) * (0.6f + 0.4f * N) + 0.05f * DoorLp);
				}
			}
			else if (DoorKind == 3) S += Click(0.f, 0.14f);          // (a safe's dial)
			else
			{
				// shut: a soft wooden thud and the latch catching
				S += 0.42f * FMath::Exp(-DoorT * 26.f) * (0.7f * FMath::Sin(2.f * PI * 92.f * DoorT) + 1.3f * DoorLp) + Click(0.03f, 0.22f);
			}
			DoorT += Dt;
			if (DoorT > 1.1f) DoorKind = 0;
		}
		if (GlassT >= 0.f)
		{
			Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5;
			const float N = float(Seed & 0xFFFF) / 32767.5f - 1.f;
			static const float Hz[7] = { 2210.f, 3170.f, 4090.f, 5230.f, 6470.f, 7610.f, 9130.f };
			float G = 0.55f * FMath::Exp(-GlassT * 34.f) * N;                    // the blow
			for (int32 k = 0; k < 7; ++k)
			{
				// each piece rings as it lands, one after another
				const float D = GlassT - 0.055f * float(k);
				if (D < 0.f) continue;
				GlassPhase[k] += Hz[k] * Dt;
				if (GlassPhase[k] > 1.f) GlassPhase[k] -= 1.f;
				G += 0.09f * FMath::Exp(-D * (9.f + 2.f * float(k))) * FMath::Sin(2.f * PI * GlassPhase[k]);
			}
			S += G + 0.1f * FMath::Exp(-GlassT * 7.f) * N;
			GlassT += Dt;
			if (GlassT > 1.2f) GlassT = -1.f;
		}
		if (AirWant > 1e-4f || AirNow > 1e-4f)
		{
			AirNow += (AirWant - AirNow) * 0.00004f;
			Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5;
			const float N = float(Seed & 0xFFFF) / 32767.5f - 1.f;
			AirA += Dt / (Air == 1 ? 7.7f : 9.3f);
			AirB += Dt / (Air == 1 ? 12.1f : 5.9f);
			if (AirA > 1.f) AirA -= 1.f;
			if (AirB > 1.f) AirB -= 1.f;
			const float U = 0.5f + 0.5f * FMath::Sin(2.f * PI * AirA), V = 0.5f + 0.5f * FMath::Sin(2.f * PI * AirB);
			if (Air == 1)
			{
				// a wave gathering, breaking (louder and brighter) and running back; two sets of them, never quite together
				const float Swell = 0.7f * U * U * U + 0.3f * V * V;
				AirHiss += (N - AirHiss) * (0.03f + 0.22f * Swell);
				AirRumble += (N - AirRumble) * 0.01f;
				S += AirNow * (AirHiss * (0.16f + 0.55f * Swell) + 1.1f * AirRumble * (0.4f + 0.6f * Swell));
			}
			else
			{
				const float Gust = 0.35f + 0.65f * U * V;
				AirHiss += (N - AirHiss) * (0.008f + 0.014f * Gust);
				S += AirNow * 2.2f * AirHiss * Gust;
			}
		}
		OutAudio[i] = FMath::Clamp(S, -1.f, 1.f);
	}
	return NumSamples;
}
