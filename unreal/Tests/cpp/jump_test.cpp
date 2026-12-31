// Jumping, falling and landing (SunsetCityJumpLogic.h), tried out without the engine: which recorded jump fits the feet, how high it goes, and
// how each fall ends.
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityJumpLogic.h"

#include <cstdio>
#include <string>

static int Failed = 0;
static void Check(const char* What, bool bOk, const std::string& Detail = std::string())
{
	std::printf("%s %s%s%s\n", bOk ? "  ok  " : "  FAIL", What, Detail.empty() ? "" : ": ", Detail.c_str());
	if (!bOk) ++Failed;
}
static std::string Num(double V) { char B[40]; std::snprintf(B, sizeof(B), "%.3f", V); return B; }

using namespace SunsetJump;
using SunsetMoves::FFrame;
using SunsetMoves::FMove;
using SunsetMoves::Make;

// Legs that swing: the right one ahead at Phase 0, the left one half a round later.
static FFrame Legs(double Phase)
{
	FFrame F;
	const double A = 0.6 * std::cos(Phase * 6.283185307), B = -A;
	F.First[SunsetMoves::ThighR] = F.First[SunsetMoves::CalfR] = Make(std::sin(A), 0.0, -std::cos(A));
	F.First[SunsetMoves::ThighL] = F.First[SunsetMoves::CalfL] = Make(std::sin(B), 0.0, -std::cos(B));
	return F;
}

// A jump off one foot: a run that begins at From of the way round, with the feet off the ground Off seconds into it.
static FMove Leap(double From, double Off)
{
	FMove M;
	M.Fps = 30.0;
	for (int I = 0; I <= 30; ++I) M.Frames.push_back(Legs(From + double(I) / 30.0 / 0.7));
	M.Blows.push_back(Off);
	return M;
}

