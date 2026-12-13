// How the weapons in the player's hand look: each one built from simple shapes (boxes, tubes and balls), and each with its own skin.
//
// Plain C++ (no Unreal), so that unreal/Tests/cpp/guns_test.cpp can check the models without Unreal. SunsetCityGuns.cpp builds them: the
// rocket launcher always (Lyra has none), the others when Lyra's own models are not there. Lyra's models get the skin of the weapon too.
//
// A model's space is in centimetres: x along the barrel, z up (the top of the gun, the index finger's side), and the origin in the middle of
// the palm, where the hand holds the grip.
#pragma once

namespace SunsetGunLooks
{
	enum class EShape : unsigned char { Box, Tube, Ball };          // (a tube lies along x; a ball is stretched to its sizes)

	struct FPart
	{
		EShape Shape;
		float X, Y, Z;            // its middle
		float Long, Wide, High;   // its size along x, y and z
		float Pitch;              // tilted about y, in degrees (positive: its front end up)
		int Paint;                // which of the look's paints
		bool bRound = false;      // the round in the gun (the rocket): shown only while it is loaded
	};

	// A paint: a colour, with blotches of a second colour (a camouflage) if Blotch is more than 0 (their size, in centimetres).
	struct FPaint
	{
		float R, G, B;
		float R2, G2, B2;
		float Blotch;
		float Metal, Rough;
	};

	struct FLook
	{
		const char* Skin;         // what the skin is called
		const FPaint* Paints;
		int NumPaints;
		const FPart* Parts;
		int NumParts;
		float MuzzleX, MuzzleZ;   // where a shot leaves it (0, 0: not a gun)
	};

	namespace Detail
	{
		using S = EShape;

		// 1: the pistol. Gold, with walnut grips.
		static const FPaint PistolPaints[] = {
			{ 1.00f, 0.77f, 0.34f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.28f },          // gold
			{ 0.13f, 0.055f, 0.022f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.5f },         // walnut
			{ 0.06f, 0.06f, 0.065f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.35f },         // dark steel
		};
		static const FPart PistolParts[] = {
			{ S::Box, 6.0f, 0.f, 5.9f, 19.f, 2.8f, 3.0f, 0.f, 0 },            // the slide
			{ S::Box, 7.5f, 0.f, 3.6f, 14.f, 2.6f, 1.8f, 0.f, 0 },            // the frame
			{ S::Box, -1.4f, 0.f, -1.4f, 3.3f, 3.0f, 10.5f, -16.f, 1 },       // the grip
			{ S::Box, -2.9f, 0.f, -6.9f, 3.8f, 3.1f, 0.8f, -16.f, 2 },        // the magazine's base
			{ S::Box, 4.2f, 0.f, 1.0f, 5.2f, 0.7f, 0.7f, 0.f, 0 },            // the trigger guard
			{ S::Box, 6.5f, 0.f, 2.0f, 0.7f, 0.7f, 2.4f, 0.f, 0 },
			{ S::Box, 3.0f, 0.f, 2.1f, 0.6f, 0.5f, 1.8f, -10.f, 2 },          // the trigger
			{ S::Tube, 15.9f, 0.f, 6.2f, 1.0f, 1.3f, 1.3f, 0.f, 2 },          // the barrel's end
			{ S::Box, -2.6f, 0.f, 7.75f, 0.8f, 2.0f, 0.7f, 0.f, 2 },          // the sights
			{ S::Box, 14.6f, 0.f, 7.75f, 0.8f, 0.5f, 0.7f, 0.f, 2 },
			{ S::Box, -4.0f, 0.f, 6.3f, 1.0f, 1.0f, 1.6f, 20.f, 2 },          // the hammer
		};

