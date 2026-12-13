// The weapons' models and skins (SunsetCityGunLooks.h), checked without Unreal: each weapon is built of several parts, held by its grip, shoots
// from the front of its barrel, and has a skin of its own; the rocket launcher is a tube with a rocket in it, not a box.
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityGunLooks.h"

#include <cmath>
#include <cstdio>
#include <string>

using namespace SunsetGunLooks;

static int Failed = 0;
static void Check(bool bOk, const std::string& What)
{
	std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What.c_str());
	if (!bOk) ++Failed;
}

// Is a point inside a part (its box, tilted by its pitch; a tube or ball counts as its box)?
static bool Inside(const FPart& P, float X, float Z, float Slack)
{
	const double A = double(P.Pitch) * 3.14159265358979 / 180.0;
	const double DX = double(X - P.X), DZ = double(Z - P.Z);
	// into the part's own axes (its x tilted up by the pitch)
	const double Along = DX * std::cos(A) + DZ * std::sin(A);
	const double Up = -DX * std::sin(A) + DZ * std::cos(A);
	return std::fabs(Along) <= double(P.Long) * 0.5 + double(Slack) && std::fabs(Up) <= double(P.High) * 0.5 + double(Slack);
}

// The front of a part (the furthest along x any of its corners reaches).
static double Front(const FPart& P)
{
	const double A = double(P.Pitch) * 3.14159265358979 / 180.0;
	return double(P.X) + std::fabs(std::cos(A)) * double(P.Long) * 0.5 + std::fabs(std::sin(A)) * double(P.High) * 0.5;
}

int main()
{
	const char* Names[] = { "", "pistol", "submachine gun", "shotgun", "rocket launcher", "knife" };
	Check(LookOf(0) == nullptr && LookOf(6) == nullptr, "fists have no model, and there is no weapon 6");
	for (int W = 1; W <= 5; ++W)
	{
		const FLook* L = LookOf(W);
		const std::string N = Names[W];
		Check(L != nullptr && L->NumParts >= 5 && L->NumPaints >= 2, N + " is built of several parts, in more than one paint");
		if (!L) continue;
		bool bSane = true, bHeld = false;
		double Longest = 0.0;
		for (int i = 0; i < L->NumParts; ++i)
		{
			const FPart& P = L->Parts[i];
			const bool bSized = P.Long > 0.f && P.Wide > 0.f && P.High > 0.f && P.Long < 150.f && P.Wide < 30.f && P.High < 30.f;
			const bool bNear = std::fabs(P.X) < 100.f && std::fabs(P.Y) < 10.f && std::fabs(P.Z) < 25.f;
			if (!bSized || !bNear || P.Paint < 0 || P.Paint >= L->NumPaints || std::fabs(P.Pitch) > 90.f) bSane = false;
			if (!P.bRound && Inside(P, 0.f, 0.f, 0.5f)) bHeld = true;
			if (P.Long > Longest) Longest = double(P.Long);
		}
		Check(bSane, N + ": every part has a size, sits near the hand and has one of the look's paints");
		Check(bHeld, N + ": the hand holds it (a part goes through the middle of the palm)");
		for (int i = 0; i < L->NumPaints; ++i)
		{
			const FPaint& C = L->Paints[i];
			const bool bOk = C.R >= 0.f && C.G >= 0.f && C.B >= 0.f && C.R <= 1.f && C.G <= 1.f && C.B <= 1.f && C.Metal >= 0.f && C.Metal <= 1.f
				&& C.Rough >= 0.05f && C.Rough <= 1.f && C.Blotch >= 0.f && (C.Blotch == 0.f || (C.R2 >= 0.f && C.R2 <= 1.f && C.G2 <= 1.f && C.B2 <= 1.f));
			if (!bOk) Check(false, N + ": paint " + std::to_string(i) + " is a colour (0 to 1), with metal 0 to 1 and some roughness");
		}
		if (W <= 4)
		{
			// the muzzle at the front of the gun (the rocket, which leaves, aside), and inside the barrel's height
			double Furthest = -1e9;
			bool bInBarrel = false;
			for (int i = 0; i < L->NumParts; ++i)
			{
				const FPart& P = L->Parts[i];
				if (P.bRound) continue;
				if (Front(P) > Furthest) Furthest = Front(P);
				if (P.Shape == EShape::Tube && std::fabs(Front(P) - double(L->MuzzleX)) < 1.5 && std::fabs(P.Z - L->MuzzleZ) < 0.5f) bInBarrel = true;
			}
			Check(std::fabs(Furthest - double(L->MuzzleX)) < 1.5, N + ": a shot leaves from the front of it (" + std::to_string(L->MuzzleX) + " cm)");
			Check(bInBarrel, N + ": from the end of a barrel");
		}
		std::printf("       %s: %d parts, %s skin, %.0f cm long at most\n", N.c_str(), L->NumParts, L->Skin, Longest);
	}

	// every weapon in its own skin: the main paints far enough apart to tell at a glance
	for (int A = 1; A <= 5; ++A)
		for (int B = A + 1; B <= 5; ++B)
		{
			const FPaint& X = LookOf(A)->Paints[0];
			const FPaint& Y = LookOf(B)->Paints[0];
			const double D = std::fabs(double(X.R - Y.R)) + std::fabs(double(X.G - Y.G)) + std::fabs(double(X.B - Y.B)) + std::fabs(double(X.Metal - Y.Metal))
				+ std::fabs(double(X.Blotch > 0.f) - double(Y.Blotch > 0.f)) * 0.3;
			Check(D > 0.25 && std::string(LookOf(A)->Skin) != LookOf(B)->Skin, std::string(Names[A]) + " and " + Names[B] + " have different skins");
		}

	// the rocket launcher: a long tube, a rocket in it (shown while loaded), a grip, and not one box
	const FLook* R = LookOf(4);
	int Tubes = 0, Rounds = 0, Boxes = 0;
	double TubeLong = 0.0;
	for (int i = 0; i < R->NumParts; ++i)
	{
		const FPart& P = R->Parts[i];
		if (P.Shape == EShape::Tube) { ++Tubes; if (P.Long > TubeLong) TubeLong = double(P.Long); }
		if (P.Shape == EShape::Box) ++Boxes;
		if (P.bRound) ++Rounds;
	}
	Check(TubeLong >= 90.0 && Tubes >= 3, "the rocket launcher is a long tube (" + std::to_string(int(TubeLong)) + " cm), with flares and bands");
	Check(Rounds >= 2, "it has a rocket in its front, shown only while it is loaded");
	Check(Boxes >= 3, "and a grip, a sight and a shoulder rest");
	for (int W = 1; W <= 3; ++W)
	{
		bool bRound = false;
		for (int i = 0; i < LookOf(W)->NumParts; ++i) bRound = bRound || LookOf(W)->Parts[i].bRound;
		Check(!bRound, std::string(Names[W]) + " has no part that comes and goes");
	}

	std::printf(Failed ? "  %d FAILED\n" : "  all passed\n", Failed);
	return Failed ? 1 : 0;
}
