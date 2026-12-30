// Walking through a building's door: where the door's leaf, you and the camera are, and what each building along a street is.
//
// Door space: x 0 is the building's wall and grows into the building, y 0 the middle of the doorway, z 0 the ground (cm). A shop front in the
// street and the room behind it share it, so a place on one side of the door has its twin on the other.
//
// Plain C++ (no Unreal), so that unreal/Tests/cpp/doors_test.cpp can check it without Unreal. SunsetCityDoors.cpp plays it.
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

#include "SunsetCityPlaces.h"

namespace SunsetDoorPath
{
	constexpr float HingeX = -13.5f, HingeY = 46.f, HalfDoor = 48.f, DoorHigh = 212.f;          // (as rooms2.mjs makes the leaf)
	constexpr float ViewIn = -11.f, ViewOut = -20.f;          // where the view of the other side stands: just behind the shut leaf, from either side
	constexpr float CrossIn = -14.f, CrossOut = -32.f;        // where the body goes over to the other side (its back, which the camera sees, not yet behind the view)
	constexpr float ViewGap = 16.f;                           // (the camera goes over this far before it would touch that view)
	constexpr float OpenDegrees = 88.f, OpenSeconds = 0.9f, ShutSeconds = 0.8f, ReachSeconds = 0.42f, CameraSeconds = 0.9f;
	constexpr float WalkSpeed = 165.f;
	constexpr float MarkIn = -84.f, MarkOut = 94.f;           // where you stand to open it, going in and coming out
	constexpr float EndIn = 142.f, EndOut = -152.f;           // where you are walked to
	constexpr float CameraHigh = 162.f, CameraSide = -34.f;
	constexpr float LongestWalk = 9.f;                        // (seconds: longer than this, and you are put at the end of it)

	inline float Clamp01(float V) { return V < 0.f ? 0.f : V > 1.f ? 1.f : V; }
	inline float Ease(float T) { T = Clamp01(T); return T * T * (3.f - 2.f * T); }

	// The leaf open this much (0 shut to 1): its turn (degrees), and where the leaf's own origin goes so that it turns about its hinge.
	inline void LeafAt(float Open, float& X, float& Y, float& Turn)
	{
		Turn = OpenDegrees * Ease(Open);
		const float A = Turn * 3.14159265358979f / 180.f, C = std::cos(A), S = std::sin(A);
		X = HingeX - (HingeX * C - HingeY * S);
		Y = HingeY - (HingeX * S + HingeY * C);
	}

	// How far behind you the camera is, from where you are: closing in as you go through, so that it comes through after you.
	inline float Behind(float BodyX, bool bIn)
	{
		const float T = bIn ? (BodyX - MarkIn) / (EndIn - MarkIn) : (BodyX - MarkOut) / (EndOut - MarkOut);
		const float U = Ease(T);
		return bIn ? 235.f + (130.f - 235.f) * U : 215.f + (118.f - 215.f) * U;
	}

	inline float CameraX(float BodyX, bool bIn) { return bIn ? BodyX - Behind(BodyX, true) : BodyX + Behind(BodyX, false); }

	// To one side of you, so that you see the door open, and in the middle of the doorway as it goes through.
	inline float CameraY(float CamX, bool bIn)
	{
		const float Off = std::fabs(CamX - (bIn ? ViewIn : ViewOut));
		return CameraSide * Ease((Off - 40.f) / 150.f) * (bIn ? 1.f : -1.f);
	}

	inline bool BodyOver(float BodyX, bool bIn) { return bIn ? BodyX > CrossIn : BodyX < CrossOut; }
	inline bool CameraOver(float CamX, bool bIn) { return bIn ? CamX > ViewIn - ViewGap : CamX < ViewOut + ViewGap; }

	// Whether something at (X, Y) is out of the way of the leaf (it shuts behind you only then).
	inline bool OffTheLeaf(float X, float Y, float Radius)
	{
		const float Dx = X - HingeX, Dy = Y - HingeY;
		return std::sqrt(Dx * Dx + Dy * Dy) > 2.f * HingeY + Radius;
	}

	// ---------------------------------------------------------------------------------------------------- what the buildings along a street are

	struct FMix { int Place; int Weight; float Apart; };          // how common a kind of place is, and how far it keeps from the next of its kind (cm)
	inline const std::vector<FMix>& Mix()
	{
		static const std::vector<FMix> List = {
			{ SunsetPlaces::Shop, 17, 6000.f }, { SunsetPlaces::Home, 15, 3500.f }, { SunsetPlaces::House, 15, 3500.f }, { SunsetPlaces::Office, 14, 5000.f },
			{ SunsetPlaces::Diner, 10, 9000.f }, { SunsetPlaces::Liquor, 9, 9000.f }, { SunsetPlaces::Jeweller, 6, 16000.f }, { SunsetPlaces::Bank, 5, 22000.f },
			{ SunsetPlaces::Garage, 5, 14000.f }, { SunsetPlaces::Gym, 4, 18000.f },
		};
		return List;
	}

