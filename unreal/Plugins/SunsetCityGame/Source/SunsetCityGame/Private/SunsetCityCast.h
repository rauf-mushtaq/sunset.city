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
		int Work;                  // City Sample's outfit for their job (each in the colours that have the same number), and for when they are off
		int Off[3];
	};

	inline constexpr unsigned Bit(EJob J) { return 1u << unsigned(J); }

	// (men: 0 grey suit and tie, 1 shirt and tie, 3 dark roll neck, 4 blazer over a T-shirt, 5 grey jumper and jeans, 6 grey suit without a tie, 7 grey
	// blazer and jeans, 8 dark shirt, 9 pale shirt, 10 blue jumper and jeans. women: 0 dark suit, 1 blazer and jeans, 2 shirt and grey trousers, 3 navy suit
	// and roll neck, 4 black roll neck and jeans, 5 dark top and jeans, 6 grey suit, 7 short jacket and brown trousers)
	static const FMember Members[] = {
		{ "Ace_M", "Ace", true, 'n', You, 0u, 5, { 5, 3, 7 } },
		{ "Ace_F", "Sunita", false, 'n', Folk, Bit(Teller) | Bit(Shop), 1, { 4, 7, 1 } },
		{ "Victor", "Victor, police officer", true, 'n', Police, 0u, 1, { 8, 5, 10 } },
		{ "Etta", "Etta, police officer", false, 'n', Police, 0u, 2, { 5, 1, 7 } },
		{ "Cameron", "Cameron, police officer", true, 'n', Police, 0u, 1, { 10, 9, 5 } },
		{ "Vivian", "Vivian, police officer", false, 'n', Police, 0u, 2, { 1, 4, 5 } },
		{ "Kelvin", "Kelvin, from the bank", true, 'u', Teller, Bit(Office), 1, { 9, 10, 5 } },
		{ "Lorenzo", "Lorenzo, the bank's manager", true, 'n', Manager, Bit(Jeweller), 0, { 7, 4, 9 } },
		{ "Grace", "Grace, the jeweller", false, 'u', Jeweller, Bit(Manager), 6, { 3, 1, 2 } },
		{ "Mateo", "Mateo, from the shop", true, 'u', Shop, Bit(Liquor), 9, { 5, 10, 8 } },
		{ "Dominic", "Dominic, the boxing coach", true, 'o', Coach, 0u, 5, { 10, 3, 8 } },
		{ "Celeste", "Celeste, from the diner", false, 'n', Diner, Bit(Shop), 4, { 7, 5, 1 } },
		{ "Jorge", "Jorge, from the liquor store", true, 'o', Liquor, Bit(Shop), 8, { 9, 5, 10 } },
		{ "Tuya", "Tuya, from the office", false, 'u', Office, Bit(Teller), 2, { 3, 5, 1 } },
		{ "Isaiah", "Isaiah, security guard", true, 'n', Guard, Bit(Police), 1, { 3, 8, 4 } },
		{ "Walter", "Walter", true, 'n', Folk, Bit(Manager) | Bit(Office), 0, { 6, 9, 7 } },
		{ "Orlando", "Orlando", true, 'n', Folk, Bit(Police) | Bit(Guard), 1, { 10, 8, 4 } },
		{ "Asha", "Asha", false, 'n', Folk, Bit(Teller) | Bit(Office), 6, { 1, 5, 7 } },
		{ "Omari", "Omari", true, 'n', Folk, Bit(Police) | Bit(Office), 1, { 4, 7, 3 } },
		{ "Zuri", "Zuri", false, 'u', Folk, Bit(Shop) | Bit(Diner), 5, { 7, 4, 1 } },
		{ "Aera", "Aera", false, 'u', Folk, Bit(Diner) | Bit(Jeweller), 4, { 5, 1, 3 } },
		{ "Bruce", "Bruce", true, 'o', Folk, Bit(Coach) | Bit(Guard), 3, { 3, 10, 8 } },
		{ "Ada", "Ada", false, 'n', Folk, Bit(Teller) | Bit(Shop), 2, { 1, 7, 4 } },
		{ "Bo", "Bo", true, 'o', Folk, Bit(Diner) | Bit(Liquor), 8, { 10, 5, 9 } },
		{ "Jelena", "Jelena", false, 'u', Folk, Bit(Shop), 5, { 5, 7, 4 } },
		{ "Mikel", "Mikel", true, 'u', Folk, Bit(Shop) | Bit(Liquor), 10, { 8, 5, 4 } },
		{ "Aoi", "Aoi", true, 'n', Folk, Bit(Jeweller) | Bit(Office), 6, { 7, 3, 9 } },
		{ "Lani", "Lani", false, 'o', Folk, Bit(Teller), 6, { 2, 1, 3 } },
		{ "Sook-ja", "Sook-ja", false, 'u', Folk, 0u, 3, { 3, 6, 2 } },
	};
	static const int NumMembers = int(sizeof(Members) / sizeof(Members[0]));

	// You are Ace, and only Ace. What he has in his wardrobe (the first is what he starts in).
	struct FClothes { int Outfit; const char* Called; };
	static const FClothes AceWears[] = {
		{ 5, "Grey jumper and jeans" }, { 3, "Dark roll neck and black jeans" }, { 4, "Dark blazer over a white T-shirt" }, { 7, "Grey blazer, open shirt, black jeans" },
		{ 8, "Navy shirt and black jeans" }, { 9, "Pale shirt and black jeans" }, { 10, "Blue jumper and blue jeans" }, { 6, "Grey suit, open shirt" }, { 0, "Grey suit and tie" },
		{ 1, "Dark shirt and tie" },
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

	// Which of City Sample's outfits they have on for a job: their work clothes, or what they wear when off (Which: the first, the second... again
	// from the beginning after the last).
	inline int OutfitOf(int Member, EJob Job, int Which = 0)
	{
		const FMember& M = Members[Member];
		if (Uniformed(Job)) return M.bMan ? 1 : 2;
		if (Member == Ace) return AceWears[((Which % NumClothes) + NumClothes) % NumClothes].Outfit;
		if (Job == Folk) return M.Off[((Which % 3) + 3) % 3];
		return M.Work;
	}

	// ... in the wardrobe's own words.
	inline std::string OrderOf(int Member, int Outfit)
	{
		const FMember& M = Members[Member];
		const std::string N = std::to_string(Outfit);
		return std::string("Skeleton=") + (M.bMan ? "A" : "B") + ",BodyType=" + (M.Build == 'o' ? "OverWeight" : M.Build == 'u' ? "UnderWeight" : "NormalWeight") + ",OutfitIndex=" + N + ",OutfitMaterialIndex=" + N;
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
