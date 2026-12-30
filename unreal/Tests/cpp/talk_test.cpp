// SunsetCityTalkLogic.h with SunsetCityTalkData.h: the table is whole (every number in it points at something), the right beginning is found, no line
// is said twice running, and six thousand conversations at random, with a wallet, all come to an end. Built by tests/unrealcode.mjs with warnings as errors.
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityTalkLogic.h"

#include <cstdio>
#include <cstring>
#include <set>
#include <string>

static int Failed = 0;
static void Check(const char* What, bool bOk, const std::string& Detail = std::string())
{
	std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What, (!bOk && !Detail.empty()) ? "  -> " : "", (!bOk ? Detail.c_str() : ""));
	if (!bOk) ++Failed;
}

using namespace SunsetTalk;

static unsigned Seed = 7;
static float Dice() { Seed = Seed * 1103515245u + 12345u; return float((Seed >> 8) & 0xffffu) / 65536.f; }
static int Pick(int N) { return int(Dice() * float(N)) % N; }

int main()
{
	std::printf("the table\n");
	std::string Bad;
	auto LinesOk = [&Bad](int First, int Count, const char* Where) { if (Count < 0 || First < 0 || First + Count > NumLines) Bad += std::string(Where) + " "; };
	auto WhenOk = [&Bad](int First, int Count) { if (Count < 0 || First < 0 || First + Count > NumAllWhens) Bad += "when "; };
	for (const FWhen& W : AllWhens) if (W.Fact < 0 || W.Fact >= NumFacts || !std::strchr("gl><=", W.Op)) Bad += "fact ";
	for (const FLine& L : Lines) { WhenOk(L.When, L.Whens); if (std::strlen(L.Id) != 8 || !*L.Text || L.Mood < 0 || L.Mood > 4) Bad += std::string(L.Text) + " "; }
	for (const FChoice& C : Choices)
	{
		WhenOk(C.When, C.Whens);
		LinesOk(C.Reply, C.Replies, C.Text);
		if (C.Part >= NumParts || C.Ask >= NumAsks || (C.Part >= 0 && C.Ask >= 0) || C.Act < 0 || C.Act >= NumActs || std::strlen(C.Id) != 8) Bad += std::string(C.Text) + " ";
		if (C.Act == ActBuy && (C.Arg < 0 || C.Arg >= NumGoods)) Bad += "goods ";
		if ((C.Act == ActHire || C.Act == ActShift || C.Act == ActQuit) && (C.Arg < 1 || C.Arg > NumJobs)) Bad += "job ";
		if (C.Act == ActWay && (C.Arg < 0 || C.Arg >= NumWays)) Bad += "way ";
	}
	for (const FAsk& A : Asks) if (A.Choices < 1 || A.Choice < 0 || A.Choice + A.Choices > NumChoices) Bad += "ask ";
	for (const FPart& P : Parts) { LinesOk(P.Say, P.Says, P.Name); if (P.Says < 1 || P.Part >= NumParts || P.Ask >= NumAsks) Bad += std::string(P.Name) + " "; }
	for (const FTalk& T : Talks) { LinesOk(T.Short, T.Shorts, T.Id); LinesOk(T.Full, T.Fulls, T.Id); LinesOk(T.Gone, T.Gones, T.Id); if (T.Opens < 1 || AllOpens[T.Open + T.Opens - 1].Whens != 0) Bad += std::string(T.Id) + " "; }
	for (const FCustomer& C : Customers) { LinesOk(C.Say, 1, "customer"); LinesOk(C.RightReply, 1, "customer"); LinesOk(C.WrongReply, 1, "customer"); }
	for (const FOrder& O : Orders) { LinesOk(O.Say, 1, "order"); LinesOk(O.Good, 1, "order"); LinesOk(O.Bad, 1, "order"); if (O.Want < 0 || O.Want >= NumGoods) Bad += "order "; }
	for (const FShout& S : Shouts) { LinesOk(S.Say, S.Says, S.Id); if (S.Says < 1) Bad += "shout "; }
	Check("every number in it points at something", Bad.empty(), Bad);
	Check("the talks are found by name", Find("shop") >= 0 && Find("street") >= 0 && Find("bank") != Find("manager") && Find("nobody") < 0 && Find("sho") < 0 && Find("shops") < 0);

	std::printf("beginnings and lines\n");
	FFacts F;
	F[FactHp] = 100;
	const FTalk& Bank = Talks[Find("bank")];
	auto Part = [](int P) { return P < 0 ? std::string("none") : std::string(Parts[P].Name); };
	Check("no account: they ask", Part(Opening(Bank, F)) == "new", Part(Opening(Bank, F)));
	F[FactAccount] = 1;
	Check("with one: how can I help", Part(Opening(Bank, F)) == "hello", Part(Opening(Bank, F)));
	F[FactChecks] = 1;
	Check("with a pay check in the pocket, they see it", Part(Opening(Bank, F)) == "check", Part(Opening(Bank, F)));
	F[FactRobbed] = 1;
	Check("held up once: they remember", Part(Opening(Bank, F)) == "again", Part(Opening(Bank, F)));
	F[FactWanted] = 2;
	Check("the police outside: before anything else", Part(Opening(Bank, F)) == "wanted", Part(Opening(Bank, F)));

	const FTalk& Shop = Talks[Find("shop")];
	FFacts G;
	G[FactHp] = 100;
	const FPart& Hello = Parts[Opening(Shop, G)];
	int Last = -1, Twice = 0, Wrong = 0;
	std::set<int> Heard;
	for (int i = 0; i < 400; ++i)
	{
		const int L = PickLine(Hello.Say, Hello.Says, G, Last, Dice());
		if (L == Last) ++Twice;
		if (L < 0 || Lines[L].Whens > 0) ++Wrong;
		Heard.insert(L);
		Last = L;
	}
	Check("no line twice running, all of them heard, none that does not fit", Twice == 0 && Wrong == 0 && Heard.size() == 3, std::to_string(Twice) + " " + std::to_string(Wrong) + " " + std::to_string(Heard.size()));
	G[FactHp] = 20;
	int Hurt = 0;
	for (int i = 0; i < 600; ++i) if (Lines[PickLine(Hello.Say, Hello.Says, G, -1, Dice())].Whens > 0) ++Hurt;
	Check("bleeding, they mostly say so", Hurt > 340 && Hurt < 460, std::to_string(Hurt));
	Check("a line takes about as long as it should", SayingTime("Two dollars.") > 1.2f && SayingTime("Two dollars.") < 1.7f && SayingTime(Lines[0].Text) < 5.f);

	std::printf("conversations at random\n");
	int Bought = 0, Longest = 0, Never = 0;
	for (int n = 0; n < 6000; ++n)
	{
		FFacts H;
		const long long Cash[] = { 0, 3, 60, 700, 20000 };
		H[FactCash] = Cash[Pick(5)];
		H[FactHp] = Pick(2) ? 100 : 30;
		H[FactRobbed] = Pick(6) == 0 ? 1 + Pick(2) : 0;
		H[FactWanted] = Pick(20) == 0 ? 2 : 0;
		H[FactAccount] = Pick(2);
		H[FactBank] = H[FactAccount] ? Pick(3) * 600 : 0;
		H[FactChecks] = Pick(3) == 0 ? 2 : 0;
		H[FactHere] = Pick(3) == 0 ? 1 : 0;
		H[FactShift] = Pick(2);
		H[FactMood] = Pick(4);
		H[FactStrength] = Pick(3) * 5;
		const FTalk& T = Talks[Pick(NumTalks)];
		int P = Opening(T, H), A = -1, Steps = 0;
		bool bOver = P < 0;
		while (!bOver && Steps < 500)
		{
			++Steps;
			if (P >= 0)
			{
				if (PickLine(Parts[P].Say, Parts[P].Says, H, -1, Dice()) < 0) { Bad += std::string("silent ") + Parts[P].Name; break; }
				A = Parts[P].Ask;
				P = Parts[P].Part;
				bOver = P < 0 && A < 0;
				continue;
			}
			std::vector<int> Can;
			Offered(A, H, Can);
			if (Can.empty() || Can.size() > 8) { Bad += std::string("choices ") + T.Id + " " + std::to_string(Can.size()); break; }
			// (after a while, whatever leads out of it soonest)
			const FChoice* C = &Choices[Can[size_t(Pick(int(Can.size())))]];
			if (Steps > 80)
			{
				int Best = 0;
				for (int i : Can)
				{
					const FChoice& O = Choices[i];
					if (Price(O) > H[FactCash]) continue;
					const int Good = O.Part < 0 && O.Ask < 0 ? 3 : O.Part >= 0 && Parts[O.Part].Part < 0 && Parts[O.Part].Ask < 0 ? 2 : O.Ask >= 0 && O.Ask != A && O.Act == NoAct ? 1 : 0;
					if (Good > Best) { Best = Good; C = &O; }
				}
			}
			if (Price(*C) > H[FactCash]) continue;
			H[FactCash] -= Price(*C);
			if (C->Act == ActBuy) { H[FactBought] = 1; ++Bought; }
			if (C->Act == ActOpen) H[FactAccount] = 1;
			if (C->Act == ActTrust) H[FactTrust] = 1;
			if (C->Act == ActChecks) H[FactChecks] = 0;
			if (C->Replies > 0 && PickLine(C->Reply, C->Replies, H, -1, Dice()) < 0) Bad += "no reply ";
			P = C->Part;
			A = C->Ask;
			bOver = P < 0 && A < 0;
		}
		if (!bOver) { ++Never; if (Never < 4) Bad += std::string(T.Id) + " "; }
		if (Steps > Longest) Longest = Steps;
	}
	Check("they all come to an end", Never == 0 && Bad.empty(), std::to_string(Never) + " did not. " + Bad);
	std::printf("       (%d things bought, the longest %d turns)\n", Bought, Longest);

	std::printf(Failed ? "%d FAILED\n" : "all passed\n", Failed);
	return Failed ? 1 : 0;
}
