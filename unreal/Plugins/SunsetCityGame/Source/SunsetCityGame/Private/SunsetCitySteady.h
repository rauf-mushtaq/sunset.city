// Holding a steady frame rate (the PS5 graphics): how much to trim, from how long the frames take.
//
// The picture's resolution already goes up and down by itself to keep the graphics card within its time (Unreal's dynamic resolution). This is
// for what that cannot fix: it looks at the frames two seconds at a time, and when they stay too slow for a 30 a second it takes detail off one
// step at a time (distant things, shadows' sharpness, reflections: see SunsetCityGraphics.cpp); when there has been plenty of room for a good
// while it gives a step back. A step that had to be taken off again soon after it was given back waits twice as long the next time, so the
// picture does not keep changing. One long frame (something loading) is not a slow game: a frame counts for a tenth of a second at the most.
//
// Plain C++ (no Unreal), so that it is tested here without Unreal: unreal/Tests/cpp/steady_test.cpp.
#pragma once

namespace SunsetSteady
{
	const int MaxTrim = 3;
	const float SlowMs = 32.0f;          // (a 30 a second is 33.3)
	const float EasyMs = 26.0f;
	const float Look = 2.0f;             // (seconds looked at together)

	struct FSteady
	{
		int Trim = 0;                    // how many steps are off now (0: none)
		float Mean = 0.f;                // the last look's average frame, in milliseconds

		// A frame that took Seconds. True when Trim changed.
		bool Frame(float Seconds)
		{
			if (!(Seconds > 0.f)) return false;
			const float Counted = Seconds < 0.1f ? Seconds : 0.1f;
			Sum += Counted;
			++Frames;
			SinceGiven += Counted;
			if (Sum < Look) return false;
			Mean = Sum * 1000.f / float(Frames);
			Sum = 0.f;
			Frames = 0;
			if (Settle > 0) { --Settle; return false; }          // (what was just changed is still settling)

			if (Mean > SlowMs)
			{
				Easy = 0;
				if (++Slow < 2 || Trim >= MaxTrim) return false;
				Slow = 0;
				if (bGave && SinceGiven < 45.f && NeedEasy < 160) NeedEasy *= 2;
				bGave = false;
				++Trim;
				Settle = 1;
				return true;
			}
			Slow = 0;
			if (Mean >= EasyMs) { Easy = 0; return false; }
			if (Trim <= 0 || ++Easy < NeedEasy) return false;
			Easy = 0;
			--Trim;
			Settle = 1;
			bGave = true;
			SinceGiven = 0.f;
			return true;
		}

		// (the graphics were changed, or the game was paused: start looking again)
		void Forget() { Sum = 0.f; Frames = 0; Slow = 0; Easy = 0; Settle = 2; }

	private:
		float Sum = 0.f, SinceGiven = 0.f;
		int Frames = 0, Slow = 0, Easy = 0, Settle = 2, NeedEasy = 10;
		bool bGave = false;
	};
}