	struct FNear { int Place; float Away; };          // a door already there: what it is, how far off (cm)

	// The same numbers for the same spot (to the metre), every game.
	inline uint32_t SeedOf(double X, double Y)
	{
		uint32_t H = uint32_t(int32_t(std::floor(X / 100.0))) * 73856093u ^ uint32_t(int32_t(std::floor(Y / 100.0))) * 19349663u;
		H ^= H >> 13;
		H *= 0x5bd1e995u;
		H ^= H >> 15;
		return H;
	}

	// What every neighbourhood should have one of before it has two of anything: the bank first, as it needs the widest wall.
	inline const std::vector<int>& Needed()
	{
		static const std::vector<int> List = {
			SunsetPlaces::Bank, SunsetPlaces::Jeweller, SunsetPlaces::Shop, SunsetPlaces::Gym, SunsetPlaces::Diner, SunsetPlaces::Liquor, SunsetPlaces::Garage, SunsetPlaces::Office,
		};
		return List;
	}

	// What a building is when its parts do not say: one of the kinds the neighbourhood (Near) has none of yet, else by how common each kind is,
	// leaving out those with one of their own kind too near and those not wanted here (Allowed, a bit for each place: a bank's front needs a wide
	// wall). When nothing is left, the allowed one farthest from its like. (bPlain: only a plain door fits here, so nothing the neighbourhood is
	// still looking for: that is worth a front of its own.)
	inline int PickPlace(uint32_t Seed, const std::vector<FNear>& Near, uint32_t Allowed, bool bPlain = false)
	{
		if (!bPlain) for (const int Place : Needed())
		{
			bool bHas = false;
			for (const FNear& N : Near) bHas = bHas || N.Place == Place;
			if (!bHas && (Allowed >> Place & 1u)) return Place;
		}
		int Total = 0, Spare = -1;
		float SpareRoom = -1.f;
		std::vector<int> Weights(Mix().size(), 0);
		for (size_t i = 0; i < Mix().size(); ++i)
		{
			const FMix& M = Mix()[i];
			if (!(Allowed >> M.Place & 1u)) continue;
			float Closest = 1.0e9f;
			for (const FNear& N : Near) if (N.Place == M.Place && N.Away < Closest) Closest = N.Away;
			if (Closest / M.Apart > SpareRoom) { SpareRoom = Closest / M.Apart; Spare = M.Place; }
			if (Closest < M.Apart) continue;
			Weights[i] = M.Weight;
			Total += M.Weight;
		}
		if (Total == 0) return Spare;
		int Roll = int(Seed % uint32_t(Total));
		for (size_t i = 0; i < Weights.size(); ++i)
		{
			if (Roll < Weights[i]) return Mix()[i].Place;
			Roll -= Weights[i];
		}
		return Spare;
	}

	// The name over the door.
	inline const char* NameOf(int Place, uint32_t Seed)
	{
		static const char* const Names[SunsetPlaces::NumPlaces][6] = {
			{ "CORNER MARKET", "SUNRISE FOODS", "DAILY GOODS", "PALM GROCERY", "QUICK STOP", "FRESH & CO" },
			{ "THE ALDEN", "MARLOWE COURT", "HARBOR HOUSE", "THE LINDEN", "ELM TERRACE", "THE WESTON" },
			{ "IRON SIDE GYM", "SOUTHPAW BOXING", "ROUND TWELVE", "HEAVY BAG CLUB", "CORNERMAN GYM", "KNUCKLE ROW" },
			{ "LOCK-UP GARAGE", "BAY 9 GARAGE", "TORQUE GARAGE", "NORTHSIDE GARAGE", "PIT LANE", "CITY GARAGE" },
			{ "FIRST SUNSET BANK", "UNION TRUST", "COASTAL SAVINGS", "MERIDIAN BANK", "CITY & HARBOR BANK", "PACIFIC TRUST" },
			{ "NIGHT OWL LIQUOR", "BOTTLE ROW", "GOLDEN CASK", "SUNSET LIQUOR", "THE CORK & CAN", "LAST CALL" },
			{ "ROSIE'S DINER", "THE BLUE PLATE", "SUNNY SIDE UP", "CHROME SPOON", "ROUTE 9 DINER", "HOTCAKES" },
			{ "AURELIA", "BELL & STONE", "HALE JEWELLERS", "THE GILDED ROOM", "CARAT HOUSE", "ORO" },
			{ "MARLIN & PIKE", "NORTHGATE LEGAL", "HOLT ACCOUNTING", "SUMMIT GROUP", "ARDEN PARTNERS", "KEYSTONE LETTINGS" },
			{ "No. 12", "No. 27", "No. 41", "No. 56", "No. 73", "No. 88" },
		};
		return Place >= 0 && Place < SunsetPlaces::NumPlaces ? Names[Place][(Seed >> 8) % 6u] : "";
	}
}