int main()
{
	// how fast, how high
	Check("standing, walking, running and flat out", GoOf(0.0) == Stand && GoOf(180.0) == Walk && GoOf(400.0) == Run && GoOf(600.0) == Sprint);
	{
		bool bUp = true;
		for (double S = 0.0; S < 700.0; S += 50.0) bUp = bUp && HighOf(S + 50.0) >= HighOf(S);
		Check("a jump at a run goes higher than one standing", bUp && HighOf(600.0) > HighOf(0.0) + 15.0, Num(HighOf(0.0)) + " to " + Num(HighOf(600.0)) + " cm");
		const double Up = PushFor(80.0, 980.0);
		Check("the push takes one just as high as meant", std::fabs(Up * Up / (2.0 * 980.0) - 80.0) < 1e-6, Num(Up) + " cm a second");
		// (the recording's way up: as long as 103 cm take)
		const double Recorded = std::sqrt(2.0 * RecordedHigh / 980.0), Ours = Up / 980.0;
		Check("the recording is at its top when we are", std::fabs(Recorded / RateFor(80.0) - Ours) < 1e-6, Num(Ours) + " s");
	}

	// which foot
	{
		const FMove L = Leap(0.5, 0.17), R = Leap(0.0, 0.17);
		const std::vector<const FMove*> Both = { &L, &R };
		int Right = 0;
		double Worst = 0.0, Latest = 0.0;
		for (int I = 0; I < 40; ++I)
		{
			const double Phase = I / 40.0;
			const FMove Now = Leap(Phase, 1.0);
			const FEntry E = Begin(Both, FeetIn(Now, 0.0));
			if (E.Which < 0) continue;
			++Right;
			Worst = std::fmax(Worst, Unlike(FeetIn(Now, 0.0), FeetIn(*Both[size_t(E.Which)], E.At)));
			Latest = std::fmax(Latest, 0.17 - E.At);
		}
		Check("there is a jump for the feet wherever they are", Right == 40);
		Check("and it fits them", Worst < 0.9, "at worst " + Num(Worst));
		Check("never more than a sixth of a second until the feet leave the ground", Latest <= 0.171, Num(Latest) + " s");
		const FEntry A = Begin(Both, FeetIn(R, 0.05)), B = Begin(Both, FeetIn(L, 0.05));
		Check("the right foot ahead: the right one; the left foot ahead: the left one", A.Which == 1 && B.Which == 0);
		Check("without the recordings there is none", Begin({}, FeetIn(R, 0.0)).Which < 0 && Begin({ nullptr }, FeetIn(R, 0.0)).Which < 0);

		const FEntry C = Meet(Both, FeetIn(L, 0.02), 0.15);
		Check("coming down, it begins as far from the ground as we are", C.Which == 0 && std::fabs(C.At - 0.02) < 1e-9, Num(C.At));
		Check("later than the recording begins: from its start", std::fabs(Meet(Both, FeetIn(L, 0.0), 0.5).At) < 1e-9);
	}

	// how each fall ends
	{
		const auto From = [](double High) { return std::sqrt(2.0 * 980.0 * High); };
		Check("a jump on the spot: soft", LandsHow(From(76.0), 0.0, false, 3) == Soft && LandsHow(From(102.0), 600.0, true, 3) == Soft);
		Check("from a car's roof: soft", LandsHow(From(150.0), 0.0, false, 3) == Soft);
		Check("from three and a half metres: hard", LandsHow(From(350.0), 0.0, false, 3) == Hard);
		int Trip = 0;
		for (unsigned D = 0; D < 200; ++D) Trip += LandsHow(From(350.0), 500.0, true, D) == Trips ? 1 : 0;
		Check("... at a run now and then a stumble", Trip > 60 && Trip < 140, std::to_string(Trip) + " of 200");
		Check("from five metres at a run: a roll", LandsHow(From(500.0), 500.0, true, 3) == Rolls && LandsHow(From(500.0), 500.0, false, 3) == Hard);
		Check("from eight metres: down", LandsHow(From(800.0), 500.0, true, 3) == Drops && LandsHow(From(800.0), 0.0, false, 3) == Drops);
		Check("each has its recordings, and an ordinary landing after them", LandNames(Rolls, 500.0).front() == "LandRoll" && LandNames(Rolls, 500.0).back() == "Land_Sprint"
			&& LandNames(Hard, 0.0).front() == "LandHard_Stand" && LandNames(Soft, 200.0).front() == "Land_Walk" && LandNames(Soft, 200.0).size() == 1);
	}

	// the feet touch the ground when the recording's do, however it changes on the way
	{
		double At = 0.03, In = 0.27, T = 0.0;
		const double Touch = 0.3, Dt = 1.0 / 60.0;
		while (In > 0.0)
		{
			if (T > 0.1 && T < 0.1 + Dt) In += 0.05;          // (over the edge of the pavement: a little further down)
			At += Dt * MeetRate(Touch - At, In);
			In -= Dt;
			T += Dt;
		}
		Check("its feet touch the ground when these do", std::fabs(At - Touch) < 0.035, Num(At) + " of " + Num(Touch));
	}
	Check("afterwards it runs on as fast as we do", std::fabs(GoOnRate(Run, 500.0) - 1.0) < 1e-9 && GoOnRate(Run, 300.0) >= 0.75 && GoOnRate(Stand, 0.0) == 1.0);
	Check("a push lets one out of a landing early, a hard one later", KeepsFor(Soft, Stand, true) < KeepsFor(Hard, Stand, true) && KeepsFor(Soft, Stand, false) > 100.0);
	{
		const double T = TimeTo(200.0, 390.0, 980.0);
		Check("how long until the ground", std::fabs(FallenBy(390.0, 980.0, T) - 200.0) < 1e-6, Num(T) + " s");
		Check("... and none, if it is out of reach", TimeTo(-200.0, 100.0, 980.0) == 0.0);
	}

	std::printf("%s\n", Failed ? "FAILED" : "all passed");
	return Failed;
}
