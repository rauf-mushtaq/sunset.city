// Holding a steady frame rate (SunsetCitySteady.h), checked without Unreal: a game made up here takes so long a frame, less for each step taken
// off, and the steps come off when it is too slow, stay when it is right, and are given back only when there is room.
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCitySteady.h"

#include <cstdio>
#include <string>

using namespace SunsetSteady;

static int Failed = 0;
static void Check(bool bOk, const std::string& What)
{
	std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What.c_str());
	if (!bOk) ++Failed;
}

// Plays Seconds of a game whose frame takes Ms, less Each for every step off. How many times the picture changed.
static int Play(FSteady& S, float Seconds, float Ms, float Each)
{
	int Changes = 0;
	for (float T = 0.f; T < Seconds;)
	{
		const float F = (Ms - Each * float(S.Trim)) / 1000.f;
		if (S.Frame(F)) ++Changes;
		T += F;
	}
	return Changes;
}

int main()
{
	{
		FSteady S;
		Check(Play(S, 300.f, 20.f, 2.f) == 0 && S.Trim == 0, "a game at 50 a second is left as it is");
		Check(Play(S, 300.f, 30.f, 2.f) == 0 && S.Trim == 0, "and so is one at 33");
	}
	{
		FSteady S;
		const int N = Play(S, 60.f, 38.f, 3.5f);
		Check(N == 2 && S.Trim == 2 && S.Mean < SlowMs, "a slow one (26 a second) has steps taken off until it is over 30, and no more");
		Check(Play(S, 300.f, 38.f, 3.5f) == 0, "and then stays as it is");
	}
	{
		FSteady S;
		Play(S, 120.f, 60.f, 2.f);
		Check(S.Trim == MaxTrim, "one far too slow has every step off, and there it stops");
		const float Before = float(Play(S, 25.f, 21.f, 0.f));
		Check(Before == 1.f && S.Trim == MaxTrim - 1, "with plenty of room for twenty seconds, one step comes back");
		Play(S, 60.f, 21.f, 0.f);
		Check(S.Trim == 0, "and the rest after it");
	}
	{
		// the hard one: slow with it, plenty of room without it, so it would go back and forth for ever
		FSteady S;
		const int First = Play(S, 300.f, 36.f, 12.f), Later = Play(S, 1200.f, 36.f, 12.f);
		Check(First <= 16 && Later <= 16 && Later < First * 4, "one step too slow with it and easy without it: it changes less and less often (" + std::to_string(First) + " in five minutes, then "
			+ std::to_string(Later) + " in twenty)");
	}
	{
		FSteady S;
		int Changes = 0;
		for (int i = 0; i < 6000; ++i) if (S.Frame(i % 200 == 0 ? 0.9f : 0.022f)) ++Changes;
		Check(Changes == 0, "a long frame now and then (something loading) is not a slow game");
		Check(!S.Frame(0.f) && !S.Frame(-1.f), "no time at all is not a frame");
	}
	std::printf(Failed ? "%d FAILED\n" : "all passed\n", Failed);
	return Failed ? 1 : 0;
}