		// 2: the submachine gun. Arctic camouflage.
		static const FPaint SmgPaints[] = {
			{ 0.74f, 0.77f, 0.80f, 0.30f, 0.32f, 0.36f, 4.f, 0.1f, 0.55f },   // white with grey blotches
			{ 0.025f, 0.025f, 0.027f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.5f },        // black
			{ 0.06f, 0.06f, 0.065f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.35f },         // dark steel
		};
		static const FPart SmgParts[] = {
			{ S::Box, 5.5f, 0.f, 6.0f, 26.f, 3.6f, 6.0f, 0.f, 0 },            // the body
			{ S::Box, 21.f, 0.f, 5.6f, 7.f, 3.2f, 2.6f, 0.f, 0 },             // the hand guard
			{ S::Tube, 25.f, 0.f, 7.2f, 13.f, 1.8f, 1.8f, 0.f, 2 },           // the barrel
			{ S::Tube, 32.3f, 0.f, 7.2f, 2.6f, 2.6f, 2.6f, 0.f, 1 },          // the muzzle
			{ S::Box, 5.f, 0.f, 9.5f, 16.f, 2.0f, 1.0f, 0.f, 1 },             // the rail and sights
			{ S::Box, 17.f, 0.f, 10.f, 1.2f, 1.0f, 2.0f, 0.f, 1 },
			{ S::Box, -3.5f, 0.f, 10.8f, 2.0f, 2.2f, 1.8f, 0.f, 1 },
			{ S::Box, -2.2f, 0.f, -1.0f, 3.3f, 3.0f, 9.5f, -14.f, 1 },        // the grip
			{ S::Box, 10.f, 0.f, -3.8f, 3.2f, 2.6f, 14.f, 6.f, 1 },           // the magazine
			{ S::Box, 3.8f, 0.f, 1.3f, 5.2f, 0.7f, 0.7f, 0.f, 1 },            // the trigger guard
			{ S::Box, -16.5f, 0.f, 7.0f, 18.f, 1.4f, 1.4f, 0.f, 2 },          // the folding stock
			{ S::Box, -15.5f, 0.f, 3.8f, 16.f, 1.4f, 1.2f, 0.f, 2 },
			{ S::Box, -25.8f, 0.f, 4.8f, 1.6f, 3.4f, 9.5f, 0.f, 1 },
		};

		// 3: the pump shotgun. Desert camouflage.
		static const FPaint ShotgunPaints[] = {
			{ 0.52f, 0.40f, 0.24f, 0.24f, 0.16f, 0.08f, 7.f, 0.f, 0.7f },     // tan with brown blotches
			{ 0.025f, 0.025f, 0.027f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.5f },        // black
			{ 0.06f, 0.06f, 0.065f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.35f },         // dark steel
		};
		static const FPart ShotgunParts[] = {
			{ S::Box, 8.5f, 0.f, 6.6f, 20.f, 4.0f, 7.2f, 0.f, 0 },            // the body
			{ S::Tube, 44.f, 0.f, 8.6f, 52.f, 2.4f, 2.4f, 0.f, 2 },           // the barrel
			{ S::Tube, 36.f, 0.f, 5.3f, 36.f, 2.3f, 2.3f, 0.f, 2 },           // the magazine tube
			{ S::Box, 37.f, 0.f, 5.3f, 17.f, 4.4f, 4.2f, 0.f, 0 },            // the pump
			{ S::Box, 54.5f, 0.f, 6.9f, 2.0f, 2.6f, 5.6f, 0.f, 2 },           // the band
			{ S::Box, 69.3f, 0.f, 10.0f, 0.6f, 0.6f, 0.6f, 0.f, 1 },          // the bead
			{ S::Box, -0.5f, 0.f, -0.4f, 3.6f, 3.3f, 9.0f, -20.f, 0 },        // the grip
			{ S::Box, -21.f, 0.f, 3.6f, 36.f, 3.8f, 7.6f, 6.f, 0 },           // the stock
			{ S::Box, -39.4f, 0.f, 1.8f, 1.8f, 4.0f, 10.5f, 6.f, 1 },         // the butt pad
			{ S::Box, 7.f, 0.f, 1.8f, 6.0f, 0.8f, 0.8f, 0.f, 1 },            // the trigger guard
			{ S::Box, 6.5f, 0.f, 2.8f, 0.6f, 0.5f, 1.8f, -10.f, 2 },          // the trigger
		};

