// What a building is, from what the city's parts round its door are called: "SM_BankFacade_02" says a bank, "GarageDoor_RollUp" a garage.
// The words of each name are scored (a bank's own word counts for more than one of a shop's many), and the kind said most wins, if it was
// said clearly: otherwise nothing, and the game picks one that makes sense for the street (SunsetCityDoorPath.h).
//
// Plain C++ (no Unreal), so that unreal/Tests/cpp/places_test.cpp can check it without Unreal. SunsetCityInteriors.cpp gathers the names.
#pragma once

#include <string>
#include <vector>

namespace SunsetPlaces
{
	enum EPlace : int { Shop = 0, Home = 1, Gym = 2, Garage = 3, Bank = 4, Liquor = 5, Diner = 6, Jeweller = 7, Office = 8, House = 9, NumPlaces = 10 };

	inline bool IsLetter(char C) { return (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z'); }
	inline bool IsDigit(char C) { return C >= '0' && C <= '9'; }
	inline bool IsUpper(char C) { return C >= 'A' && C <= 'Z'; }
	inline bool IsLower(char C) { return C >= 'a' && C <= 'z'; }
	inline char Lower(char C) { return IsUpper(C) ? char(C - 'A' + 'a') : C; }

	// The words in a name: "SM_BankSign_02a" is bank, sign, 02 (lower case; split at anything not a letter or a digit, where a small letter
	// meets a capital, and between letters and digits; one-letter words left out).
	inline void WordsOf(const std::string& Name, std::vector<std::string>& Out)
	{
		std::string W;
		auto Flush = [&]()
		{
			if (W.size() > 1) Out.push_back(W);
			W.clear();
		};
		char Prev = 0;
		for (const char C : Name)
		{
			if (!IsLetter(C) && !IsDigit(C)) { Flush(); Prev = 0; continue; }
			if (!W.empty() && ((IsLower(Prev) && IsUpper(C)) || (IsDigit(Prev) != IsDigit(C)))) Flush();
			W.push_back(Lower(C));
			Prev = C;
		}
		Flush();
	}

	struct FWord { const char* Word; int Place; int Weight; };

	// The words that say what a building is, and how sure each is: 3 for a word that only fits one kind, 2 for a likely one, 1 for a word
	// that needs another with it (a parking meter or a cash machine stands outside all sorts of places).
	inline const std::vector<FWord>& Words()
	{
		static const std::vector<FWord> List = {
			{ "bank", Bank, 3 }, { "banks", Bank, 3 }, { "banking", Bank, 3 }, { "vault", Bank, 2 }, { "teller", Bank, 2 }, { "savings", Bank, 2 },
			{ "lender", Bank, 2 }, { "atm", Bank, 1 },
			{ "garage", Garage, 3 }, { "garages", Garage, 3 }, { "carpark", Garage, 3 }, { "mechanic", Garage, 3 }, { "autoshop", Garage, 3 },
			{ "autobody", Garage, 3 }, { "tyres", Garage, 2 }, { "tires", Garage, 2 }, { "parking", Garage, 1 }, { "rollup", Garage, 1 },
			{ "shutter", Garage, 1 },
			{ "gym", Gym, 3 }, { "gymnasium", Gym, 3 }, { "fitness", Gym, 3 }, { "boxing", Gym, 3 }, { "dojo", Gym, 3 },
			{ "apartment", Home, 3 }, { "apartments", Home, 3 }, { "apt", Home, 2 }, { "residential", Home, 3 }, { "residence", Home, 3 },
			{ "resi", Home, 2 }, { "condo", Home, 3 }, { "condos", Home, 3 }, { "flats", Home, 2 }, { "brownstone", Home, 2 }, { "stoop", Home, 2 },
			{ "intercom", Home, 1 }, { "mailbox", Home, 1 },
			{ "shop", Shop, 1 }, { "store", Shop, 1 }, { "storefront", Shop, 1 }, { "retail", Shop, 1 }, { "market", Shop, 2 }, { "deli", Shop, 2 },
			{ "grocery", Shop, 2 }, { "bodega", Shop, 2 }, { "pharmacy", Shop, 2 }, { "bakery", Shop, 2 }, { "boutique", Shop, 2 },
			{ "laundromat", Shop, 2 }, { "salon", Shop, 2 }, { "barber", Shop, 2 },
			{ "liquor", Liquor, 3 }, { "liquors", Liquor, 3 }, { "wine", Liquor, 2 }, { "wines", Liquor, 2 }, { "spirits", Liquor, 2 },
			{ "diner", Diner, 3 }, { "restaurant", Diner, 3 }, { "cafe", Diner, 2 }, { "coffee", Diner, 2 }, { "pizza", Diner, 2 }, { "burger", Diner, 2 },
			{ "jeweller", Jeweller, 3 }, { "jewellers", Jeweller, 3 }, { "jeweler", Jeweller, 3 }, { "jewelers", Jeweller, 3 }, { "jewelry", Jeweller, 3 },
			{ "jewellery", Jeweller, 3 },
			{ "office", Office, 3 }, { "offices", Office, 3 }, { "corporate", Office, 2 },
			{ "townhouse", House, 3 }, { "townhouses", House, 3 }, { "rowhouse", House, 3 }, { "bungalow", House, 3 }, { "house", House, 2 }, { "porch", House, 2 },
		};
		return List;
	}

	// What a word says a building is (-1: nothing), and how sure (Weight). A word run together with another ("bankbuilding", "garagedoor")
	// counts too, a little less, when it starts with one of the sure words of four letters or more (not "atm" in "atmosphere", nor "bank"
	// in "embankment").
	inline int KindOfWord(const std::string& W, int& Weight)
	{
		for (const FWord& K : Words()) if (W == K.Word) { Weight = K.Weight; return K.Place; }
		for (const FWord& K : Words())
		{
			const std::string Key = K.Word;
			if (K.Weight >= 3 && Key.size() >= 4 && W.size() > Key.size() && W.compare(0, Key.size(), Key) == 0) { Weight = 2; return K.Place; }
		}
		Weight = 0;
		return -1;
	}

	// The names round a door, added up.
	struct FLooks
	{
		int Score[NumPlaces] = {};
		std::vector<std::string> Heard;          // (the words that counted, for the log)

		void Add(const std::string& Name)
		{
			std::vector<std::string> Ws;
			WordsOf(Name, Ws);
			for (const std::string& W : Ws)
			{
				int Weight = 0;
				const int K = KindOfWord(W, Weight);
				if (K < 0) continue;
				Score[K] += Weight;
				bool bHad = false;
				for (const std::string& H : Heard) bHad = bHad || H == W;
				if (!bHad) Heard.push_back(W);
			}
		}

		// The kind said most, if it was said clearly (2 or more, and more than any other); -1: nothing to go by, or two kinds said as much.
		int Best() const
		{
			int Top = -1;
			bool bTie = false;
			for (int k = 0; k < NumPlaces; ++k)
			{
				if (Score[k] < 2) continue;
				if (Top < 0 || Score[k] > Score[Top]) { Top = k; bTie = false; }
				else if (Score[k] == Score[Top]) bTie = true;
			}
			return bTie ? -1 : Top;
		}
	};

	// The places on the WHAT IS THIS PLACE? menu, in order: the guess first, then the others (-1: past the end).
	inline int ChoiceAt(int Guess, int Index)
	{
		static const int Order[NumPlaces] = { Shop, Liquor, Diner, Jeweller, Bank, Office, House, Home, Garage, Gym };
		if (Index == 0) return Guess;
		int n = 0;
		for (const int P : Order)
		{
			if (P == Guess) continue;
			if (++n == Index) return P;
		}
		return -1;
	}
}
