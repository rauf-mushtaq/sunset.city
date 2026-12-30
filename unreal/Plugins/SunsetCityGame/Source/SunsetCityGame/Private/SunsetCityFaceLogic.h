// A face's own movements, worked out without the engine (unreal/Tests/cpp/face_test.cpp tries them): the shapes a mouth makes for the sounds of
// speech and how one runs into the next, the sounds of a line written down (from a recording's timing, or guessed from its letters), where the
// eyes go to look at someone, their small jumps, and what a mood does to the brows and the mouth.
//
// City Sample's faces have Epic's facial rig in them: some 260 controls, each a curve from 0 to 1 called CTRL_expressions_<name>, that the
// face's own animation turns into its bones. The ones used here are in Curves, below; SunsetCityFace.cpp puts them on the face.
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace SunsetFace
{
	// ---------------------------------------------------------------------------------------------------------------- the controls

	// What is worked out: a side of the mouth or both at once, the eyes each on their own.
	enum EControl : int
	{
		// the mouth
		JawOpen, LipsTogether, LipsPress, LipsPurse, LipsFunnel, LipsTowards, LowerLipBite, UpperLipRaise, LowerLipDepress, MouthStretch, CornerPull, MouthDimple, CornerDepress,
		TongueUp, TongueTipUp, TongueOut,
		// the eyes: where each looks, the lids
		LeftUp, LeftDown, LeftLeft, LeftRight, RightUp, RightDown, RightLeft, RightRight, Blink, Widen, Squint,
		// the brows and the cheeks
		BrowDown, BrowLateral, BrowRaiseIn, BrowRaiseOuter, CheekRaise, NostrilDilate,
		NumControls
	};
	const int NumMouth = LeftUp;                                          // (the first ones are the mouth's)
	inline bool IsMouth(int C) { return C >= 0 && C < NumMouth; }
	inline bool IsGaze(int C) { return C >= LeftUp && C <= RightRight; }

	// Each curve of the face that is used, and the control that moves it.
	struct FCurveOf { const char* Name; int Control; };
	static const FCurveOf Curves[] = {
		{ "jawOpen", JawOpen },
		{ "mouthLipsTogetherUL", LipsTogether }, { "mouthLipsTogetherUR", LipsTogether }, { "mouthLipsTogetherDL", LipsTogether }, { "mouthLipsTogetherDR", LipsTogether },
		{ "mouthLipsPressL", LipsPress }, { "mouthLipsPressR", LipsPress },
		{ "mouthLipsPurseUL", LipsPurse }, { "mouthLipsPurseUR", LipsPurse }, { "mouthLipsPurseDL", LipsPurse }, { "mouthLipsPurseDR", LipsPurse },
		{ "mouthFunnelUL", LipsFunnel }, { "mouthFunnelUR", LipsFunnel }, { "mouthFunnelDL", LipsFunnel }, { "mouthFunnelDR", LipsFunnel },
		{ "mouthLipsTowardsUL", LipsTowards }, { "mouthLipsTowardsUR", LipsTowards }, { "mouthLipsTowardsDL", LipsTowards }, { "mouthLipsTowardsDR", LipsTowards },
		{ "mouthLowerLipBiteL", LowerLipBite }, { "mouthLowerLipBiteR", LowerLipBite },
		{ "mouthUpperLipRaiseL", UpperLipRaise }, { "mouthUpperLipRaiseR", UpperLipRaise },
		{ "mouthLowerLipDepressL", LowerLipDepress }, { "mouthLowerLipDepressR", LowerLipDepress },
		{ "mouthStretchL", MouthStretch }, { "mouthStretchR", MouthStretch },
		{ "mouthCornerPullL", CornerPull }, { "mouthCornerPullR", CornerPull },
		{ "mouthDimpleL", MouthDimple }, { "mouthDimpleR", MouthDimple },
		{ "mouthCornerDepressL", CornerDepress }, { "mouthCornerDepressR", CornerDepress },
		{ "tongueUp", TongueUp }, { "tongueTipUp", TongueTipUp }, { "tongueOut", TongueOut },
		{ "eyeLookUpL", LeftUp }, { "eyeLookDownL", LeftDown }, { "eyeLookLeftL", LeftLeft }, { "eyeLookRightL", LeftRight },
		{ "eyeLookUpR", RightUp }, { "eyeLookDownR", RightDown }, { "eyeLookLeftR", RightLeft }, { "eyeLookRightR", RightRight },
		{ "eyeBlinkL", Blink }, { "eyeBlinkR", Blink }, { "eyeWidenL", Widen }, { "eyeWidenR", Widen }, { "eyeSquintInnerL", Squint }, { "eyeSquintInnerR", Squint },
		{ "browDownL", BrowDown }, { "browDownR", BrowDown }, { "browLateralL", BrowLateral }, { "browLateralR", BrowLateral },
		{ "browRaiseInL", BrowRaiseIn }, { "browRaiseInR", BrowRaiseIn }, { "browRaiseOuterL", BrowRaiseOuter }, { "browRaiseOuterR", BrowRaiseOuter },
		{ "eyeCheekRaiseL", CheekRaise }, { "eyeCheekRaiseR", CheekRaise }, { "noseNostrilDilateL", NostrilDilate }, { "noseNostrilDilateR", NostrilDilate },
	};
	const int NumCurves = int(sizeof(Curves) / sizeof(Curves[0]));

	struct FFace
	{
		float V[NumControls] = {};
		float& operator[](int C) { return V[C]; }
		float operator[](int C) const { return V[C]; }
	};

	inline float Clamp(float X, float Lo, float Hi) { return X < Lo ? Lo : X > Hi ? Hi : X; }
	inline float Ease(float X) { X = Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
	// towards a value, as fast as Speed (a share of the way a second), never past it
	inline float Towards(float From, float To, float Dt, float Speed) { return From + (To - From) * Clamp(Dt * Speed, 0.f, 1.f); }

	// ---------------------------------------------------------------------------------------------------------------- the sounds of speech

	// The sounds told apart (as a mouth shows them), each with the letter it is written with.
	enum ESound : int { Rest, SoundP, SoundF, SoundTh, SoundD, SoundK, SoundCh, SoundS, SoundR, SoundAa, SoundE, SoundI, SoundO, SoundU, SoundH, NumSounds };
	static const char SoundLetters[NumSounds + 1] = "xpftdkcsraeiouh";

	inline int SoundOf(char Letter)
	{
		for (int i = 0; i < NumSounds; ++i) if (SoundLetters[i] == Letter) return i;
		return -1;
	}

	// What the mouth does for each: how far each control goes when the sound is given all the time it wants.
	inline float ShapeOf(int Sound, int Control)
	{
		//                                      jaw   together press purse funnel towards bite  upper lower stretch pull dimple depress tongue tip   out
		static const float Table[NumSounds][NumMouth] = {
			/* silence     */                 { .02f, 0.f,    0.f,  0.f,  0.f,   0.f,   0.f,  0.f,  0.f,  0.f,   0.f,  0.f, 0.f,   0.f,   0.f,  0.f },
			/* p b m       */                 { .07f, 1.f,    .30f, 0.f,  0.f,   0.f,   0.f,  0.f,  0.f,  0.f,   0.f,  0.f, 0.f,   0.f,   0.f,  0.f },
			/* f v         */                 { .11f, 0.f,    0.f,  0.f,  0.f,   0.f,   .75f, .26f, 0.f,  .05f,  0.f,  0.f, 0.f,   0.f,   0.f,  0.f },
			/* th          */                 { .16f, 0.f,    0.f,  0.f,  0.f,   0.f,   0.f,  .15f, .20f, .05f,  0.f,  0.f, 0.f,   .20f,  .15f, .40f },
			/* d t n l     */                 { .13f, 0.f,    0.f,  0.f,  0.f,   0.f,   0.f,  .10f, .25f, .10f,  .03f, 0.f, 0.f,   .45f,  .70f, 0.f },
			/* k g ng      */                 { .18f, 0.f,    0.f,  0.f,  0.f,   0.f,   0.f,  .12f, .18f, .04f,  .02f, 0.f, 0.f,   .35f,  0.f,  0.f },
			/* ch j sh     */                 { .10f, 0.f,    0.f,  .25f, .55f,  0.f,   0.f,  .12f, .20f, 0.f,   0.f,  0.f, 0.f,   .30f,  .20f, 0.f },
			/* s z         */                 { .05f, 0.f,    0.f,  0.f,  0.f,   0.f,   0.f,  .20f, .35f, .25f,  .12f, .05f, 0.f,  .25f,  .35f, 0.f },
			/* r           */                 { .13f, 0.f,    0.f,  .20f, .30f,  0.f,   0.f,  .10f, .15f, 0.f,   0.f,  0.f, 0.f,   .30f,  .10f, 0.f },
			/* aa (father) */                 { .42f, 0.f,    0.f,  0.f,  0.f,   0.f,   0.f,  .18f, .25f, .08f,  .02f, 0.f, 0.f,   0.f,   0.f,  0.f },
			/* e (bed, cat)*/                 { .27f, 0.f,    0.f,  0.f,  0.f,   0.f,   0.f,  .20f, .28f, .22f,  .12f, .04f, 0.f,  .10f,  0.f,  0.f },
			/* i (see, sit)*/                 { .15f, 0.f,    0.f,  0.f,  0.f,   0.f,   0.f,  .15f, .25f, .30f,  .18f, .06f, 0.f,  .30f,  0.f,  0.f },
			/* o (go, law) */                 { .30f, 0.f,    0.f,  .25f, .45f,  0.f,   0.f,  .05f, .12f, 0.f,   0.f,  0.f, 0.f,   0.f,   0.f,  0.f },
			/* u w (you)   */                 { .13f, 0.f,    0.f,  .75f, .35f,  .20f,  0.f,  0.f,  .05f, 0.f,   0.f,  0.f, 0.f,   .10f,  0.f,  0.f },
			/* h           */                 { .20f, 0.f,    0.f,  0.f,  0.f,   0.f,   0.f,  .08f, .12f, .04f,  0.f,  0.f, 0.f,   0.f,   0.f,  0.f },
		};
		return (Sound >= 0 && Sound < NumSounds && Control >= 0 && Control < NumMouth) ? Table[Sound][Control] : 0.f;
	}

	struct FSound { int Sound; float From, To; };          // (seconds from the start of the line)

	struct FTrack
	{
		std::vector<FSound> Sounds;
		float Length() const { return Sounds.empty() ? 0.f : Sounds.back().To; }
	};

	// A line's sounds written down: each its letter and how long it lasts in hundredths of a second ("x12p7a11": quiet .12 s, a P .07 s, an AA
	// .11 s). False if it is not one (nothing is kept then).
	inline bool Read(const char* Text, FTrack& Out)
	{
		Out.Sounds.clear();
		if (!Text) return false;
		float At = 0.f;
		for (const char* C = Text; *C;)
		{
			const int Sound = SoundOf(*C);
			++C;
			int Hundredths = 0, Digits = 0;
			while (*C >= '0' && *C <= '9' && Digits < 5) { Hundredths = Hundredths * 10 + (*C - '0'); ++C; ++Digits; }
			if (Sound < 0 || Digits == 0) { Out.Sounds.clear(); return false; }
			if (Hundredths == 0) continue;
			const float To = At + float(Hundredths) / 100.f;
			Out.Sounds.push_back(FSound{ Sound, At, To });
			At = To;
		}
		return !Out.Sounds.empty();
	}

	inline std::string Write(const FTrack& Track)
	{
		std::string Out;
		int Done = 0;
		for (const FSound& S : Track.Sounds)
		{
			const int End = int(std::lround(double(S.To) * 100.0));
			if (End <= Done) continue;
			Out += SoundLetters[S.Sound];
			Out += std::to_string(End - Done);
			Done = End;
		}
		return Out;
	}

	// The sounds of a line guessed from its letters (for one that has no recording): English as it is mostly spelt, each word's sounds as long
	// against one another as they usually are, stretched to last Seconds, with a breath at the commas and the stops.
	inline FTrack Guess(const char* Text, float Seconds)
	{
		struct FPart { const char* Letters; const char* Sounds; };
		// (tried in this order at each letter; capitals in the sounds: a long one; "-": nothing is heard)
		static const FPart Parts[] = {
			{ "tion", "cen" }, { "sion", "cen" }, { "ough", "o" }, { "augh", "o" }, { "eigh", "Ei" }, { "igh", "Ai" }, { "tch", "c" }, { "dge", "c" }, { "ould", "ud" }, { "ious", "ies" },
			{ "ture", "cr" }, { "the", "ta" }, { "you", "iU" }, { "are", "Ar" }, { "ere", "er" }, { "ore", "Or" }, { "ear", "ir" }, { "air", "er" }, { "our", "Aur" }, { "one", "uan" },
			{ "th", "t" }, { "sh", "c" }, { "ch", "c" }, { "ph", "f" }, { "wh", "u" }, { "gh", "-" }, { "ck", "k" }, { "ng", "k" }, { "qu", "ku" }, { "kn", "n" }, { "wr", "r" },
			{ "oo", "U" }, { "ou", "Au" }, { "ow", "Ou" }, { "oi", "Oi" }, { "oy", "Oi" }, { "oa", "O" }, { "ee", "I" }, { "ea", "I" }, { "ai", "Ei" }, { "ay", "Ei" }, { "ei", "Ei" }, { "ey", "i" },
			{ "ie", "I" }, { "ew", "iU" }, { "ue", "U" }, { "au", "O" }, { "aw", "O" }, { "al", "Ol" }, { "er", "r" }, { "ir", "r" }, { "ur", "r" }, { "or", "Or" }, { "ar", "Ar" },
			{ "bb", "b" }, { "dd", "d" }, { "ff", "f" }, { "gg", "g" }, { "ll", "l" }, { "mm", "m" }, { "nn", "n" }, { "pp", "p" }, { "rr", "r" }, { "ss", "s" }, { "tt", "d" }, { "zz", "z" },
			{ "a", "e" }, { "b", "b" }, { "c", "k" }, { "d", "d" }, { "e", "e" }, { "f", "f" }, { "g", "g" }, { "h", "h" }, { "i", "i" }, { "j", "c" }, { "k", "k" }, { "l", "l" }, { "m", "m" },
			{ "n", "n" }, { "o", "a" }, { "p", "p" }, { "q", "k" }, { "r", "r" }, { "s", "s" }, { "t", "d" }, { "u", "a" }, { "v", "v" }, { "w", "u" }, { "x", "ks" }, { "y", "i" }, { "z", "z" } };
		struct FBit { int Sound; float Long; };
		std::vector<FBit> Bits;
		auto Add = [&](int Sound, float Long)
		{
			if (!Bits.empty() && Bits.back().Sound == Sound) Bits.back().Long = std::max(Bits.back().Long, Long) + (Sound == Rest ? 0.f : 0.25f);
			else Bits.push_back(FBit{ Sound, Long });
		};
		std::string T;
		for (const char* C = Text ? Text : ""; *C; ++C) T += char(std::tolower(static_cast<unsigned char>(*C)));
		auto IsLetter = [&](size_t i) { return i < T.size() && T[i] >= 'a' && T[i] <= 'z'; };
		auto IsVowel = [&](size_t i) { return i < T.size() && (T[i] == 'a' || T[i] == 'e' || T[i] == 'i' || T[i] == 'o' || T[i] == 'u' || T[i] == 'y'); };
		Add(Rest, 1.2f);
		for (size_t i = 0; i < T.size();)
		{
			const char C = T[i];
			if (C >= '0' && C <= '9') { Add(SoundD, 0.8f); Add(SoundE, 1.6f); Add(SoundD, 0.8f); ++i; continue; }          // (a figure: some word)
			if (C == ',' || C == ';' || C == ':') { Add(Rest, 3.f); ++i; continue; }
			if (C == '.' || C == '!' || C == '?') { Add(Rest, 5.f); ++i; continue; }
			if (!IsLetter(i)) { ++i; continue; }
			// a silent e at the end of a word, after a vowel and a consonant (it makes the vowel long)
			if (C == 'e' && !IsLetter(i + 1) && i >= 2 && IsLetter(i - 1) && !IsVowel(i - 1) && IsLetter(i - 2)) { ++i; continue; }
			// the vowel before one: as it is called (make, time, home, cute)
			if (IsVowel(i) && C != 'y' && IsLetter(i + 1) && !IsVowel(i + 1) && T[i + 1] != 'r' && i + 2 < T.size() && T[i + 2] == 'e' && !IsLetter(i + 3))
			{
				if (C == 'a') { Add(SoundE, 1.4f); Add(SoundI, 0.8f); }
				else if (C == 'i') { Add(SoundAa, 1.4f); Add(SoundI, 0.8f); }
				else if (C == 'o') { Add(SoundO, 1.5f); Add(SoundU, 0.6f); }
				else if (C == 'u') Add(SoundU, 2.f);
				else Add(SoundI, 2.f);
				++i;
				continue;
			}
			bool bFound = false;
			for (const FPart& P : Parts)
			{
				const size_t Long = std::char_traits<char>::length(P.Letters);
				if (T.compare(i, Long, P.Letters) != 0) continue;
				for (const char* S = P.Sounds; *S; ++S)
				{
					const bool bLong = *S >= 'A' && *S <= 'Z';
					int Sound = -1;
					switch (char(std::tolower(static_cast<unsigned char>(*S))))
					{
					case 'b': case 'm': case 'p': Sound = SoundP; break;
					case 'f': case 'v': Sound = SoundF; break;
					case 't': Sound = SoundTh; break;
					case 'd': case 'n': case 'l': Sound = SoundD; break;
					case 'k': case 'g': Sound = SoundK; break;
					case 'c': Sound = SoundCh; break;
					case 's': case 'z': Sound = SoundS; break;
					case 'r': Sound = SoundR; break;
					case 'a': Sound = SoundAa; break;
					case 'e': Sound = SoundE; break;
					case 'i': Sound = SoundI; break;
					case 'o': Sound = SoundO; break;
					case 'u': Sound = SoundU; break;
					case 'h': Sound = SoundH; break;
					default: break;
					}
					if (Sound < 0) continue;
					const bool bVowel = Sound >= SoundAa && Sound <= SoundU;
					Add(Sound, bVowel ? (bLong ? 2.f : 1.35f) : Sound == SoundS || Sound == SoundCh ? 1.05f : 0.8f);
				}
				i += Long;
				bFound = true;
				break;
			}
			if (!bFound) ++i;
		}
		while (Bits.size() > 1 && Bits.back().Sound == Rest) Bits.pop_back();
		Add(Rest, 1.5f);
		float Sum = 0.f;
		for (const FBit& B : Bits) Sum += B.Long;
		FTrack Out;
		const float Each = Seconds > 0.f && Sum > 0.f ? Seconds / Sum : 0.075f;
		float At = 0.f;
		for (const FBit& B : Bits)
		{
			Out.Sounds.push_back(FSound{ B.Sound, At, At + B.Long * Each });
			At += B.Long * Each;
		}
		return Out;
	}

	// The mouth at a moment of a line: each sound eased into the next (the lips round early for an O, and slowly; the tongue is quick), and the
	// lips really closed for a P, a B or an M, and on the teeth for an F, however short they are. Loud (0 to 1): how loudly it is said.
	inline void Mouth(const FTrack& Track, float Time, float Loud, FFace& Out)
	{
		for (int C = 0; C < NumMouth; ++C) Out[C] = ShapeOf(Rest, C);
		const size_t Num = Track.Sounds.size();
		if (Num == 0 || Time < -0.2f || Time > Track.Length() + 0.2f) return;
		// (the sounds about now)
		size_t First = 0, Last = Num;
		{
			size_t Lo = 0, Hi = Num;
			while (Lo < Hi) { const size_t Mid = (Lo + Hi) / 2; if (Track.Sounds[Mid].To < Time - 0.2f) Lo = Mid + 1; else Hi = Mid; }
			First = Lo;
			Last = First;
			while (Last < Num && Track.Sounds[Last].From < Time + 0.2f) ++Last;
		}
		const float Open = 0.82f + 0.36f * Clamp(Loud, 0.f, 1.f);
		for (int C = 0; C < NumMouth; ++C)
		{
			// (how far either side of where one sound gives way to the next they overlap)
			const float Half = C == LipsPurse || C == LipsFunnel || C == LipsTowards ? 0.085f : C == TongueUp || C == TongueTipUp || C == TongueOut ? 0.03f : C == LipsTogether || C == LipsPress || C == LowerLipBite ? 0.032f : 0.05f;
			float Sum = 0.f, Weight = 0.f;
			for (size_t i = First; i < Last; ++i)
			{
				const FSound& S = Track.Sounds[i];
				const float In = i == 0 ? 1.f : Ease((Time - S.From + Half) / (2.f * Half)), Away = i + 1 == Num ? 1.f : 1.f - Ease((Time - S.To + Half) / (2.f * Half));
				const float W = std::min(In, Away);
				if (W <= 0.f) continue;
				// (a vowel said quickly is not opened all the way)
				const float Full = C == JawOpen && S.Sound >= SoundAa && S.Sound <= SoundU ? Clamp(0.45f + (S.To - S.From) / 0.22f, 0.5f, 1.f) : 1.f;
				Sum += W * Full * ShapeOf(S.Sound, C);
				Weight += W;
			}
			if (Weight > 0.f) Out[C] = Sum / Weight;
			if (C == JawOpen || C == LowerLipDepress || C == UpperLipRaise) Out[C] *= Open;
		}
		for (size_t i = First; i < Last; ++i)
		{
			const FSound& S = Track.Sounds[i];
			if (S.Sound != SoundP && S.Sound != SoundF) continue;
			// (closed for as long as the sound is, at the least 0.04 s about its middle)
			const float Middle = 0.5f * (S.From + S.To), Reach = std::max(0.02f, 0.5f * (S.To - S.From) - 0.01f);
			for (int C = 0; C < NumMouth; ++C)
			{
				if (C == LipsPurse || C == LipsFunnel || C == LipsTowards) continue;          // (the lips may be round already for what comes after)
				const float Shut = 1.f - Ease((std::fabs(Time - Middle) - Reach) / (C == JawOpen ? 0.1f : 0.07f));          // (the jaw is slower than the lips)
				if (Shut > 0.f) Out[C] += (ShapeOf(S.Sound, C) - Out[C]) * Shut;
			}
		}
		for (int C = 0; C < NumMouth; ++C) Out[C] = Clamp(Out[C], 0.f, 1.f);
	}

	// ---------------------------------------------------------------------------------------------------------------- the eyes

	// Both eyes on a point, given in the face's own space (centimetres: X to its left, Y down, Z out of the face), each turned to it by itself, so
	// that they come together on something near. The eyes are at (+-Apart, EyeY, EyeZ).
	const float FullAside = 0.66f, FullUp = 0.52f, FullDown = 0.60f;          // (how far an eye has turned when its control is at 1: radians)
	inline void LookAt(float X, float Y, float Z, float Apart, float EyeY, float EyeZ, FFace& Out)
	{
		const float Limit = 0.88f;
		for (int Side = 0; Side < 2; ++Side)
		{
			const float Dx = X - (Side == 0 ? Apart : -Apart), Dy = Y - EyeY, Dz = std::max(1.f, Z - EyeZ);
			const float Aside = std::atan2(Dx, Dz) / FullAside, Rise = std::atan2(-Dy, std::sqrt(Dx * Dx + Dz * Dz));
			const int First = Side == 0 ? LeftUp : RightUp;
			Out[First] = Clamp(Rise / FullUp, 0.f, Limit);
			Out[First + 1] = Clamp(-Rise / FullDown, 0.f, Limit);
			Out[First + 2] = Clamp(Aside, 0.f, Limit);
			Out[First + 3] = Clamp(-Aside, 0.f, Limit);
		}
	}

	// The small jumps of eyes that look at a face (from one eye to the other, to the mouth), and the glances away, more of them while they speak.
	// Dice gives a number from 0 to 1 each time it is asked.
	struct FGaze
	{
		float Next = 0.f;                          // (seconds to the next jump)
		float ToX = 0.f, ToY = 0.f;                // (where to, off the middle of the face looked at: centimetres at its distance)
		float X = 0.f, Y = 0.f;
		bool bAway = false;
		float BlinkTime = -1.f, NextBlink = 2.f;

		template <typename FDice> void Update(float Dt, bool bSpeaks, bool bAtSomeone, FDice Dice)
		{
			Next -= Dt;
			if (Next <= 0.f)
			{
				const bool bWasAway = bAway;
				bAway = bAtSomeone && !bWasAway && Dice() < (bSpeaks ? 0.24f : 0.08f);
				if (bAway)
				{
					// (to a side and a little down, or up as they think)
					ToX = (Dice() < 0.5f ? -1.f : 1.f) * (16.f + 22.f * Dice());
					ToY = Dice() < 0.65f ? 6.f + 14.f * Dice() : -(5.f + 9.f * Dice());
					Next = 0.35f + 0.75f * Dice();
				}
				else
				{
					const float Where = Dice();
					ToX = (Where < 0.4f ? -3.1f : Where < 0.8f ? 3.1f : 0.f) + 1.2f * (Dice() - 0.5f);
					ToY = (Where < 0.8f ? 0.f : 6.5f) + 1.2f * (Dice() - 0.5f);
					Next = 0.35f + 1.5f * Dice() * Dice() + (bSpeaks ? 0.f : 0.4f);
				}
				// (a big jump often comes with a blink)
				if ((bAway || bWasAway) && BlinkTime < 0.f && Dice() < 0.4f) BlinkTime = 0.f;
			}
			// (an eye is there in some hundredths of a second)
			X = Towards(X, ToX, Dt, 38.f);
			Y = Towards(Y, ToY, Dt, 38.f);
			if (BlinkTime >= 0.f)
			{
				BlinkTime += Dt;
				if (BlinkTime > 0.24f) BlinkTime = -1.f;
			}
		}
		// (down in 0.07 s, shut for a moment, up in 0.13 s)
		float Lids() const
		{
			if (BlinkTime < 0.f) return 0.f;
			return BlinkTime < 0.07f ? Ease(BlinkTime / 0.07f) : BlinkTime < 0.1f ? 1.f : 1.f - Ease((BlinkTime - 0.1f) / 0.13f);
		}
	};

	// ---------------------------------------------------------------------------------------------------------------- moods

	enum EMood : int { AsIs, Pleased, Cross, Frightened, Sad, NumMoods };

	// What a mood adds over the recorded face that goes with it (none for the plain one).
	inline float MoodOf(int Mood, int Control)
	{
		switch (Mood)
		{
		case Pleased: return Control == CornerPull ? 0.16f : Control == CheekRaise ? 0.12f : Control == BrowRaiseOuter ? 0.08f : 0.f;
		case Cross: return Control == BrowDown ? 0.25f : Control == Squint ? 0.2f : Control == NostrilDilate ? 0.25f : Control == CornerDepress ? 0.12f : 0.f;
		case Frightened: return Control == BrowRaiseIn ? 0.65f : Control == BrowRaiseOuter ? 0.4f : Control == BrowLateral ? 0.3f : Control == Widen ? 0.6f : Control == JawOpen ? 0.13f
			: Control == MouthStretch ? 0.38f : Control == LowerLipDepress ? 0.14f : Control == NostrilDilate ? 0.45f : 0.f;
		case Sad: return Control == BrowRaiseIn ? 0.55f : Control == BrowLateral ? 0.25f : Control == CornerDepress ? 0.35f : Control == Squint ? 0.1f : 0.f;
		default: return 0.f;
		}
	}
}
