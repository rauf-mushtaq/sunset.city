// Jumping, falling and coming down: which recorded jump to use, where to begin in it, how hard to push off, and how to land. No engine in it, so that
// it can be tried out on its own (unreal/Tests/cpp/jump_test.cpp); SunsetCityJump.cpp does it to the player.
//
// The recordings (Tools/lyra_moves.py cuts them from the free Game Animation Sample) come in two for each speed, off the left foot and off the
// right one. Whichever fits the feet as they are at the moment is taken, from the point in it that fits best, so that the body goes over into it
// without a hitch. The recorded jumps are all a metre high; ours are lower, so they go by a little faster. While the feet are off the ground, how
// long it is until they touch it again says when the landing begins: the feet of the recording come down exactly when these do.
#pragma once

#include "SunsetCityMoves.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace SunsetJump
{
	enum EGo { Stand, Walk, Run, Sprint };

	// How fast someone goes (cm a second), as one of the speeds there are recordings for.
	inline EGo GoOf(double Speed) { return Speed < 70.0 ? Stand : Speed < 270.0 ? Walk : Speed < 480.0 ? Run : Sprint; }
	inline const char* NameOf(EGo Go) { return Go == Stand ? "Stand" : Go == Walk ? "Walk" : Go == Run ? "Run" : "Sprint"; }
	// How fast the recorded ones go (cm a second): once they have landed they run on at this.
	inline double PaceOf(EGo Go) { return Go == Stand ? 0.0 : Go == Walk ? 200.0 : Go == Run ? 500.0 : 600.0; }

	inline const double RecordedHigh = 103.0;          // (how high the recorded jumps go, cm)

	// How high a jump goes (cm): higher at a run.
	inline double HighOf(double Speed) { return 76.0 + 26.0 * std::fmin(1.0, std::fmax(0.0, Speed) / 600.0); }
	// How fast one leaves the ground for that, and how fast the recording goes by so that its top is where ours is.
	inline double PushFor(double High, double Gravity) { return std::sqrt(2.0 * std::fmax(1.0, Gravity) * std::fmax(1.0, High)); }
	inline double RateFor(double High) { return std::sqrt(RecordedHigh / std::fmax(20.0, High)); }

	// Where both feet are, each from its own hip, in leg lengths (X forward, Y right, Z up), and how fast they go (a second).
	struct FFeet
	{
		SunsetMoves::FVec At[2], Goes[2];          // (left, right)
	};

	// ... in a move, Time seconds into it.
	inline FFeet FeetIn(const SunsetMoves::FMove& M, double Time)
	{
		using namespace SunsetMoves;
		FFeet Out;
		if (M.Frames.empty()) return Out;
		const double Step = 1.0 / std::fmax(1.0, M.Fps), T0 = std::fmax(0.0, std::fmin(Time, M.Length() - Step)), T1 = T0 + Step;
		const SunsetMoves::FFrame Now = Sample(M, Time), A = Sample(M, T0), B = Sample(M, T1);
		const auto Foot = [](const SunsetMoves::FFrame& F, int K) { return F.First[K ? ThighR : ThighL] * 0.5 + F.First[K ? CalfR : CalfL] * 0.5; };
		for (int K = 0; K < 2; ++K)
		{
			Out.At[K] = Foot(Now, K);
			Out.Goes[K] = (Foot(B, K) - Foot(A, K)) * (1.0 / Step);
		}
		return Out;
	}

	// How unlike two ways of having the feet are: 0 the same; about 1 with the left foot where the right one should be, at a run.
	inline double Unlike(const FFeet& A, const FFeet& B)
	{
		double Sum = 0.0;
		for (int K = 0; K < 2; ++K)
		{
			const SunsetMoves::FVec D = A.At[K] - B.At[K], V = A.Goes[K] - B.Goes[K];
			Sum += SunsetMoves::Dot(D, D) + 0.012 * SunsetMoves::Dot(V, V);
		}
		return Sum;
	}

	struct FEntry
	{
		int Which = -1;          // (of the moves asked about; below 0: none)
		double At = 0.0;          // where to begin in it (seconds)
		double Score = 1e30;
	};

	// Which of these recordings fits the feet best, and from where in it. Each can be begun anywhere from its start until Least seconds before the
	// feet leave the ground (its first blow); waiting for that costs a little, or a jump would come late.
	inline FEntry Begin(const std::vector<const SunsetMoves::FMove*>& Among, const FFeet& Now, double Least = 0.05, double Waiting = 0.9)
	{
		FEntry Best;
		for (size_t I = 0; I < Among.size(); ++I)
		{
			const SunsetMoves::FMove* M = Among[I];
			if (!M || M->Frames.empty()) continue;
			const double Off = M->Blows.empty() ? 0.0 : M->Blows.front();
			const double Last = std::fmax(0.0, Off - Least);
			for (double T = 0.0; T <= Last + 1e-9; T += 1.0 / 60.0)
			{
				const double Score = Unlike(Now, FeetIn(*M, T)) + Waiting * (Off - T);
				if (Score < Best.Score) { Best.Score = Score; Best.At = T; Best.Which = int(I); }
			}
		}
		return Best;
	}

	// ... for coming down: each is begun where its feet are In seconds from touching the ground.
	inline FEntry Meet(const std::vector<const SunsetMoves::FMove*>& Among, const FFeet& Now, double In)
	{
		FEntry Best;
		for (size_t I = 0; I < Among.size(); ++I)
		{
			const SunsetMoves::FMove* M = Among[I];
			if (!M || M->Frames.empty()) continue;
			const double Touch = M->Blows.empty() ? 0.0 : M->Blows.front();
			const double T = std::fmax(0.0, Touch - std::fmax(0.0, In));
			const double Score = Unlike(Now, FeetIn(*M, T));
			if (Score < Best.Score) { Best.Score = Score; Best.At = T; Best.Which = int(I); }
		}
		return Best;
	}

	// ------------------------------------------------------------------------------------------------------------------------ coming down

	enum ELands
	{
		Soft,          // on the feet, and on
		Hard,          // deep into the knees first
		Trips,         // a hand down and a few steps to catch oneself
		Rolls,         // over the shoulder and up again
		Drops          // too far: knocked down (or dead)
	};

	// How to come down, by how fast it is going down at the ground (cm a second), how fast along it, and whether someone means to go on (the stick
	// pushed the way they go). Dice: any number, for what may go one way or the other.
	inline ELands LandsHow(double Down, double Along, bool bGoesOn, unsigned Dice)
	{
		if (Down >= 1195.0) return Drops;          // (from seven metres)
		if (bGoesOn && Along > 250.0)
		{
			if (Down >= 880.0) return Rolls;          // (from four)
			if (Down >= 760.0 && Along > 330.0 && (Dice * 2654435761u >> 16) % 2u == 0u) return Trips;
		}
		return Down >= 760.0 ? Hard : Soft;          // (from three)
	}

	// The recordings for it, the best kind first (each a group of names: with L and R, or A for either, behind it).
	inline std::vector<std::string> LandNames(ELands How, double Along)
	{
		const std::string Go = NameOf(GoOf(Along));
		std::vector<std::string> Out;
		if (How == Rolls) Out.push_back("LandRoll");
		if (How == Trips) Out.push_back("LandTrip");
		if (How != Soft) Out.push_back("LandHard_" + Go);
		Out.push_back("Land_" + Go);
		return Out;
	}

	// How long before the feet touch the ground the body begins to come down (seconds): as long as the recording has for it, or all there is.
	inline const double Before = 0.27;

	// How fast the recording goes by, on the way down, for its feet to touch when these do: Left seconds of it, In seconds to go.
	inline double MeetRate(double Left, double In) { return std::fmax(0.55, std::fmin(1.8, std::fmax(0.0, Left) / std::fmax(0.02, In))); }

	// ... and once they are down: as fast as this one runs against how fast the recorded one does.
	inline double GoOnRate(EGo Go, double Speed)
	{
		const double Pace = PaceOf(Go);
		return Pace <= 0.0 ? 1.0 : std::fmax(0.75, std::fmin(1.25, Speed / Pace));
	}

	// How long after the ground is touched (seconds of the recording) it lets go of the body, for their own running to take over: Pushing: someone
	// wants to be off; standing still, it runs to its end.
	inline double KeepsFor(ELands How, EGo Go, bool bPushing)
	{
		if (How == Rolls) return 1.05;
		if (How == Trips) return 0.85;
		if (Go == Stand) return bPushing ? (How == Hard ? 0.42 : 0.10) : 1e9;
		return How == Hard ? 0.45 : 0.30;
	}

	// How far one falls until the end of T seconds (cm), going up at Up now.
	inline double FallenBy(double Up, double Gravity, double T) { return 0.5 * Gravity * T * T - Up * T; }
	// ... and the other way round: how long until one is Down cm lower than now.
	inline double TimeTo(double Down, double Up, double Gravity)
	{
		const double G = std::fmax(1.0, Gravity), In = Up * Up + 2.0 * G * Down;
		return In <= 0.0 ? 0.0 : (Up + std::sqrt(In)) / G;
	}
}
