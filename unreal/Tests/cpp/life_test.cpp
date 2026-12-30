// SunsetCityLife.h: money is never made or lost on its way in and out of the bank, a loan and paying it back, wages, places that remember, and all of it
// kept as text and read back. Built by tests/unrealcode.mjs with warnings as errors.
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityLife.h"

static int Failed = 0;
static void Check(const char* What, bool bOk, const std::string& Detail = std::string())
{
	std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What, (!bOk && !Detail.empty()) ? "  -> " : "", (!bOk ? Detail.c_str() : ""));
	if (!bOk) ++Failed;
}

using namespace SunsetLife;

int main()
{
	std::printf("the bank\n");
	FLife L;
	long long Cash = 1000;
	Check("nothing goes in without an account", PayIn(L, Cash, 100) == 0 && TakeOut(L, Cash, 100) == 0 && Cash == 1000 && L.Bank == 0);
	long long Poor = 20;
	Check("an account needs its first fifty dollars", !OpenAccount(L, Poor, 50) && !L.bAccount && Poor == 20);
	Check("with them, it is opened", OpenAccount(L, Cash, 50) && L.bAccount && L.Bank == 50 && Cash == 950 && !OpenAccount(L, Cash, 50));
	Check("some goes in", PayIn(L, Cash, 100) == 100 && Cash == 850 && L.Bank == 150);
	Check("never more than there is", PayIn(L, Cash, 5000) == 850 && Cash == 0 && L.Bank == 1000 && PayIn(L, Cash, 0) == 0);
	Check("some comes out, then all of it", TakeOut(L, Cash, 300) == 300 && Cash == 300 && TakeOut(L, Cash, 0) == 700 && L.Bank == 0 && Cash == 1000 && TakeOut(L, Cash, 100) == 0);
	L.Checks = { { 180, "The corner store" }, { 260, "The offices" } };
	Check("pay checks are paid in together", L.CheckSum() == 440 && PayInChecks(L) == 440 && L.Bank == 440 && L.Checks.empty() && Cash == 1000);

	std::printf("a loan\n");
	Check("five thousand, ten percent on top", Borrow(L, 5000) && L.Bank == 5440 && L.Debt == 5500 && !Borrow(L, 1000));
	Check("a thousand back, out of your pocket", Repay(L, Cash, 1000) == 1000 && L.Debt == 4500 && Cash == 0 && L.Bank == 5440);
	Check("the rest out of the account", Repay(L, Cash, 0) == 4500 && L.Debt == 0 && L.Bank == 940 && Repay(L, Cash, 0) == 0);
	Borrow(L, 20000);
	L.Bank = 300;
	Cash = 200;
	Check("too little for what was asked: none of it", Repay(L, Cash, 1000) == 0 && Cash == 200 && L.Bank == 300);
	Check("all there is, towards it", Repay(L, Cash, 0) == 500 && Cash == 0 && L.Bank == 0 && L.Debt == 21500);

	std::printf("wages\n");
	Check("a good first shift", Wages(180, 0, 1.f) == 180);
	Check("a poor one, half", Wages(180, 0, 0.f) == 90 && Wages(180, 0, -3.f) == 90);
	Check("a rise for every two", Wages(180, 2, 1.f) == 198 && Wages(180, 3, 1.f) == 198 && Wages(180, 4, 1.f) == 216);
	Check("up to twice as much", Wages(180, 20, 1.f) == 360 && Wages(180, 4000, 9.f) == 360);

	std::printf("places\n");
	FPlace& P = L.PlaceAt(3, -7);
	P.Been = 2;
	P.bRobbed = true;
	L.PlaceAt(100, 100).Been = 1;
	Check("they remember", L.PlaceAt(3, -7).Been == 2 && L.PlaceAt(3, -7).bRobbed && L.Known(100, 100) && !L.Known(9, 9) && L.Places.size() == 2);
	for (int i = 0; i < 80; ++i) L.PlaceAt(i, 1000);
	Check("sixty of them, the oldest forgotten first", L.Places.size() == 60 && !L.Known(3, -7) && L.Known(79, 1000));

	std::printf("kept between games\n");
	L.bTrust = true;
	L.Work = CourierWork;
	L.Shifts[CourierWork] = 12;
	L.bFired[ShopWork] = true;
	L.Watch = 2;
	L.Checks = { { 416, "The offices" }, { 99, "" } };
	FLife M;
	const std::string Text = Write(L);
	Check("read back as it was", Read(Text, M) && Write(M) == Text && M.Checks.size() == 2 && M.Checks[0].From == "The offices" && M.Checks[1].From.empty() && M.Debt == 21500 && M.bAccount && M.Places.size() == 60);
	FLife N;
	Check("what is not one is refused, and changes nothing", !Read("", N) && !Read("hello", N) && !Read("1 1 0 5", N) && !Read("2" + Text.substr(1), N) && !Read(Text.substr(0, Text.size() / 2), N) && !N.bAccount && N.Bank == 0);
	Check("a number too large or below nothing is brought back", Read("1 1 0 -50 99999999999999999 77 0 0 0 0 0 0 0 0 0 0", N) && N.Bank == 0 && N.Debt == 1000000000000000LL && N.Work == 3);

	std::printf(Failed ? "%d FAILED\n" : "all passed\n", Failed);
	return Failed ? 1 : 0;
}
