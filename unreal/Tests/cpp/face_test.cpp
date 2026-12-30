// A face's own movements (SunsetCityFaceLogic.h), tried without the engine: the sounds of a line, the shapes of the mouth for them, the eyes.
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityFaceLogic.h"

#include <cstdio>
#include <set>

using namespace SunsetFace;

static int Failed = 0, Passed = 0;
static void Check(const char* What, bool bOk, const std::string& Detail)
{
	if (bOk) { ++Passed; return; }
	++Failed;
	std::printf("FAILED %s: %s\n", What, Detail.c_str());
}
static std::string Num(double V) { char B[40]; std::snprintf(B, sizeof(B), "%.3f", V); return B; }

static std::string LettersOf(const FTrack& T) { std::string Out; for (const FSound& S : T.Sounds) Out += SoundLetters[S.Sound]; return Out; }

int main()
{
	// every curve once, each control moves at least one
	{
		std::set<std::string> Names;
		std::set<int> Moved;
		for (int i = 0; i < NumCurves; ++i) { Names.insert(Curves[i].Name); Moved.insert(Curves[i].Control); }
		Check("each curve once", int(Names.size()) == NumCurves, std::to_string(Names.size()));
		Check("each control moves something", int(Moved.size()) == NumControls, std::to_string(Moved.size()) + " of " + std::to_string(int(NumControls)));
		for (int S = 0; S < NumSounds; ++S) for (int C = 0; C < NumMouth; ++C) Check("a shape is from 0 to 1", ShapeOf(S, C) >= 0.f && ShapeOf(S, C) <= 1.f, std::to_string(S));
	}

	// a track written and read again
	{
		FTrack T;
		Check("reads a track", Read("x12p7a11x20", T) && T.Sounds.size() == 4, std::to_string(T.Sounds.size()));
		Check("as long as it says", std::fabs(T.Length() - 0.5f) < 1e-4f, Num(T.Length()));
		Check("writes it the same", Write(T) == "x12p7a11x20", Write(T));
		FTrack Bad;
		Check("not one", !Read("x12?7", Bad) && Bad.Sounds.empty(), "");
		Check("nor without a number", !Read("xp7", Bad) && Bad.Sounds.empty(), "");
		Check("nor nothing", !Read("", Bad) && !Read(nullptr, Bad), "");
	}

	// guessed from the letters
	{
		const FTrack T = Guess("What would you like?", 1.4f);
		Check("guessed as long as asked", std::fabs(T.Length() - 1.4f) < 1e-3f, Num(T.Length()));
		Check("the sounds of a question", LettersOf(T).find('u') != std::string::npos && LettersOf(T).find('k') != std::string::npos, LettersOf(T));
		const FTrack B = Guess("Maybe. Put it back, please!", 2.f);
		int Shut = 0, Quiet = 0;
		for (const FSound& S : B.Sounds) { Shut += S.Sound == SoundP; Quiet += S.Sound == Rest; }
		Check("the lips close for each m, b and p", Shut == 5, LettersOf(B));
		Check("a breath at each stop", Quiet == 4, LettersOf(B));
		for (size_t i = 1; i < B.Sounds.size(); ++i) Check("one after the other", std::fabs(B.Sounds[i].From - B.Sounds[i - 1].To) < 1e-5f && B.Sounds[i].To > B.Sounds[i].From, std::to_string(i));
		const FTrack Home = Guess("home", 0.5f);
		Check("a silent e is not said", LettersOf(Home) == "xhoupx", LettersOf(Home));
		Check("nothing to say", LettersOf(Guess("", 1.f)) == "x", LettersOf(Guess("", 1.f)));
		Check("no text at all", LettersOf(Guess(nullptr, 1.f)) == "x", "");
		FTrack Again;
		Check("a guess can be written down", Read(Write(T).c_str(), Again) && std::fabs(Again.Length() - T.Length()) < 0.02f, Write(T));
	}

	// the mouth
	{
		FTrack T;
		Read("x20a14p5a14x30", T);
		FFace F;
		Mouth(T, 0.05f, 1.f, F);
		Check("shut when quiet", F[JawOpen] < 0.05f, Num(F[JawOpen]));
		Mouth(T, 0.27f, 1.f, F);
		Check("open for an a", F[JawOpen] > 0.33f, Num(F[JawOpen]));
		Mouth(T, 0.27f, 0.f, F);
		Check("less when it is said low", F[JawOpen] < 0.37f && F[JawOpen] > 0.2f, Num(F[JawOpen]));
		Mouth(T, 0.365f, 1.f, F);
		Check("the lips meet for a p, short as it is", F[LipsTogether] > 0.97f && F[JawOpen] < 0.1f, Num(F[LipsTogether]) + " " + Num(F[JawOpen]));
		Mouth(T, 0.46f, 1.f, F);
		Check("and part again", F[LipsTogether] < 0.1f && F[JawOpen] > 0.3f, Num(F[LipsTogether]) + " " + Num(F[JawOpen]));
		Mouth(T, 5.f, 1.f, F);
		Check("over", F[JawOpen] <= 0.021f && F[LipsTogether] == 0.f, Num(F[JawOpen]));
		Mouth(FTrack(), 0.f, 1.f, F);
		Check("nothing said", F[JawOpen] <= 0.021f, Num(F[JawOpen]));

		// nothing jumps: at 60 frames a second no control goes further in one than a mouth can
		const FTrack Long = Guess("Good afternoon. Do you have an account with us, or would you like to open one? Fifty dollars will do.", 5.2f);
		FFace Was;
		Mouth(Long, 0.f, 0.7f, Was);
		float Most = 0.f, Widest = 0.f;
		for (float At = 0.f; At < 5.4f; At += 1.f / 60.f)
		{
			Mouth(Long, At, 0.7f, F);
			for (int C = 0; C < NumMouth; ++C)
			{
				Check("from 0 to 1", F[C] >= 0.f && F[C] <= 1.f, Num(F[C]));
				if (C == JawOpen) Most = std::max(Most, std::fabs(F[C] - Was[C]));
			}
			Widest = std::max(Widest, F[JawOpen]);
			Was = F;
		}
		Check("the jaw does not jump", Most < 0.13f, Num(Most));
		Check("and is not wide open", Widest < 0.46f && Widest > 0.2f, Num(Widest));
	}

	// the eyes
	{
		FFace F;
		LookAt(0.f, -2.2f, 200.f, 3.2f, -2.2f, 9.f, F);
		Check("straight on", F[LeftUp] < 0.01f && F[LeftDown] < 0.01f && F[LeftRight] > 0.f && F[RightLeft] > 0.f && F[LeftRight] < 0.04f, Num(F[LeftRight]));
		LookAt(0.f, -2.2f, 40.f, 3.2f, -2.2f, 9.f, F);
		Check("together on something near", F[LeftRight] > 0.12f && std::fabs(F[LeftRight] - F[RightLeft]) < 1e-4f, Num(F[LeftRight]));
		LookAt(60.f, -40.f, 120.f, 3.2f, -2.2f, 9.f, F);
		Check("up and to its left", F[LeftLeft] > 0.5f && F[RightLeft] > 0.5f && F[LeftUp] > 0.4f && F[LeftRight] == 0.f && F[LeftDown] == 0.f, Num(F[LeftLeft]) + " " + Num(F[LeftUp]));
		LookAt(900.f, 0.f, -50.f, 3.2f, -2.2f, 9.f, F);
		Check("no further than an eye goes", F[LeftLeft] <= 0.881f, Num(F[LeftLeft]));

		unsigned Seed = 7u;
		auto Dice = [&Seed]() { Seed = Seed * 1664525u + 1013904223u; return float((Seed >> 8) & 0xffffu) / 65536.f; };
		FGaze G;
		float Away = 0.f, Shut = 0.f, Total = 0.f;
		int Jumps = 0;
		float LastX = 0.f;
		for (int i = 0; i < 60 * 120; ++i)
		{
			G.Update(1.f / 60.f, true, true, Dice);
			Total += 1.f / 60.f;
			if (G.bAway) Away += 1.f / 60.f;
			if (G.Lids() > 0.5f) Shut += 1.f / 60.f;
			if (G.ToX != LastX) { ++Jumps; LastX = G.ToX; }
			Check("lids from 0 to 1", G.Lids() >= 0.f && G.Lids() <= 1.f, Num(G.Lids()));
		}
		Check("mostly at the other", Away / Total > 0.06f && Away / Total < 0.35f, Num(Away / Total));
		Check("the eyes are never still for long", Jumps > 80 && Jumps < 260, std::to_string(Jumps));
		Check("a blink now and then with it", Shut > 0.5f && Shut < 8.f, Num(Shut));
	}

	std::printf("face: %d passed, %d failed\n", Passed, Failed);
	return Failed ? 1 : 0;
}
