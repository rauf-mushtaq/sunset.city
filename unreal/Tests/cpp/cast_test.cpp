// The game's own people (SunsetCityCast.h), on their own: the same people as in the workshop's list, somebody for every job, the same person in the same
// place, nobody in two places at once.
//
//   cast_test <unreal/tools/workshop/people.txt>
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityCast.h"

#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

static int Failed = 0;
static void Check(const char* What, bool bOk, const std::string& Detail = std::string())
{
	std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What, Detail.empty() ? "" : " -> ", Detail.c_str());
	if (!bOk) ++Failed;
}

static std::string Trimmed(const std::string& S)
{
	const size_t A = S.find_first_not_of(" \t\r\n"), B = S.find_last_not_of(" \t\r\n");
	return A == std::string::npos ? std::string() : S.substr(A, B - A + 1);
}

int main(int Num, char** Args)
{
	using namespace SunsetCast;

	// the workshop's list
	std::map<std::string, std::string> Made;
	std::ifstream In(Num > 1 ? Args[1] : "");
	std::string Line;
	while (std::getline(In, Line))
	{
		Line = Trimmed(Line.substr(0, Line.find('#')));
		if (Line.empty()) continue;
		std::vector<std::string> F;
		std::stringstream S(Line);
		std::string Bit1;
		while (std::getline(S, Bit1, '|')) F.push_back(Trimmed(Bit1));
		if (F.size() >= 3) Made[F[0]] = F[2];
	}
	Check("the workshop's list was read", Made.size() >= 20, std::to_string(Made.size()));
	std::string Wrong;
	for (const FMember& M : Members)
	{
		const std::string Body = std::string(M.bMan ? "m" : "f") + "_tal_" + (M.Build == 'o' ? "ovw" : M.Build == 'u' ? "unw" : "nrw");
		if (!Made.count(M.Name)) Wrong += std::string(" ") + M.Name + " is not made";
		else if (Made[M.Name] != Body) Wrong += std::string(" ") + M.Name + " has the body " + Made[M.Name] + ", not " + Body;
	}
	Check("everyone in the game is made there, with the body their clothes are cut for", Wrong.empty(), Wrong);
	Check("and everyone made there is in the game", int(Made.size()) == NumMembers, std::to_string(Made.size()) + " made, " + std::to_string(NumMembers) + " in the game");

	std::set<std::string> Names, Called;
	for (const FMember& M : Members) { Names.insert(M.Name); Called.insert(M.Called); }
	Check("no two have the same name", int(Names.size()) == NumMembers && int(Called.size()) == NumMembers);
	int Yous = 0;
	for (const FMember& M : Members) Yous += M.Job == You ? 1 : 0;
	Check("you are Ace, and nobody else is you", Yous == 1 && Members[Ace].Job == You && Members[Ace].Also == 0u && std::string(Members[Ace].Name) == "Ace_M");
	std::set<int> Wears;
	std::set<std::string> Says;
	for (int i = 0; i < NumClothes; ++i) { Wears.insert(AceWears[i].Worn); Says.insert(AceWears[i].Called); }
	Check("Ace has clothes to choose from, no two the same", NumClothes >= 8 && int(Wears.size()) == NumClothes && int(Says.size()) == NumClothes && OutfitOf(Ace, You, 0) == 503 && OutfitOf(Ace, You, NumClothes) == 503 && OutfitOf(Ace, You, -1) == AceWears[NumClothes - 1].Worn);
	Check("they are found by name", Find("Celeste") >= 0 && std::string(Members[Find("Celeste")].Name) == "Celeste" && Find("Nobody") == -1);

	// clothes
	Wrong.clear();
	for (int i = 0; i < NumMembers; ++i)
		for (int J = 0; J < NumJobs; ++J)
			for (int Which = -1; Which < 5; ++Which)
			{
				const int O = OutfitOf(i, EJob(J), Which);
				if (O < 0 || O / 100 > 9 || O % 100 > 9 || (Members[i].bMan && O / 100 == 2) || (!Members[i].bMan && (O / 100 > 7 || O % 100 != O / 100))) Wrong += std::string(" ") + Members[i].Name + ":" + std::to_string(O);          // (2, and 10 for a man: colours that do not suit anyone; 8 on for a woman: skirts)
			}
	Check("what they wear is in the wardrobe", Wrong.empty(), Wrong);
	Check("the wardrobe understands it", OrderOf(Find("Jorge"), 808) == "Skeleton=A,BodyType=OverWeight,OutfitIndex=8,OutfitMaterialIndex=8" && OrderOf(Find("Grace"), 606) == "Skeleton=B,BodyType=UnderWeight,OutfitIndex=6,OutfitMaterialIndex=6", OrderOf(0, 503) + (OrderOf(0, 503) == "Skeleton=A,BodyType=NormalWeight,OutfitIndex=5,OutfitMaterialIndex=3" ? "" : " WRONG"));

	// jobs
	const std::vector<bool> All(size_t(NumMembers), true), None(size_t(NumMembers), false);
	Wrong.clear();
	for (int J = 0; J < NumJobs; ++J)
	{
		int Can = 0;
		for (int i = 0; i < NumMembers; ++i) Can += CanBe(i, EJob(J)) ? 1 : 0;
		if (Can < (J == You ? 1 : 2) || Pick(EJob(J), 7u, All, None) < 0) Wrong += " job " + std::to_string(J) + " has " + std::to_string(Can);
	}
	Check("there are at least two for every job (but one Ace)", Wrong.empty(), Wrong);
	Check("nobody is picked when nobody is there", Pick(Shop, 7u, None, None) == -1 && Pick(Shop, 7u, All, All) == -1);
	bool bSame = true, bRight = true;
	std::map<int, int> Behind;
	for (std::uint32_t Seed = 1; Seed <= 400; ++Seed)
	{
		const int Who = Pick(Shop, Seed, All, None);
		bSame = bSame && Who == Pick(Shop, Seed, All, None);
		bRight = bRight && CanBe(Who, Shop);
		++Behind[Who];
	}
	Check("the same shop always has the same person in it", bSame && bRight);
	int Most = 0;
	for (const auto& B : Behind) Most = B.second > Most ? B.second : Most;
	Check("and not every shop the same one", Behind.size() >= 4 && Most < 260, std::to_string(Behind.size()) + " different, one of them in " + std::to_string(Most) + " of 400");
	int Own = 0;
	for (std::uint32_t Seed = 1; Seed <= 200; ++Seed) Own += Members[Pick(Police, Seed, All, None)].Job == Police ? 1 : 0;
	Check("the police are the police's own while there are any", Own == 200, std::to_string(Own));

	// a full bank: a teller, another, the manager, five customers, all different, none of them you
	bool bFull = true;
	for (std::uint32_t Seed = 1; Seed <= 50; ++Seed)
	{
		std::vector<bool> Taken = None;
		Taken[0] = true;
		for (const EJob J : { Teller, Teller, Manager, Folk, Folk, Folk, Folk, Folk })
		{
			const int Who = Pick(J, Seed + unsigned(J) * 31u, All, Taken);
			if (Who <= 0) { bFull = false; break; }
			Taken[size_t(Who)] = true;
		}
	}
	Check("a full bank has eight different people in it", bFull);

	const std::vector<int> First = Order();
	std::set<int> Once(First.begin(), First.end());
	Check("everyone is made ready, once, you before anybody", int(First.size()) == NumMembers && int(Once.size()) == NumMembers && First[0] == Ace && Members[First[1]].Job == Police && Members[First[2]].Job == Police);
	Check("every room with a counter has someone for it", JobIn("bank") == Teller && JobIn("jeweller") == Jeweller && JobIn("shop") == Shop && JobIn("liquor") == Liquor && JobIn("diner") == Diner && JobIn("gym") == Coach && JobIn("office") == Office && JobIn("house") == Folk);

	std::printf("%s\n", Failed ? "FAILED" : "all passed");
	return Failed;
}
