// What makes up an honest life, and is kept between games: the bank account and what is owed, pay checks not yet paid in, the jobs, what you own and
// wear, and how each place you have been in remembers you. No Unreal in here: unreal/Tests/cpp/life_test.cpp tries it.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace SunsetLife
{
	const int MaxSpare[6] = { 0, -1, 600, 120, 12, 0 }, MaxGrenades = 20;          // (how many rounds for each gun, and grenades, you can carry; -1: no end of them)

	enum EJob : int { NoWork = 0, ShopWork = 1, DinerWork = 2, CourierWork = 3, NumWork = 4 };          // (as src/talk.js numbers them)

	struct FCheck { long long Amount = 0; std::string From; };

	// A shop, a bank... by the 40 m square its door is in.
	struct FPlace { int X = 0, Y = 0, Been = 0; bool bRobbed = false, bTipped = false; };

	struct FLife
	{
		bool bAccount = false, bTrust = false;
		long long Bank = 0, Debt = 0;
		std::vector<FCheck> Checks;
		int Work = NoWork;                          // the job you have
		int Shifts[NumWork] = {};
		bool bFired[NumWork] = {};
		int Watch = 0, Ring = 0;
		std::vector<FPlace> Places;                 // (the one you were in last, last)

		long long CheckSum() const { long long S = 0; for (const FCheck& C : Checks) S += C.Amount; return S; }

		FPlace& PlaceAt(int X, int Y)
		{
			for (size_t i = 0; i < Places.size(); ++i)
			{
				if (Places[i].X != X || Places[i].Y != Y) continue;
				const FPlace P = Places[i];
				Places.erase(Places.begin() + long(i));
				Places.push_back(P);
				return Places.back();
			}
			if (Places.size() >= 60) Places.erase(Places.begin());
			FPlace P;
			P.X = X;
			P.Y = Y;
			Places.push_back(P);
			return Places.back();
		}
		const FPlace* Known(int X, int Y) const { for (const FPlace& P : Places) if (P.X == X && P.Y == Y) return &P; return nullptr; }
	};

	// Money over the counter. Amount 0: all there is. What was moved is given back (0: none).
	inline long long PayIn(FLife& L, long long& Cash, long long Amount)
	{
		if (!L.bAccount) return 0;
		const long long N = Amount <= 0 || Amount > Cash ? Cash : Amount;
		if (N <= 0) return 0;
		Cash -= N;
		L.Bank += N;
		return N;
	}
	inline long long TakeOut(FLife& L, long long& Cash, long long Amount)
	{
		if (!L.bAccount) return 0;
		const long long N = Amount <= 0 || Amount > L.Bank ? L.Bank : Amount;
		if (N <= 0) return 0;
		L.Bank -= N;
		Cash += N;
		return N;
	}
	inline long long PayInChecks(FLife& L)
	{
		if (!L.bAccount) return 0;
		const long long N = L.CheckSum();
		L.Checks.clear();
		L.Bank += N;
		return N;
	}
	inline bool OpenAccount(FLife& L, long long& Cash, long long First)
	{
		if (L.bAccount || Cash < First) return false;
		L.bAccount = true;
		Cash -= First;
		L.Bank += First;
		return true;
	}
	// A loan: into the account, and ten percent on top to pay back. One at a time.
	inline bool Borrow(FLife& L, long long Amount)
	{
		if (!L.bAccount || L.Debt > 0 || Amount <= 0) return false;
		L.Bank += Amount;
		L.Debt = Amount + Amount / 10;
		return true;
	}
	// Paid back out of your pocket first, then out of the account. Amount 0: all of it.
	inline long long Repay(FLife& L, long long& Cash, long long Amount)
	{
		long long Want = Amount <= 0 || Amount > L.Debt ? L.Debt : Amount;
		if (Want > Cash + L.Bank) { if (Amount > 0) return 0; Want = Cash + L.Bank; }
		if (Want <= 0) return 0;
		const long long Pocket = Want < Cash ? Want : Cash;
		Cash -= Pocket;
		L.Bank -= Want - Pocket;
		L.Debt -= Want;
		return Want;
	}

	// What a shift pays: what the job pays, a tenth more for every two shifts done (up to as much again), and less for a poor one. Good: 0 to 1.
	inline long long Wages(long long Pay, int Done, float Good)
	{
		const int Rises = Done / 2 > 10 ? 10 : Done / 2;
		const double Share = 0.5 + 0.5 * double(Good < 0.f ? 0.f : Good > 1.f ? 1.f : Good);
		return (long long)(double(Pay) * (1.0 + 0.1 * Rises) * Share + 0.5);
	}

	// All of it as one line of text for the save file, and back. Read says false, and changes nothing, if it is not one.
	inline std::string Write(const FLife& L)
	{
		std::string S = "1";
		auto Add = [&S](long long N) { char B[32]; std::snprintf(B, sizeof B, " %lld", N); S += B; };
		Add(L.bAccount ? 1 : 0); Add(L.bTrust ? 1 : 0); Add(L.Bank); Add(L.Debt); Add(L.Work); Add(L.Watch); Add(L.Ring);
		for (int i = 1; i < NumWork; ++i) { Add(L.Shifts[i]); Add(L.bFired[i] ? 1 : 0); }
		Add((long long)L.Checks.size());
		for (const FCheck& C : L.Checks) { Add(C.Amount); S += ' '; for (char Ch : C.From) S += Ch == ' ' ? '_' : Ch; if (C.From.empty()) S += '-'; }
		Add((long long)L.Places.size());
		for (const FPlace& P : L.Places) { Add(P.X); Add(P.Y); Add(P.Been); Add((P.bRobbed ? 1 : 0) + (P.bTipped ? 2 : 0)); }
		return S;
	}
	inline bool Read(const std::string& S, FLife& Out)
	{
		std::vector<std::string> W;
		std::string Now;
		for (const char Ch : S + " ") { if (Ch == ' ') { if (!Now.empty()) W.push_back(Now); Now.clear(); } else Now += Ch; }
		size_t At = 0;
		bool bOk = true;
		auto Word = [&]() -> std::string { if (At < W.size()) return W[At++]; bOk = false; return std::string(); };
		auto Num = [&]() -> long long
		{
			const std::string T = Word();
			char* End = nullptr;
			const long long N = std::strtoll(T.c_str(), &End, 10);
			if (T.empty() || !End || *End) bOk = false;
			return N;
		};
		auto Within = [](long long N, long long Lo, long long Hi) { return N < Lo ? Lo : N > Hi ? Hi : N; };
		const long long Most = 1000000000000000LL;
		if (Num() != 1) return false;
		FLife L;
		L.bAccount = Num() == 1; L.bTrust = Num() == 1;
		L.Bank = Within(Num(), 0, Most); L.Debt = Within(Num(), 0, Most);
		L.Work = int(Within(Num(), 0, NumWork - 1)); L.Watch = int(Within(Num(), 0, 9)); L.Ring = int(Within(Num(), 0, 9));
		for (int i = 1; i < NumWork; ++i) { L.Shifts[i] = int(Within(Num(), 0, 1000000)); L.bFired[i] = Num() == 1; }
		const long long NumChecks = Num();
		for (long long i = 0; bOk && i < NumChecks && i < 200; ++i)
		{
			FCheck C;
			C.Amount = Within(Num(), 0, Most);
			C.From = Word();
			for (char& Ch : C.From) if (Ch == '_') Ch = ' ';
			if (C.From == "-") C.From.clear();
			L.Checks.push_back(C);
		}
		const long long NumPlaces = Num();
		for (long long i = 0; bOk && i < NumPlaces && i < 200; ++i)
		{
			FPlace P;
			P.X = int(Within(Num(), -100000000, 100000000)); P.Y = int(Within(Num(), -100000000, 100000000)); P.Been = int(Within(Num(), 0, 1000000));
			const long long Bits = Num();
			P.bRobbed = (Bits & 1) != 0; P.bTipped = (Bits & 2) != 0;
			L.Places.push_back(P);
		}
		if (!bOk) return false;
		Out = L;
		return true;
	}
}
