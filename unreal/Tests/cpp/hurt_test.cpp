// What being hurt does to someone, and what they do about it (SunsetCityHurtLogic.h), tried out without the engine.
//   g++ -std=c++17 -O1 -Wall -Wextra -Wshadow -Wconversion -Werror hurt_test.cpp -o hurt_test && ./hurt_test [the names of the moves there are ...]
// With the names of the plugin's own moves behind it, it also checks that there is always one of them for a jolt and for a fall (Epic's are only there
// on a PC that has the Lyra sample).
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityHurtLogic.h"

#include <cstdio>
#include <set>

using namespace SunsetHurt;

static int Failed = 0;
static void Check(const char* What, bool bOk, const std::string& Detail = std::string())
{
	std::printf("  %s  %s%s%s\n", bOk ? "ok  " : "FAIL", What, bOk || Detail.empty() ? "" : ": ", bOk ? "" : Detail.c_str());
	if (!bOk) ++Failed;
}

static std::string Show(const FHit& H, const FWhat& W)
{
	std::string S = "how " + std::to_string(int(H.How)) + ", from " + NameOf(H.Side) + ", damage " + std::to_string(int(H.Damage)) + " of " + std::to_string(int(H.Health))
		+ ", speed " + std::to_string(int(H.Speed)) + ", high " + std::to_string(H.High) + " -> does " + std::to_string(int(W.Does)) + ", tries";
	for (const std::string& T : W.Try) S += " " + T;
	return S;
}

