// What a building is from its parts' names (SunsetCityPlaces.h), checked without Unreal: a bank's parts make a bank and a garage's a garage,
// names that say nothing (or two kinds as much) leave it to the player, a word hidden inside another ("embankment", "atmosphere") does not
// count, and the WHAT IS THIS PLACE? menu has every kind once, the guess first.
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityPlaces.h"

#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

using namespace SunsetPlaces;

static int Failed = 0;
static void Check(bool bOk, const std::string& What)
{
	std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What.c_str());
	if (!bOk) ++Failed;
}

static const char* KindName(int K)
{
	static const char* const Names[NumPlaces] = { "shop", "home", "gym", "garage", "bank", "liquor store", "diner", "jeweller", "office", "house" };
	return K >= 0 && K < NumPlaces ? Names[K] : "nothing";
}

static int Look(std::initializer_list<const char*> Names)
{
	FLooks L;
	for (const char* N : Names) L.Add(N);
	return L.Best();
}

static void Expect(std::initializer_list<const char*> Names, int Want, const std::string& What)
{
	const int Got = Look(Names);
	Check(Got == Want, What + ": " + KindName(Got) + (Got == Want ? "" : std::string(" (wanted ") + KindName(Want) + ")"));
}

int main()
{
	std::printf("the words in a name\n");
	{
		std::vector<std::string> W;
		WordsOf("SM_BankSign_02a", W);
		Check(W.size() == 4 && W[0] == "sm" && W[1] == "bank" && W[2] == "sign" && W[3] == "02", "SM_BankSign_02a is sm bank sign 02 (one-letter words left out)");
		W.clear();
		WordsOf("GarageDoor_RollUp", W);
		Check(W.size() == 4 && W[0] == "garage" && W[1] == "door" && W[2] == "roll" && W[3] == "up", "GarageDoor_RollUp is garage door roll up");
		W.clear();
		WordsOf("ATM-Machine 3", W);
		Check(W.size() == 2 && W[0] == "atm" && W[1] == "machine", "ATM-Machine 3 is atm machine");
	}

	std::printf("what the names say\n");
	Expect({ "SM_BankFacade_A" }, Bank, "a bank's front");
	Expect({ "BP_Building_12", "SM_Bldg_Corner_04", "SM_bankbuilding01" }, Bank, "a bank's name run together with another word");
	Expect({ "SM_Vault_Door", "SM_ATM_01" }, Bank, "a vault and a cash machine");
	Expect({ "SM_GarageDoor_Large" }, Garage, "a garage door");
	Expect({ "Auto_Mechanic_Sign" }, Garage, "a mechanic's sign");
	Expect({ "SM_Apartment_Entrance", "SM_Mailbox" }, Home, "an apartment block's door");
	Expect({ "SM_Gymnasium_Sign" }, Gym, "a gym's sign");
	Expect({ "SM_Deli_Awning", "SM_Storefront_Glass" }, Shop, "a deli");
	Expect({ "SM_Liquor_Sign", "SM_Storefront_Glass" }, Liquor, "a liquor store");
	Expect({ "SM_Restaurant_Awning" }, Diner, "a restaurant");
	Expect({ "SM_JewelryDisplay" }, Jeweller, "a jeweller's window");
	Expect({ "BP_OfficeLobby_02" }, Office, "an office's lobby");
	Expect({ "SM_Townhouse_Steps" }, House, "a townhouse's steps");
	Expect({ "SM_Warehouse_Wall" }, -1, "a warehouse is not a house");
	Expect({ "SM_Bldg_Corner_04", "SM_Window_Frame", "BP_StreetLight" }, -1, "a building's parts with no kind in their names: nothing to go by");
	Expect({ "SM_ParkingMeter", "SM_ATM_Wall" }, -1, "a parking meter and a cash machine on their own: nothing to go by");
	Expect({ "SM_Road_Embankment_02", "FX_Atmosphere_Haze" }, -1, "embankment is not a bank, nor atmosphere a cash machine");
	Expect({ "SM_Bank_Sign", "SM_Garage_Sign" }, -1, "a bank and a garage said as much: nothing to go by");
	Expect({ "SM_Bank_Sign", "SM_Bank_Door", "SM_Garage_Sign" }, Bank, "a bank said more than a garage");
	Expect({ "SM_Shop_Front", "SM_Store_Sign", "SM_Bank_Sign" }, Bank, "a bank's own word outweighs a shop's two");
	Expect({}, -1, "no names at all: nothing to go by");

	std::printf("the WHAT IS THIS PLACE? menu\n");
	for (int Guess = 0; Guess < NumPlaces; ++Guess)
	{
		bool bEach = ChoiceAt(Guess, 0) == Guess && ChoiceAt(Guess, NumPlaces) == -1;
		int Seen[NumPlaces] = {};
		for (int i = 0; i < NumPlaces; ++i)
		{
			const int P = ChoiceAt(Guess, i);
			if (P < 0 || P >= NumPlaces) bEach = false;
			else ++Seen[P];
		}
		for (int k = 0; k < NumPlaces; ++k) bEach = bEach && Seen[k] == 1;
		Check(bEach, std::string("guessing a ") + KindName(Guess) + ": the guess first, then every other kind once");
	}

	std::printf(Failed ? "\n%d FAILED\n" : "\nall passed\n", Failed);
	return Failed ? 1 : 0;
}