		// 4: the rocket launcher. Woodland green, with a sand-coloured rocket.
		static const FPaint LauncherPaints[] = {
			{ 0.13f, 0.16f, 0.06f, 0.035f, 0.045f, 0.02f, 10.f, 0.f, 0.75f },  // olive with dark green blotches
			{ 0.02f, 0.02f, 0.02f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.6f },           // black
			{ 0.42f, 0.36f, 0.22f, 0.f, 0.f, 0.f, 0.f, 0.2f, 0.55f },         // sand
			{ 0.04f, 0.05f, 0.025f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.6f },          // dark olive
			{ 0.50f, 0.04f, 0.03f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.5f },           // red
		};
		static const FPart LauncherParts[] = {
			{ S::Tube, 6.f, 0.f, 10.f, 108.f, 10.f, 10.f, 0.f, 0 },           // the tube
			{ S::Tube, 61.5f, 0.f, 10.f, 5.f, 12.f, 12.f, 0.f, 3 },           // its front
			{ S::Tube, -52.f, 0.f, 10.f, 9.f, 13.5f, 13.5f, 0.f, 3 },         // the flare at the back
			{ S::Tube, -57.f, 0.f, 10.f, 1.5f, 14.5f, 14.5f, 0.f, 1 },
			{ S::Tube, -20.f, 0.f, 10.f, 3.f, 10.6f, 10.6f, 0.f, 3 },         // bands
			{ S::Tube, 38.f, 0.f, 10.f, 3.f, 10.6f, 10.6f, 0.f, 3 },
			{ S::Tube, 68.f, 0.f, 10.f, 8.f, 8.4f, 8.4f, 0.f, 2, true },      // the rocket's warhead
			{ S::Ball, 72.f, 0.f, 10.f, 22.f, 8.4f, 8.4f, 0.f, 2, true },     // its nose
			{ S::Tube, 84.f, 0.f, 10.f, 3.f, 1.2f, 1.2f, 0.f, 4, true },      // its fuse
			{ S::Box, -1.0f, 0.f, 0.2f, 3.4f, 3.2f, 10.f, -14.f, 1 },         // the grip
			{ S::Box, 1.5f, 0.f, 4.6f, 9.f, 2.6f, 1.6f, 0.f, 1 },
			{ S::Box, 3.6f, 0.f, 1.4f, 5.4f, 0.7f, 0.7f, 0.f, 1 },            // the trigger guard
			{ S::Box, 2.6f, 0.f, 2.6f, 0.6f, 0.5f, 1.8f, -10.f, 3 },          // the trigger
			{ S::Box, 25.f, 0.f, 0.8f, 3.2f, 3.0f, 8.5f, -8.f, 1 },           // the front grip
			{ S::Box, 25.f, 0.f, 4.6f, 5.f, 2.6f, 1.6f, 0.f, 1 },
			{ S::Box, 14.f, 0.f, 16.9f, 8.f, 2.6f, 3.6f, 0.f, 1 },            // the sight
			{ S::Tube, 9.9f, 0.f, 17.2f, 0.4f, 2.0f, 2.0f, 0.f, 3 },
			{ S::Box, -27.f, 0.f, 4.0f, 16.f, 3.6f, 3.2f, 0.f, 1 },           // the shoulder rest
		};

		// 5: the knife. Patterned steel, a black handle.
		static const FPaint KnifePaints[] = {
			{ 0.62f, 0.63f, 0.66f, 0.36f, 0.37f, 0.40f, 1.2f, 1.f, 0.25f },   // patterned steel
			{ 0.03f, 0.03f, 0.03f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.6f },           // black
			{ 0.15f, 0.15f, 0.16f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.35f },          // steel
		};
		static const FPart KnifeParts[] = {
			{ S::Box, 0.5f, 0.f, 0.f, 11.f, 2.2f, 3.0f, 0.f, 1 },             // the handle
			{ S::Box, 6.5f, 0.f, 0.f, 1.0f, 2.6f, 5.0f, 0.f, 2 },             // the guard
			{ S::Box, 14.5f, 0.f, 0.4f, 15.f, 0.4f, 3.0f, 0.f, 0 },           // the blade
			{ S::Box, 22.f, 0.f, 0.4f, 2.12f, 0.38f, 2.12f, 45.f, 0 },        // its point
			{ S::Box, -5.6f, 0.f, 0.f, 1.2f, 2.4f, 3.2f, 0.f, 2 },            // the pommel
		};

		template <typename T, int N> constexpr int Count(const T (&)[N]) { return N; }

		static const FLook Looks[] = {
			{ "Gold", PistolPaints, Count(PistolPaints), PistolParts, Count(PistolParts), 16.4f, 6.2f },
			{ "Arctic", SmgPaints, Count(SmgPaints), SmgParts, Count(SmgParts), 33.6f, 7.2f },
			{ "Desert", ShotgunPaints, Count(ShotgunPaints), ShotgunParts, Count(ShotgunParts), 70.f, 8.6f },
			{ "Woodland", LauncherPaints, Count(LauncherPaints), LauncherParts, Count(LauncherParts), 64.f, 10.f },
			{ "Damascus", KnifePaints, Count(KnifePaints), KnifeParts, Count(KnifeParts), 0.f, 0.f },
		};
	}

	// The look of a weapon (1 pistol, 2 submachine gun, 3 shotgun, 4 rocket launcher, 5 knife), or null (0: fists).
	inline const FLook* LookOf(int Weapon)
	{
		return (Weapon >= 1 && Weapon <= 5) ? &Detail::Looks[Weapon - 1] : nullptr;
	}
}
