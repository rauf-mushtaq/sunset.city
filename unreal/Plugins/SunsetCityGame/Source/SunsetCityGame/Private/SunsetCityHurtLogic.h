// What being hurt does to someone, and what they do about it. No engine in it, so that it can be tried out on its own
// (unreal/Tests/cpp/hurt_test.cpp); SunsetCityHurt.cpp and SunsetCityFight.cpp do it to the people in the game.
//
// Who is hit by what, how hard and from which side says what their body does: a flinch over whatever they were doing; knocked off their feet, as
// someone recorded falling; limp at once and thrown (a car, an explosion); or a death that begins on their feet and ends limp on the road. Whoever
// lives gets up again, off their back or off their face. Then they hit back, or run, or cower: the same person always the same.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace SunsetHurt
{
	enum EHow { Shot, Fist, Foot, Blade, Blast, Car, Drop, NumHow };
	enum ESide { Front, Back, Left, Right };
	enum EDoes
	{
		Flinches,          // a jolt over whatever they do
		Falls,             // a recorded fall, down to the ground
		Folds,             // a recorded death or fold on their feet, which goes limp part of the way
		Limps              // limp at once
	};

	// Which side a hit comes from, by the way it pushes them (Fwd: the way they face, Rgt: to their right).
	inline ESide SideOf(double Fwd, double Rgt)
	{
		if (std::fabs(Fwd) >= std::fabs(Rgt)) return Fwd <= 0.0 ? Front : Back;
		return Rgt <= 0.0 ? Right : Left;
	}
	inline const char* NameOf(ESide Side) { return Side == Front ? "Front" : Side == Back ? "Back" : Side == Left ? "Left" : "Right"; }

	// A number from 0 to 1 from a dice throw, a different one for each Use of the same throw.
	inline double Roll(unsigned Dice, unsigned Use)
	{
		unsigned H = Dice * 2654435761u + Use * 40503u + 17u;
		H ^= H >> 15; H *= 2246822519u; H ^= H >> 13; H *= 3266489917u; H ^= H >> 16;
		return double(H % 10007u) / 10006.0;
	}

	struct FHit
	{
		EHow How;
		ESide Side;
		double Damage;          // (all of the last moment's: a shotgun's pellets come one by one)
		double Health;          // what they had before it
		double Speed;           // how fast it throws them (cm a second)
		double High;            // where it lands: 0 their feet, 1 the top of their head
		bool bDown;             // they are on the ground already
		unsigned Dice;
		FHit() : How(Shot), Side(Front), Damage(10.0), Health(100.0), Speed(0.0), High(0.7), bDown(false), Dice(0) {}
	};

	struct FWhat
	{
		EDoes Does;
		std::vector<std::string> Try;          // groups of moves (the part of their names before "_") or whole names, the best first
		double LimpAt;                          // how far into the move the body goes limp (seconds; below 0: not at all)
		double Lies;                            // how long they lie still before they get up
		bool bDies, bRises;
		FWhat() : Does(Flinches), LimpAt(-1.0), Lies(1.0), bDies(false), bRises(true) {}
	};

	// The jolts for a hit: from Epic's motion capture where it is there, by the side and how hard; else the game's own, by where it lands.
	inline void Jolts(const FHit& H, std::vector<std::string>& Out)
	{
		const std::string Side = NameOf(H.Side);
		const bool bHard = H.Damage >= 55.0, bMiddle = H.Damage >= (H.How == Fist ? 24.0 : 30.0);
		if (H.How == Fist && H.High > 0.78 && Roll(H.Dice, 1) < 0.5) Out.push_back("Hit_Head");
		if (H.How == Blade && H.High < 0.75) Out.push_back("Hit_Gut");
		if (bHard && H.Side == Front) Out.push_back("ReactFrontHvy");
		if (bHard || bMiddle) Out.push_back("React" + Side + "Med");
		Out.push_back("React" + Side + "Lgt");
		if (H.High > 0.82) Out.push_back("Hit_Head");
		if (H.Side == Right) Out.push_back("Hit_Right");
		if (H.Side == Left) Out.push_back("Hit_Left");
		Out.push_back(H.High < 0.58 ? "Hit_Gut" : "Hit_Chest");
	}

	inline FWhat WhatOf(const FHit& H)
	{
		FWhat W;
		const double After = H.Health - H.Damage;
		const std::string Side = NameOf(H.Side);
		W.bDies = After <= 0.0;
		W.bRises = !W.bDies;
		const auto Fold = [&](double Least, double More)
		{
			// (on their feet still as it begins; the road does the rest)
			W.Does = Folds;
			W.Try = { "Die" + Side, H.Side == Front ? "Fall" : "" };
			if (W.Try.back().empty()) W.Try.pop_back();
			W.LimpAt = Least + More * Roll(H.Dice, 2);
		};
		const auto Fall = [&](double LimpAt)
		{
			W.Does = Falls;
			if (Roll(H.Dice, 3) < 0.6) W.Try = { "Fall_Back", "Fall_Slip" };
			else W.Try = { "Fall_Slip", "Fall_Back" };
			W.LimpAt = LimpAt;
		};
		const auto Limp = [&]() { W.Does = Limps; W.LimpAt = 0.0; };

		if (H.bDown) { Limp(); W.Lies = 1.2 + 1.2 * Roll(H.Dice, 4); return W; }
		switch (H.How)
		{
		case Blast:
			W.Lies = 1.4 + 1.6 * Roll(H.Dice, 4);
			if (W.bDies || H.Speed >= 780.0) Limp();
			else if (H.Side == Front && H.Speed >= 620.0) Fall(-1.0);
			else if (H.Speed >= 620.0) Fold(0.2, 0.15);
			else Jolts(H, W.Try);
			break;
		case Car:
			W.Lies = 1.1 + 1.6 * Roll(H.Dice, 4);
			if (W.bDies || H.Speed >= 300.0) Limp();
			else if (H.Side == Front) Fall(-1.0);
			else Fold(0.2, 0.15);
			break;
		case Drop:
			W.Lies = 0.7 + 0.8 * Roll(H.Dice, 4);
			if (W.bDies) Limp();
			else if (H.Damage >= 20.0) { Fall(-1.0); W.Try = { "Fall_Slip", "Fall_Back" }; }
			else Jolts(H, W.Try);
			break;
		case Shot:
			W.Lies = 1.0 + 1.4 * Roll(H.Dice, 4);
			if (W.bDies)
			{
				if (H.High > 0.86) Limp();                             // (in the head: they drop where they stand)
				else if (H.Damage >= 90.0) { Fold(0.06, 0.06); }      // (a shotgun close up, a rifle: off their feet)
				else Fold(0.35, 0.35);
			}
			else if (H.Damage >= 60.0 || (After < 25.0 && H.Damage >= 20.0 && Roll(H.Dice, 5) < 0.5))
			{
				if (H.Side == Front) Fall(-1.0); else Fold(0.3, 0.2);
			}
			else Jolts(H, W.Try);
			break;
		case Blade:
			W.Lies = 1.2 + 1.4 * Roll(H.Dice, 4);
			if (W.bDies) Fold(0.5, 0.3);
			else if (After < 25.0 && Roll(H.Dice, 5) < 0.5) { if (H.Side == Front) Fall(-1.0); else Fold(0.35, 0.2); }
			else Jolts(H, W.Try);
			break;
		default:          // (a fist, a foot)
		{
			const bool bFoot = H.How == Foot;
			W.Lies = 0.6 + 1.0 * Roll(H.Dice, 4);
			if (W.bDies) { if (H.Side == Front) Fall(0.42); else Fold(0.2, 0.15); break; }
			const double Chance = (bFoot ? 0.3 : H.Damage >= 24.0 ? 0.1 : 0.0) + (After < 40.0 ? (bFoot ? 0.35 : 0.25) : 0.0);
			if (Roll(H.Dice, 5) < Chance) { if (H.Side == Front) Fall(-1.0); else Fold(0.25, 0.15); }
			else Jolts(H, W.Try);
			break;
		}
		}
		return W;
	}

	// How much a car does to whoever it hits, by how fast it comes at them (cm a second): a nudge, a knock, or the end of them.
	inline double CarHurts(double Speed)
	{
		if (Speed < 280.0) return 0.0;
		const double Metres = Speed / 100.0;
		return Metres < 5.0 ? 8.0 : Metres < 12.0 ? 8.0 + (Metres - 5.0) * 7.0 : 57.0 + (Metres - 12.0) * 12.0;
	}
	// ... and what it does to their body: along with it, and up over it if it is fast.
	inline double CarThrows(double Speed) { return Speed * 0.92; }
	inline double CarLifts(double Speed) { return std::fmin(420.0, 60.0 + std::fmax(0.0, Speed - 400.0) * 0.28); }

	// A fall from this high (cm), for the player: nothing up to three metres and a half, then more and more, from twelve metres the end.
	inline double DropHurts(double High)
	{
		if (High < 350.0) return 0.0;
		return High >= 1200.0 ? 1000.0 : (High - 350.0) * (High - 350.0) / 7000.0;
	}

	// ------------------------------------------------------------------------------------------------------------------------ what they do about it

	enum EMind { Calm, Fights, Runs, Cowers };

	// Who (a number of their own, always the same) does what, once they have been hurt or threatened: with their fists when it is fists; with bullets
	// and explosions about, nearly everybody runs, and the rest are too frightened to.
	inline EMind MindOf(unsigned Who, EHow How, double Health, bool bYouHaveGun, bool bHasGun)
	{
		if (bHasGun) return Fights;
		const double R = Roll(Who, 11);
		if (How == Fist || How == Foot)
		{
			if (bYouHaveGun) return R < 0.12 ? Fights : R < 0.75 ? Runs : Cowers;
			if (Health < 22.0) return R < 0.25 ? Fights : R < 0.8 ? Runs : Cowers;
			return R < 0.55 ? Fights : R < 0.87 ? Runs : Cowers;
		}
		return R < 0.05 && !bYouHaveGun ? Fights : R < 0.78 ? Runs : Cowers;
	}

	// A blow comes at someone who is ready for it (their guard is up and they see it): what they do.
	enum EAnswer { Takes, Blocks, Dodges };
	inline EAnswer AnswerTo(unsigned Dice, bool bReady, double Health, bool bFoot)
	{
		if (!bReady) return Takes;
		const double R = Roll(Dice, 21), Good = Health > 50.0 ? 1.0 : 0.6;
		const double Block = 0.30 * Good, Dodge = (bFoot ? 0.10 : 0.18) * Good;
		return R < Block ? Blocks : R < Block + Dodge ? Dodges : Takes;
	}

	// How long someone waits before they swing again (seconds): longer when they are hurt.
	inline double NextSwing(unsigned Dice, double Health) { return 0.55 + 1.1 * Roll(Dice, 31) + (Health < 40.0 ? 0.5 : 0.0); }

	// Which blow, by how far away the other one is (cm, middle to middle) and how far each reaches: the ones that need the least shuffling to land,
	// one of them by the dice, and not the last one again if there is another.
	inline int PickBlow(const std::vector<double>& Reach, double Away, int Last, unsigned Dice)
	{
		int Best = -1;
		double BestScore = 1e30;
		for (size_t I = 0; I < Reach.size(); ++I)
		{
			const double Off = Away - Reach[I];
			const double Score = std::fabs(Off < 0.0 ? Off * 0.9 : Off) + 30.0 * Roll(Dice + unsigned(I) * 977u, 41) + (int(I) == Last && Reach.size() > 1 ? 60.0 : 0.0);
			if (Score < BestScore) { BestScore = Score; Best = int(I); }
		}
		return Best;
	}

	// Whether a blow that reaches Reach cm ahead lands on someone Away cm off and Turned degrees from straight ahead (Wide: how thick they are).
	inline bool Lands(double Reach, double Away, double Turned, double Wide = 34.0) { return Away <= Reach + Wide && std::fabs(Turned) < 55.0; }
}
