// A made-up skeleton in the proportions of a person, for the tests that put a body into the recorded moves.
#pragma once

#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityMoves.h"

#include <random>
#include <string>
#include <vector>

using namespace SunsetMoves;

struct FBody
{
	std::vector<std::string> Names;
	std::vector<int> Parents;
	std::vector<FVec> Places;          // where each bone is in the reference pose (cm; facing +y, as Unreal's skeletal meshes do; z up)
	int Add(const char* Name, const char* Parent, double X, double Y, double Z)
	{
		int Pa = -1;
		for (size_t I = 0; I < Names.size(); ++I) if (Names[I] == Parent) Pa = int(I);
		Names.push_back(Name);
		Parents.push_back(Pa);
		// (made facing +x, then turned to face +y: x -> y, y -> -x)
		Places.push_back(Make(-Y, X, Z));
		return int(Names.size()) - 1;
	}
	// the reference pose, each bone's own axes turned at random (Seed 0: not turned)
	std::vector<FXf> Ref(unsigned Seed) const
	{
		std::mt19937 Rng(Seed);
		std::uniform_real_distribution<double> U(-1.0, 1.0);
		std::vector<FXf> Space(Names.size()), Local(Names.size());
		for (size_t I = 0; I < Names.size(); ++I)
		{
			Space[I].T = Places[I];
			if (Seed) Space[I].R = Normal(MakeRot(U(Rng), U(Rng), U(Rng), U(Rng)));
			Local[I] = Parents[I] < 0 ? Space[I] : Relative(Space[I], Space[size_t(Parents[I])]);
		}
		return Local;
	}
};

static FBody MakeBody()
{
	FBody B;
	// x forward, y right (the person's left at -y), z up, before the turn to face +y
	B.Add("root", "", 0, 0, 0);
	B.Add("pelvis", "root", 0, 0, 95);
	B.Add("spine_01", "pelvis", 0, 0, 104);
	B.Add("spine_02", "spine_01", 0, 0, 114);
	B.Add("spine_03", "spine_02", 0, 0, 125);
	B.Add("spine_04", "spine_03", 0, 0, 136);
	B.Add("spine_05", "spine_04", 0, 0, 146);
	B.Add("neck_01", "spine_05", 0, 0, 153);
	B.Add("neck_02", "neck_01", 0, 0, 158);
	B.Add("head", "neck_02", 0, 0, 164);
	for (int S = 0; S < 2; ++S)
	{
		const double Y = S ? 1.0 : -1.0;
		const std::string E = S ? "_r" : "_l";
		auto N = [&](const char* Base) { static std::string Keep[64]; static int K = 0; std::string& Here = Keep[K++ % 64]; Here = std::string(Base) + E; return Here.c_str(); };
		const char* Clav = N("clavicle"); const char* Up = N("upperarm"); const char* Lo = N("lowerarm"); const char* Ha = N("hand");
		B.Add(Clav, "spine_05", 2, Y * 3, 149);
		B.Add(Up, Clav, 0, Y * 17, 147);
		B.Add(Lo, Up, 0, Y * 37, 127);          // (the A pose: arms down and out)
		B.Add(Ha, Lo, 0, Y * 55, 109);
		B.Add(N("index_01"), Ha, 3, Y * 62, 103);
		B.Add(N("pinky_01"), Ha, -3, Y * 61, 104);
		B.Add(N("upperarm_twist_01"), Up, 0, Y * 27, 137);
		const char* Th = N("thigh"); const char* Ca = N("calf"); const char* Fo = N("foot");
		B.Add(Th, "pelvis", 0, Y * 10, 92);
		B.Add(Ca, Th, 1, Y * 11, 50);
		B.Add(Fo, Ca, 0, Y * 12, 9);
		B.Add(N("ball"), Fo, 13, Y * 13, 2);
	}
	return B;
}
