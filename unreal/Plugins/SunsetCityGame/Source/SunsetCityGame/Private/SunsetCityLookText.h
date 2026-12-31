// A person's look written out, and a few words for it (plain C++, no Unreal: checked by unreal/Tests/cpp/look_test.cpp).
//
// A look is the parts a person is made of (SunsetCityPeople.cpp copies them from City Sample's people in the street): the body, and what is
// put on it (clothes, shoes, a face, hair, a hat), each a component of some class with its assets (a mesh, a groom), where it is attached,
// whose pose it takes, and its materials (an asset, or one made in the game from a parent with its own colours and numbers). Written out, two
// looks can be told apart, so that the same person seen twice is kept once (KeyOf).
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace SunsetLookText
{
	struct FMaterial
	{
		std::string Asset;          // an asset as it is; empty: made in the game from Parent with the values below (both empty: the mesh's own)
		std::string Parent;
		std::vector<std::pair<std::string, double>> Scalars;
		std::vector<std::pair<std::string, std::array<double, 4>>> Vectors;
		std::vector<std::pair<std::string, std::string>> Textures;
	};

	struct FPart
	{
		std::string Class;
		int Parent = -1;
		std::string Socket;
		int Leader = -1;
		bool bHidden = false;
		std::array<double, 9> Place{ { 0, 0, 0, 0, 0, 0, 1, 1, 1 } };
		std::vector<std::pair<std::string, std::string>> Sets;
		std::vector<FMaterial> Materials;
	};

	struct FLook
	{
		std::string Name;
		double Radius = 34.0, HalfHeight = 88.0;
		std::array<double, 9> MeshPlace{ { 0, 0, -88, 0, -90, 0, 1, 1, 1 } };
		std::vector<FPart> Parts;
	};

	const int MaxParts = 64, MaxSets = 64, MaxSlots = 64, MaxValues = 512;

	// (no tabs or line ends in a field)
	inline std::string Clean(const std::string& S)
	{
		std::string Out = S;
		for (char& C : Out) if (C == '\t' || C == '\r' || C == '\n') C = ' ';
		return Out;
	}

	inline std::string Num(double V)
	{
		char Buf[40];
		std::snprintf(Buf, sizeof(Buf), "%.9g", std::isfinite(V) ? V : 0.0);
		return Buf;
	}

	inline std::string Write(const FLook& L)
	{
		std::string T = "sunset-look 1\n";
		const std::string Tab = "\t";
		auto Nine = [&](const std::array<double, 9>& P) { std::string S; for (double V : P) S += Tab + Num(V); return S; };
		T += "name" + Tab + Clean(L.Name) + "\n";
		T += "capsule" + Tab + Num(L.Radius) + Tab + Num(L.HalfHeight) + "\n";
		T += "mesh" + Nine(L.MeshPlace) + "\n";
		for (const FPart& P : L.Parts)
		{
			T += "part" + Tab + Clean(P.Class) + Tab + std::to_string(P.Parent) + Tab + Clean(P.Socket) + Tab + std::to_string(P.Leader) + Tab + (P.bHidden ? "1" : "0") + Nine(P.Place) + "\n";
			for (const auto& S : P.Sets) T += "set" + Tab + Clean(S.first) + Tab + Clean(S.second) + "\n";
			for (size_t Slot = 0; Slot < P.Materials.size(); ++Slot)
			{
				const FMaterial& M = P.Materials[Slot];
				if (M.Asset.empty() && M.Parent.empty()) continue;
				T += "material" + Tab + std::to_string(Slot) + Tab + Clean(M.Asset) + Tab + Clean(M.Parent) + "\n";
				for (const auto& S : M.Scalars) T += "scalar" + Tab + Clean(S.first) + Tab + Num(S.second) + "\n";
				for (const auto& V : M.Vectors) T += "vector" + Tab + Clean(V.first) + Tab + Num(V.second[0]) + Tab + Num(V.second[1]) + Tab + Num(V.second[2]) + Tab + Num(V.second[3]) + "\n";
				for (const auto& X : M.Textures) T += "texture" + Tab + Clean(X.first) + Tab + Clean(X.second) + "\n";
			}
		}
		T += "end\n";
		return T;
	}

	// What makes two looks the same (all of it but the name), as 16 hex digits: so the same person seen twice is kept once.
	inline std::string KeyOf(const FLook& L)
	{
		FLook Copy = L;
		Copy.Name.clear();
		const std::string T = Write(Copy);
		uint64_t H = 1469598103934665603ull;
		for (unsigned char C : T) { H ^= C; H *= 1099511628211ull; }
		char Buf[20];
		std::snprintf(Buf, sizeof(Buf), "%016llx", static_cast<unsigned long long>(H));
		return Buf;
	}

	// ------------------------------------------------------------------------------------------------ a few words for a look

	// (the words in a name: lower case, split at anything that is not a letter or a digit)
	inline std::vector<std::string> Words(const std::string& S)
	{
		std::vector<std::string> W(1);
		for (char C : S)
		{
			const char Low = (C >= 'A' && C <= 'Z') ? char(C - 'A' + 'a') : C;
			if ((Low >= 'a' && Low <= 'z') || (Low >= '0' && Low <= '9')) W.back() += Low;
			else if (!W.back().empty()) W.emplace_back();
		}
		if (W.back().empty()) W.pop_back();
		return W;
	}

	// A few words for a person from their parts' asset names (City Sample's are like "m_tal_ovw_top_hoodie": a man, tall, heavy, a hoodie):
	// "Tall man in a hoodie and jeans". Empty when the names say nothing.
	inline std::string Describe(const std::vector<std::string>& AssetNames)
	{
		struct FWear { const char* Word; const char* Says; bool bPair; };
		static const FWear Wear[] = {
			{ "hoodie", "hoodie", false }, { "hoody", "hoodie", false }, { "parka", "parka", false }, { "puffer", "puffer jacket", false },
			{ "jacket", "jacket", false }, { "coat", "coat", false }, { "trenchcoat", "trench coat", false }, { "blazer", "blazer", false },
			{ "suit", "suit", false }, { "sweater", "sweater", false }, { "jumper", "jumper", false }, { "cardigan", "cardigan", false },
			{ "vest", "vest", false }, { "gilet", "gilet", false }, { "tshirt", "T-shirt", false }, { "tee", "T-shirt", false },
			{ "polo", "polo shirt", false }, { "shirt", "shirt", false }, { "blouse", "blouse", false }, { "tanktop", "tank top", false },
			{ "dress", "dress", false }, { "skirt", "skirt", false }, { "uniform", "uniform", false }, { "apron", "apron", false },
			{ "overalls", "overalls", true }, { "jeans", "jeans", true }, { "shorts", "shorts", true }, { "trousers", "trousers", true },
			{ "pants", "trousers", true }, { "slacks", "trousers", true }, { "chinos", "chinos", true }, { "joggers", "joggers", true },
			{ "leggings", "leggings", true }, { "beanie", "beanie", false }, { "cap", "cap", false }, { "hat", "hat", false },
			{ "glasses", "glasses", true }, { "sunglasses", "sunglasses", true }, { "scarf", "scarf", false },
		};
		int Female = 0, Male = 0, Tall = 0, Short = 0, Heavy = 0, Slim = 0;
		std::vector<const FWear*> Worn;
		for (const std::string& Name : AssetNames)
		{
			const FWear* Item = nullptr;          // (of a name's words, the last that is something worn: "Hat_Beanie" is a beanie)
			for (const std::string& W : Words(Name))
			{
				if (W == "f" || W == "female" || W == "woman" || W == "women") ++Female;
				else if (W == "m" || W == "male" || W == "man" || W == "men") ++Male;
				else if (W == "tal" || W == "tall") ++Tall;
				else if (W == "srt" || W == "short") ++Short;
				else if (W == "ovw" || W == "heavy") ++Heavy;
				else if (W == "unw" || W == "slim" || W == "thin") ++Slim;
				for (const FWear& Each : Wear) if (W == Each.Word) Item = &Each;
			}
			if (!Item) continue;
			bool bHave = false;
			for (const FWear* Had : Worn) bHave |= std::string(Had->Says) == Item->Says;
			if (!bHave && Worn.size() < 3) Worn.push_back(Item);
		}
		std::string Who = Female > Male ? "woman" : Male > Female ? "man" : "";
		std::string How;
		if (Tall > Short) How = "tall";
		else if (Short > Tall) How = "short";
		if (Heavy > Slim) How += How.empty() ? "heavy-set" : ", heavy-set";
		else if (Slim > Heavy) How += How.empty() ? "slim" : ", slim";
		if (Who.empty() && Worn.empty()) return "";
		if (Who.empty()) Who = "person";
		std::string S = How.empty() ? Who : How + " " + Who;
		if (!Worn.empty())
		{
			S += " in ";
			for (size_t i = 0; i < Worn.size(); ++i)
			{
				if (i > 0) S += i + 1 == Worn.size() ? " and " : ", ";
				const std::string Says = Worn[i]->Says;
				if (!Worn[i]->bPair) S += (Says[0] == 'a' || Says[0] == 'e' || Says[0] == 'i' || Says[0] == 'o' || Says[0] == 'u') ? "an " : "a ";
				S += Says;
			}
		}
		if (S[0] >= 'a' && S[0] <= 'z') S[0] = char(S[0] - 'a' + 'A');
		return S;
	}
}
