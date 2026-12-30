// Walking through a door (SunsetCityDoorPath.h), checked without Unreal: the leaf turns about its hinge and clears where you stand and walk, the
// camera follows you through without ever going backwards and goes over after you, and the places along a street are a sensible mix.
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityDoorPath.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace SunsetDoorPath;

static int Failed = 0;
static void Check(bool bOk, const std::string& What)
{
	std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What.c_str());
	if (!bOk) ++Failed;
}

// a point of the leaf (in door space, as it is when shut), with the leaf open this much
static void Point(float Open, float Px, float Py, float& X, float& Y)
{
	float Ox, Oy, Turn;
	LeafAt(Open, Ox, Oy, Turn);
	const float A = Turn * 3.14159265358979f / 180.f;
	X = Ox + Px * std::cos(A) - Py * std::sin(A);
	Y = Oy + Px * std::sin(A) + Py * std::cos(A);
}

int main()
{
	std::printf("the leaf\n");
	{
		float X, Y, Turn;
		LeafAt(0.f, X, Y, Turn);
		Check(std::fabs(X) < 1e-3f && std::fabs(Y) < 1e-3f && Turn == 0.f, "shut, it is where it was made");
		bool bHinge = true, bIn = true;
		for (int i = 0; i <= 20; ++i)
		{
			Point(float(i) / 20.f, HingeX, HingeY, X, Y);
			bHinge = bHinge && std::fabs(X - HingeX) < 1e-2f && std::fabs(Y - HingeY) < 1e-2f;
			Point(float(i) / 20.f, HingeX, -HingeY, X, Y);
			bIn = bIn && X > HingeX - 0.01f;
		}
		Check(bHinge, "its hinge stays put as it opens");
		Check(bIn, "it opens into the building, never out into the street");
		Point(1.f, HingeX, -HingeY, X, Y);
		Check(X > 70.f && Y > 35.f, "wide open, it stands out of the doorway along the side of it");
		Check(OffTheLeaf(MarkOut, 0.f, 18.f), "coming out, you stand clear of it as it swings");
		Check(OffTheLeaf(EndIn, 0.f, 40.f), "gone in, you are clear of it as it shuts");
		Check(!OffTheLeaf(20.f, 0.f, 0.f), "in the doorway you are not");
	}

	std::printf("you and the camera\n");
	for (int Way = 0; Way < 2; ++Way)
	{
		const bool bIn = Way == 0;
		const std::string Name = bIn ? "going in" : "coming out";
		const float From = bIn ? MarkIn : MarkOut, To = bIn ? EndIn : EndOut;
		float Last = CameraX(From, bIn), BodyAt = 1e9f, CamAt = 1e9f, Widest = 0.f, Jump = 0.f, LastY = CameraY(Last, bIn);
		bool bOn = true;
		for (int i = 0; i <= 400; ++i)
		{
			const float B = From + (To - From) * float(i) / 400.f, C = CameraX(B, bIn), Y = CameraY(C, bIn);
			if (bIn ? C < Last - 1e-3f : C > Last + 1e-3f) bOn = false;
			Jump = std::fmax(Jump, std::fabs(Y - LastY));
			Last = C;
			LastY = Y;
			if (BodyAt > 1e8f && BodyOver(B, bIn)) BodyAt = B;
			if (CamAt > 1e8f && CameraOver(C, bIn)) CamAt = B;
			if (std::fabs(C - (bIn ? ViewIn : ViewOut)) < 60.f) Widest = std::fmax(Widest, std::fabs(Y));
		}
		Check(bOn, Name + ": the camera only ever goes forward");
		Check(BodyAt < 1e8f && CamAt < 1e8f, Name + ": both get to the other side");
		Check(bIn ? CamAt > BodyAt + 30.f : CamAt < BodyAt - 30.f, Name + ": you first, then the camera");
		Check(Widest < HalfDoor - 25.f, Name + ": the camera is in the middle of the doorway as it goes through");
		Check(Jump < 2.f, Name + ": it moves across smoothly");
		Check(bIn ? !BodyOver(MarkIn, true) && !CameraOver(CameraX(MarkIn, true), true) : !BodyOver(MarkOut, false) && !CameraOver(CameraX(MarkOut, false), false), Name + ": nobody is over before it opens");
	}

	std::printf("a street\n");
	{
		// a hundred doors 16 m apart along a street, each wide enough for anything
		std::vector<int> Street;
		int Count[SunsetPlaces::NumPlaces] = {};
		bool bApart = true;
		const uint32_t All = (1u << SunsetPlaces::NumPlaces) - 1u;
		for (int i = 0; i < 100; ++i)
		{
			std::vector<FNear> Near;
			for (int j = 0; j < i; ++j) Near.push_back({ Street[j], 1600.f * float(i - j) });
			const int P = PickPlace(SeedOf(1600.0 * i, 500.0), Near, All);
			if (P < 0 || P >= SunsetPlaces::NumPlaces) { bApart = false; break; }
			for (const FNear& N : Near) if (N.Place == P) for (const FMix& M : Mix()) if (M.Place == P && N.Away < M.Apart) bApart = false;
			Street.push_back(P);
			++Count[P];
		}
		Check(bApart, "no two of a kind too near each other");
		bool bEach = true;
		for (const int N : Count) bEach = bEach && N >= 2;
		Check(bEach, "every kind of place somewhere along it");
		Check(Count[SunsetPlaces::Bank] < Count[SunsetPlaces::Shop], "more shops than banks");
		{
			// a new neighbourhood: the first wall wide enough is a bank, and within a dozen doors there is one of everything you may need
			std::vector<FNear> Near;
			std::vector<int> Got;
			for (int i = 0; i < 12; ++i) { Got.push_back(PickPlace(SeedOf(1600.0 * i, 9000.0), Near, All)); Near.push_back({ Got.back(), 1600.f * float(12 - i) }); }
			bool bAll = Got[0] == SunsetPlaces::Bank;
			for (const int P : Needed()) { int N = 0; for (const int G : Got) N += G == P; bAll = bAll && N >= 1; }
			Check(bAll, "a bank first, and one of everything near by");
			Check(PickPlace(7u, {}, All & ~(1u << SunsetPlaces::Bank)) != SunsetPlaces::Bank, "no bank where its front does not fit");
			Check(PickPlace(7u, { { SunsetPlaces::Bank, 9000.f } }, All) == SunsetPlaces::Jeweller, "with a bank near by, the next is something else");
			int Homes = 0;
			for (uint32_t s = 0; s < 400; ++s) Homes += PickPlace(s * 2654435761u, {}, All, true) == SunsetPlaces::Home || PickPlace(s * 2654435761u, {}, All, true) == SunsetPlaces::House;
			Check(Homes > 40, "a narrow wall with a plain door keeps to the usual mix");
		}
		Check(SeedOf(12345.0, -678.0) == SeedOf(12399.0, -699.0), "the same spot gives the same place");
		Check(PickPlace(7u, {}, 1u << SunsetPlaces::House) == SunsetPlaces::House, "only what there is room for");
		Check(PickPlace(7u, { { SunsetPlaces::House, 100.f } }, 1u << SunsetPlaces::House) == SunsetPlaces::House, "and never nothing, when there is room for something");
		Check(PickPlace(7u, {}, 0u) == -1, "nothing when nothing is allowed");
		bool bNames = true;
		for (int P = 0; P < SunsetPlaces::NumPlaces; ++P) for (uint32_t S = 0; S < 2048u; S += 256u) bNames = bNames && NameOf(P, S) && *NameOf(P, S);
		Check(bNames, "every place has a name for its sign");
	}

	std::printf(Failed ? "\n%d FAILED\n" : "\nall passed\n", Failed);
	return Failed ? 1 : 0;
}