int main(int Num, char** Args)
{
	std::set<std::string> Names;
	for (int I = 1; I < Num; ++I)
	{
		std::string N = Args[I];
		if (N.size() > 4 && N.substr(N.size() - 4) == ".txt") N.resize(N.size() - 4);
		Names.insert(N);
		Names.insert(N.substr(0, N.find('_')));
	}

	std::printf("which side\n");
	Check("pushed back: it came from the front", SideOf(-1.0, 0.2) == Front);
	Check("pushed forward: it came from behind", SideOf(1.0, -0.2) == Back);
	Check("pushed to the right: it came from the left", SideOf(0.1, 1.0) == Left);
	Check("pushed to the left: it came from the right", SideOf(-0.1, -1.0) == Right);

	std::printf("what a hit does\n");
	{
		std::string DeadRises, AliveDies, DeadFlinches, NoMove, NoOwn, LimpLate, Rubbish;
		int Does[4] = { 0, 0, 0, 0 };
		for (int How = 0; How < NumHow; ++How) for (int Side = 0; Side < 4; ++Side) for (int D = 4; D <= 160; D += 12) for (int L = 10; L <= 100; L += 18)
			for (int Speed = 0; Speed <= 1600; Speed += 200) for (int High = 0; High <= 10; High += 2) for (unsigned Dice = 0; Dice < 6; ++Dice) for (int Down = 0; Down < 2; ++Down)
		{
			FHit H;
			H.How = EHow(How); H.Side = ESide(Side); H.Damage = D; H.Health = L; H.Speed = Speed; H.High = High / 10.0; H.Dice = Dice * 7919u; H.bDown = Down != 0;
			const FWhat W = WhatOf(H);
			++Does[W.Does];
			if (W.bDies == W.bRises) (W.bDies ? DeadRises : AliveDies) = Show(H, W);
			if ((L - D <= 0) != W.bDies) AliveDies = Show(H, W);
			if (W.bDies && W.Does == Flinches) DeadFlinches = Show(H, W);
			if (W.Does != Limps && W.Try.empty()) NoMove = Show(H, W);
			if (!Names.empty() && (W.Does == Flinches || W.Does == Falls))
			{
				bool bOwn = false;
				for (const std::string& T : W.Try) bOwn = bOwn || Names.count(T) > 0;
				if (!bOwn) NoOwn = Show(H, W);
			}
			if (W.Does == Folds && (W.LimpAt < 0.0 || W.LimpAt > 0.9)) LimpLate = Show(H, W);          // (Epic's deaths end on their feet: the road has to take over before that)
			if (W.bRises && (W.Lies < 0.3 || W.Lies > 4.0)) Rubbish = Show(H, W);
		}
		Check("the dead stay down", DeadRises.empty(), DeadRises);
		Check("whoever has some life left gets up again", AliveDies.empty(), AliveDies);
		Check("nobody dies of a flinch", DeadFlinches.empty(), DeadFlinches);
		Check("there is always a move to try, or they go limp", NoMove.empty(), NoMove);
		Check("... and one of the game's own for every jolt and every fall", NoOwn.empty(), NoOwn);
		Check("a death that begins on their feet goes limp before it ends", LimpLate.empty(), LimpLate);
		Check("they lie there for a moment, not for ages", Rubbish.empty(), Rubbish);
		Check("all four kinds of thing happen", Does[0] > 0 && Does[1] > 0 && Does[2] > 0 && Does[3] > 0);
	}
	{
		FHit H;
		H.How = Shot; H.Damage = 34.0; H.Health = 100.0; H.High = 0.7;
		Check("one bullet of a pistol makes them flinch", WhatOf(H).Does == Flinches);
		H.Health = 30.0; H.High = 0.95;
		Check("shot dead through the head, they drop where they stand", WhatOf(H).Does == Limps);
		H.High = 0.7;
		Check("shot dead through the body, they fold up first", WhatOf(H).Does == Folds);
		H.How = Blast; H.Damage = 40.0; H.Health = 100.0; H.Speed = 900.0;
		Check("a near explosion throws them", WhatOf(H).Does == Limps);
		H.How = Car; H.Damage = 30.0; H.Speed = 900.0;
		Check("a car throws them", WhatOf(H).Does == Limps);
		H.How = Fist; H.Damage = 14.0; H.Speed = 0.0;
		int Fell = 0, Boots = 0;
		for (unsigned Dice = 0; Dice < 1000; ++Dice) { H.Dice = Dice; H.How = Fist; Fell += WhatOf(H).Does != Flinches; H.How = Foot; Boots += WhatOf(H).Does != Flinches; }
		Check("a punch does not knock a fresh one down, a kick sometimes does", Fell == 0 && Boots > 200 && Boots < 420, std::to_string(Fell) + ", " + std::to_string(Boots) + " of 1000");
	}

	std::printf("cars and drops\n");
	{
		double Last = 0.0, Drop = 0.0;
		bool bGrows = true, bStep = true;
		for (double V = 0.0; V <= 4000.0; V += 10.0) { const double H = CarHurts(V); bGrows = bGrows && H >= Last; if (V > 290.0) bStep = bStep && H - Last < 3.0; Last = H; }
		Check("the faster the car, the worse, without a jump in it", bGrows && bStep);
		Check("a car at walking pace does nothing, one at 30 km/h hurts, one at 60 km/h kills", CarHurts(150.0) == 0.0 && CarHurts(833.0) > 20.0 && CarHurts(833.0) < 60.0 && CarHurts(1667.0) >= 100.0,
			std::to_string(CarHurts(833.0)) + ", " + std::to_string(CarHurts(1667.0)));
		bGrows = true;
		for (double Z = 0.0; Z <= 2000.0; Z += 10.0) { const double H = DropHurts(Z); bGrows = bGrows && H >= Drop; Drop = H; }
		Check("off a wall is nothing, off a roof is the end", bGrows && DropHurts(300.0) == 0.0 && DropHurts(700.0) > 5.0 && DropHurts(700.0) < 40.0 && DropHurts(1250.0) >= 100.0, std::to_string(DropHurts(700.0)));
	}

	std::printf("what they do about it\n");
	{
		int Fist1[4] = { 0, 0, 0, 0 }, Shot1[4] = { 0, 0, 0, 0 };
		bool bSame = true, bArmed = true;
		for (unsigned Who = 0; Who < 4000; ++Who)
		{
			const EMind A = MindOf(Who, Fist, 80.0, false, false), B = MindOf(Who, Shot, 80.0, true, false);
			bSame = bSame && A == MindOf(Who, Fist, 80.0, false, false);
			bArmed = bArmed && MindOf(Who, EHow(Who % 7u), 50.0, true, true) == Fights;
			++Fist1[A]; ++Shot1[B];
		}
		Check("the same person always does the same", bSame);
		Check("whoever has a gun fights", bArmed);
		Check("hit with a fist, about half of them hit back, the others run or cower", Fist1[Fights] > 1800 && Fist1[Fights] < 2600 && Fist1[Runs] > 800 && Fist1[Cowers] > 250,
			std::to_string(Fist1[Fights]) + ", " + std::to_string(Fist1[Runs]) + ", " + std::to_string(Fist1[Cowers]));
		Check("shot at, nearly all of them run", Shot1[Fights] < 80 && Shot1[Runs] > 2600 && Shot1[Cowers] > 400,
			std::to_string(Shot1[Fights]) + ", " + std::to_string(Shot1[Runs]) + ", " + std::to_string(Shot1[Cowers]));
	}
	{
		int Did[3] = { 0, 0, 0 };
		bool bUnready = true, bWaits = true;
		for (unsigned Dice = 0; Dice < 4000; ++Dice)
		{
			bUnready = bUnready && AnswerTo(Dice, false, 100.0, false) == Takes;
			++Did[AnswerTo(Dice, true, 100.0, false)];
			const double W = NextSwing(Dice, Dice % 2 ? 100.0 : 20.0);
			bWaits = bWaits && W > 0.5 && W < 2.3;
		}
		Check("nobody blocks what they do not see coming", bUnready);
		Check("ready for it, they block some, dodge some and take the rest", Did[Blocks] > 900 && Did[Dodges] > 500 && Did[Takes] > 1500,
			std::to_string(Did[Blocks]) + ", " + std::to_string(Did[Dodges]) + ", " + std::to_string(Did[Takes]));
		Check("half a second to two seconds between their blows", bWaits);
	}
	{
		const std::vector<double> Reach = { 68.0, 80.0, 74.0, 122.0, 134.0, 146.0 };
		std::set<int> Near, Far;
		bool bTwice = false;
		for (unsigned Dice = 0; Dice < 400; ++Dice)
		{
			const int N = PickBlow(Reach, 75.0, 1, Dice * 131u), F = PickBlow(Reach, 140.0, 4, Dice * 131u);
			Near.insert(N); Far.insert(F);
			bTwice = bTwice || N == 1 || F == 4;
		}
		bool bNear = true, bFar = true;
		for (const int I : Near) bNear = bNear && I <= 3;
		for (const int I : Far) bFar = bFar && I >= 3;
		Check("close up they punch, further off they kick", bNear && bFar);
		Check("not twice the same one after the other", !bTwice);
		Check("... and not always the same two", Near.size() >= 2 && Far.size() >= 2);
		Check("with one blow only, it is that one", PickBlow({ 70.0 }, 300.0, 0, 5u) == 0 && PickBlow({}, 80.0, -1, 5u) == -1);
		Check("a blow lands in front and in reach, not past the end of the arm or behind", Lands(70.0, 100.0, 20.0) && !Lands(70.0, 110.0, 0.0) && !Lands(70.0, 60.0, 90.0));
	}

	std::printf(Failed ? "%d FAILED\n" : "all passed\n", Failed);
	return Failed;
}
