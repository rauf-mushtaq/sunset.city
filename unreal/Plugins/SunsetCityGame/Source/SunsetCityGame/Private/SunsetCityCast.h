// The game's own people: who they are, what each of them can be, and what they wear for it. No engine in it, so that it can be tried out on its own
// (unreal/Tests/cpp/cast_test.cpp); SunsetCityCast.cpp makes them ready and puts them to work.
//
// Each of them is one of Epic's MetaHumans, made for the game in the people workshop (unreal/tools/workshop/people.txt names the same people), and is
// /Game/MetaHumans/<Name> on a PC that has them. Their bodies are Epic's tall ones, which City Sample's clothes are cut for: so they are dressed out of
// its wardrobe (SunsetCityPeople.cpp: FromWardrobe, Dressed). Without them the police, the clerks and everybody else come from City Sample's crowd.
//
// The same place always has the same person behind its counter: who it is comes from the door's own number.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace SunsetCast
{
	enum EJob { You, Police, Teller, Manager, Jeweller, Shop, Liquor, Diner, Coach, Office, Guard, Folk, NumJobs };

	struct FMember
	{
		const char* Name;          // the folder they are in
		const char* Called;        // what people call them
		bool bMan;
		char Build;                // n, o or u: normal, over- or underweight
		EJob Job;                  // what they are, and what else they can be if need be
		unsigned Also;
		int Work;                  // what they wear for their job, and when they are off: City Sample's outfit times a hundred, and which of its colours
		int Off[3];
	};

	inline constexpr unsigned Bit(EJob J) { return 1u << unsigned(J); }

	// (men: 0 grey suit and tie, 101 shirt and tie, 301 olive roll neck, 302 tan roll neck, 406 grey and 408 dark blazer over a T-shirt, 501 grey, 503 blue
	// and 504 cream jumper with jeans, 606 grey suit without a tie, 707 grey blazer and jeans, 808 dark shirt, 909 pale shirt. women: 0 dark suit, 101 blazer
	// and jeans, 202 shirt and grey trousers, 303 navy suit and roll neck, 404 black roll neck and jeans, 505 dark top and jeans, 606 grey suit, 707 short
	// jacket and brown trousers. Seen in the game, in the street's own light; the others do not go together)
	static const FMember Members[] = {
		{ "Ace_M", "Ace", true, 'n', You, 0u, 503, { 503, 302, 707 } },
		{ "Ace_F", "Sunita", false, 'n', Folk, Bit(Teller) | Bit(Shop), 101, { 404, 707, 101 } },
		{ "Victor", "Victor, police officer", true, 'n', Police, 0u, 101, { 808, 503, 909 } },
		{ "Etta", "Etta, police officer", false, 'n', Police, 0u, 202, { 505, 101, 707 } },
		{ "Cameron", "Cameron, police officer", true, 'n', Police, 0u, 101, { 302, 909, 501 } },
		{ "Vivian", "Vivian, police officer", false, 'n', Police, 0u, 202, { 101, 404, 505 } },
		{ "Kelvin", "Kelvin, from the bank", true, 'u', Teller, Bit(Office), 101, { 909, 503, 302 } },
		{ "Lorenzo", "Lorenzo, the bank's manager", true, 'n', Manager, Bit(Jeweller), 0, { 707, 408, 909 } },
		{ "Grace", "Grace, the jeweller", false, 'u', Jeweller, Bit(Manager), 606, { 303, 101, 202 } },
		{ "Mateo", "Mateo, from the shop", true, 'u', Shop, Bit(Liquor), 909, { 503, 302, 808 } },
		{ "Dominic", "Dominic, the boxing coach", true, 'o', Coach, 0u, 501, { 301, 808, 504 } },
		{ "Celeste", "Celeste, from the diner", false, 'n', Diner, Bit(Shop), 404, { 707, 505, 101 } },
		{ "Jorge", "Jorge, from the liquor store", true, 'o', Liquor, Bit(Shop), 808, { 909, 501, 302 } },
		{ "Tuya", "Tuya, from the office", false, 'u', Office, Bit(Teller), 202, { 303, 505, 101 } },
		{ "Isaiah", "Isaiah, security guard", true, 'n', Guard, Bit(Police), 101, { 301, 808, 408 } },
		{ "Walter", "Walter", true, 'n', Folk, Bit(Manager) | Bit(Office), 0, { 606, 909, 707 } },
		{ "Orlando", "Orlando", true, 'n', Folk, Bit(Police) | Bit(Guard), 101, { 504, 808, 406 } },
		{ "Asha", "Asha", false, 'n', Folk, Bit(Teller) | Bit(Office), 606, { 101, 505, 707 } },
		{ "Omari", "Omari", true, 'n', Folk, Bit(Police) | Bit(Office), 101, { 408, 707, 302 } },
		{ "Zuri", "Zuri", false, 'u', Folk, Bit(Shop) | Bit(Diner), 505, { 707, 404, 101 } },
		{ "Aera", "Aera", false, 'u', Folk, Bit(Diner) | Bit(Jeweller), 404, { 505, 101, 303 } },
		{ "Bruce", "Bruce", true, 'o', Folk, Bit(Coach) | Bit(Guard), 301, { 302, 503, 808 } },
		{ "Ada", "Ada", false, 'n', Folk, Bit(Teller) | Bit(Shop), 202, { 101, 707, 404 } },
		{ "Bo", "Bo", true, 'o', Folk, Bit(Diner) | Bit(Liquor), 808, { 501, 504, 909 } },
		{ "Jelena", "Jelena", false, 'u', Folk, Bit(Shop), 505, { 505, 707, 404 } },
		{ "Mikel", "Mikel", true, 'u', Folk, Bit(Shop) | Bit(Liquor), 503, { 808, 504, 406 } },
		{ "Aoi", "Aoi", true, 'n', Folk, Bit(Jeweller) | Bit(Office), 606, { 707, 301, 909 } },
		{ "Lani", "Lani", false, 'o', Folk, Bit(Teller), 606, { 202, 101, 303 } },
		{ "Sook-ja", "Sook-ja", false, 'u', Folk, 0u, 303, { 303, 606, 202 } },
	};
	static const int NumMembers = int(sizeof(Members) / sizeof(Members[0]));

	// You are Ace, and only Ace. What he has in his wardrobe (the first is what he starts in).
	struct FClothes { int Worn; const char* Called; };
	static const FClothes AceWears[] = {
		{ 503, "Blue jumper and dark jeans" }, { 501, "Grey jumper and black jeans" }, { 504, "Cream jumper and black jeans" }, { 302, "Tan roll neck and dark jeans" },
		{ 301, "Olive roll neck and black jeans" }, { 408, "Dark blazer over a white T-shirt" }, { 406, "Grey blazer over a white T-shirt" }, { 707, "Grey blazer, open shirt, black jeans" },
		{ 808, "Navy shirt and black jeans" }, { 909, "Pale shirt and black jeans" }, { 606, "Grey suit, open shirt" }, { 0, "Grey suit and tie" }, { 101, "Dark shirt and tie" },
	};
	static const int NumClothes = int(sizeof(AceWears) / sizeof(AceWears[0]));
	static const int Ace = 0;          // (the first of Members)

	inline bool CanBe(int Member, EJob Job)
	{
		return Member >= 0 && Member < NumMembers && (Members[Member].Job == Job || (Members[Member].Also & Bit(Job)) != 0u);
	}

	inline int Find(const std::string& Name)
	{
		for (int i = 0; i < NumMembers; ++i) if (Name == Members[i].Name) return i;
		return -1;
	}

	// (police and guards wear a uniform: a shirt with a tie, or a shirt, in one colour)
	inline bool Uniformed(EJob Job) { return Job == Police || Job == Guard; }

	// What they have on for a job (City Sample's outfit times a hundred, and which of its colours): their work clothes, or what they wear when off (Which:
	// the first, the second... again from the beginning after the last).
	inline int OutfitOf(int Member, EJob Job, int Which = 0)
	{
		const FMember& M = Members[Member];
		if (Uniformed(Job)) return M.bMan ? 101 : 202;
		if (Member == Ace) return AceWears[((Which % NumClothes) + NumClothes) % NumClothes].Worn;
		if (Job == Folk) return M.Off[((Which % 3) + 3) % 3];
		return M.Work;
	}

	// ... in the wardrobe's own words.
	inline std::string OrderOf(int Member, int Worn)
	{
		const FMember& M = Members[Member];
		return std::string("Skeleton=") + (M.bMan ? "A" : "B") + ",BodyType=" + (M.Build == 'o' ? "OverWeight" : M.Build == 'u' ? "UnderWeight" : "NormalWeight") + ",OutfitIndex=" + std::to_string(Worn / 100)
			+ ",OutfitMaterialIndex=" + std::to_string(Worn % 100);
	}

	// (from 0 to 1, the same for the same two numbers)
	inline double Draw(std::uint32_t Seed, int Member)
	{
		std::uint32_t H = Seed * 2654435761u + std::uint32_t(Member + 1) * 2246822519u + 11u;
		H ^= H >> 15; H *= 3266489917u; H ^= H >> 13; H *= 668265263u; H ^= H >> 16;
		return double(H % 10007u) / 10006.0;
	}

	// Who does a job somewhere: of those who are There (on this PC) and not Taken (busy already, or you), one whose job it is before one who only
	// helps out, always the same for the same Seed. -1: nobody.
	inline int Pick(EJob Job, std::uint32_t Seed, const std::vector<bool>& There, const std::vector<bool>& Taken)
	{
		int Best = -1;
		double By = -1.0;
		for (int i = 0; i < NumMembers; ++i)
		{
			if (!CanBe(i, Job) || (size_t(i) < Taken.size() && Taken[size_t(i)]) || size_t(i) >= There.size() || !There[size_t(i)]) continue;
			// (somebody's own job counts for something, not for everything: not the same face in every shop)
			const double Score = Draw(Seed, i) + (Members[i].Job == Job ? (Uniformed(Job) ? 1.0 : 0.35) : 0.0);
			if (Score > By) { By = Score; Best = i; }
		}
		return Best;
	}

	// The order in which they are made ready as the game starts: you, two of the police, then who stands behind a counter, then everybody else.
	inline std::vector<int> Order()
	{
		std::vector<int> Out;
		for (int Round = 0; Round < 4; ++Round)
			for (int i = 0; i < NumMembers; ++i)
			{
				const EJob J = Members[i].Job;
				const int Its = J == You ? 0 : J == Police ? (i < 4 ? 1 : 2) : J == Folk ? 3 : 2;          // (i < 4: Victor and Etta)
				if (Its == Round) Out.push_back(i);
			}
		return Out;
	}

	// Which job a kind of room has behind its counter (InteriorData's names).
	inline EJob JobIn(const std::string& Room)
	{
		return Room == "bank" ? Teller : Room == "jeweller" ? Jeweller : Room == "shop" ? Shop : Room == "liquor" ? Liquor : Room == "diner" ? Diner : Room == "gym" ? Coach : Room == "office" ? Office : Folk;
	}
}
