// How a conversation goes (SunsetCityTalkData.h has the words): which of its beginnings fits, which line is said, what can be answered and what it
// costs. No Unreal in here: unreal/Tests/cpp/talk_test.cpp tries every word of it.
#pragma once

#include "SunsetCityTalkData.h"

#include <vector>

namespace SunsetTalk
{
	using namespace SunsetTalkData;

	// What is so at the moment, as the conversations ask about it.
	struct FFacts
	{
		long long V[NumFacts] = {};
		long long& operator[](int Fact) { return V[Fact]; }
		long long operator[](int Fact) const { return V[Fact]; }
	};

	inline bool Holds(int When, int Whens, const FFacts& F)
	{
		for (int i = When; i < When + Whens; ++i)
		{
			const FWhen& W = AllWhens[i];
			const long long V = F[W.Fact], N = W.N;
			const bool bIs = W.Op == 'g' ? V >= N : W.Op == 'l' ? V <= N : W.Op == '>' ? V > N : W.Op == '<' ? V < N : V == N;
			if (!bIs) return false;
		}
		return true;
	}

	inline int Find(const char* Id)
	{
		for (int i = 0; i < NumTalks; ++i)
		{
			const char* A = Talks[i].Id;
			const char* B = Id;
			while (*A && *A == *B) { ++A; ++B; }
			if (*A == *B) return i;
		}
		return -1;
	}

	// Where a conversation starts, as things are.
	inline int Opening(const FTalk& T, const FFacts& F)
	{
		for (int i = T.Open; i < T.Open + T.Opens; ++i) if (Holds(AllOpens[i].When, AllOpens[i].Whens, F)) return AllOpens[i].Part;
		return -1;
	}

	// One of these lines (Dice, 0 to 1, says which): those that are only said at a time like this come first, two times in three; and never the one
	// said last (Last), if there is another. -1: none of them fits.
	inline int PickLine(int First, int Count, const FFacts& F, int Last, float Dice)
	{
		std::vector<int> Own, Any;
		for (int i = First; i < First + Count; ++i)
		{
			if (!Holds(Lines[i].When, Lines[i].Whens, F)) continue;
			(Lines[i].Whens > 0 ? Own : Any).push_back(i);
		}
		Dice = Dice < 0.f ? 0.f : Dice > 0.9999f ? 0.9999f : Dice;
		const bool bOwn = !Own.empty() && (Any.empty() || Dice < 0.667f);
		std::vector<int>& From = bOwn ? Own : Any;
		const float D = Own.empty() || Any.empty() ? Dice : bOwn ? Dice / 0.667f : (Dice - 0.667f) / 0.333f;
		if (From.size() > 1) for (size_t i = 0; i < From.size(); ++i) if (From[i] == Last) { From.erase(From.begin() + long(i)); break; }
		if (From.empty()) return -1;
		size_t At = size_t(D * float(From.size()));
		if (At >= From.size()) At = From.size() - 1;
		return From[At];
	}

	// What can be answered now.
	inline void Offered(int Ask, const FFacts& F, std::vector<int>& Out)
	{
		Out.clear();
		if (Ask < 0) return;
		for (int i = Asks[Ask].Choice; i < Asks[Ask].Choice + Asks[Ask].Choices; ++i) if (Holds(Choices[i].When, Choices[i].Whens, F)) Out.push_back(i);
	}

	// What it costs, in money in hand (0: nothing).
	inline long long Price(const FChoice& C)
	{
		switch (C.Act)
		{
		case ActBuy: return Goods[C.Arg].Price;
		case ActOpen: case ActSorry: case ActTip: case ActLesson: return C.Arg;
		default: return 0;
		}
	}

	// How long a line takes to say, when there is no recording of it to go by: seconds.
	inline float SayingTime(const char* Text)
	{
		int Letters = 0, Stops = 0;
		for (const char* P = Text; *P; ++P) { ++Letters; if (*P == '.' || *P == '?' || *P == '!') ++Stops; }
		return 0.55f + 0.052f * float(Letters) + 0.22f * float(Stops);
	}
}
