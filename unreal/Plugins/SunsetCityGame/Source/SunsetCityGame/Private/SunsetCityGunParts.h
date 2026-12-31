// The guns' real models: the parts each is put together from, how it lies in the hands, and what moves when (the slide, the bolt, the pump,
// the magazine). No Unreal in here: unreal/Tests/cpp/gunparts_test.cpp checks it on its own.
//
// Each part is a model of its own (unreal/tools/interiors/catalog.mjs lists them; unreal/CREDITS.md says who made them), so it can move: a
// shot throws the slide back, a reload takes the magazine out and puts another in. The gun's own frame: centimetres from the middle of its
// grip, x along the barrel, y to its right, z up. How it lies in the right hand, where the left hand holds it and how the fingers close round
// it were worked out from the models and from a MetaHuman's own hand (the bones of its fingers against the gun's surface).
#pragma once

#include "SunsetCityMoves.h"

#include <algorithm>
#include <cmath>

namespace SunsetGunParts
{
	using SunsetMoves::FFingers;
	using SunsetMoves::FLeft;
	using SunsetMoves::FMove;
	using SunsetMoves::FVec;
	using SunsetMoves::Make;

	enum class EDoes { Body, Slide, Mag, Bolt, Handle, Pump, Rocket, Pin };

	// A part: its model, what it does, and where the model's own origin (the middle of its box, at the bottom) goes on the gun.
	struct FPart
	{
		const char* Mesh;
		EDoes Does;
		double X, Y, Z;
	};

	// Where the left hand is during a reload, at a moment of it (0 its start, 1 its end), and how surely (0: wherever the move itself has
	// the hand; 1: there). The hand's palm, its knuckles' way and its index finger's side, in the gun's own frame.
	struct FKey
	{
		double At, Weight;
		double Hand[9];
	};

	struct FKit
	{
		const char* Name;
		const FPart* Parts;
		int NumParts;
		double Barrel[6], Grip[3];          // in the right hand's own directions (SunsetMoves::FMove: GunBarrel, GunTop; GunAt)
		const double* RightFingers;
		bool bLeft;                         // the left hand holds it too, there
		double Left[9];
		const double* LeftFingers;          // (none: as the move that holds it has them)
		double Muzzle[3], Port[3];          // the end of the barrel; where a spent case comes out (a launcher: the flame at its back)
		double Travel, HandleTravel;        // how far back the slide, the bolt or the pump goes; the cocking handle
		const FKey* Reload;
		int NumReload;
		double Grab, Out, New, In;          // the reload: the left hand takes hold of the magazine, it is gone, a new one is in the left hand, it is in the gun
		double Leave, Gone;                // from when to when the reload's own move lets go of the body: its end is done with the gun held as it is again
	};

	inline const FPart PistolParts[] = {
		{ "SCM_g_pistol_body_X", EDoes::Body, 6.124, 0.0, -4.167 },
		{ "SCM_g_pistol_slide_X", EDoes::Slide, 6.511, 0.0, 4.897 },
		{ "SCM_g_pistol_mag_X", EDoes::Mag, 0.967, 0.0, -4.984 },
	};
	inline const double PistolRight[45] = {
		0.640, 0.407, 0.652, 0.828, 0.132, 0.545, 0.890, -0.032, 0.455,
		0.829, 0.0, 0.559, 0.777, 0.0, 0.629, 0.734, 0.0, 0.679,
		0.656, -0.030, 0.754, 0.131, -0.030, 0.991, -0.870, -0.030, 0.492,
		0.636, 0.020, 0.771, 0.104, 0.020, 0.994, -0.917, 0.020, 0.399,
		0.674, 0.060, 0.736, 0.382, 0.060, 0.922, -0.341, 0.060, 0.938,
	};
	inline const FPart SmgParts[] = {
		{ "SCM_g_smg_body_X", EDoes::Body, 5.408, 0.0, -4.891 },
		{ "SCM_g_smg_mag_X", EDoes::Mag, 16.363, 0.0, -9.707 },
		{ "SCM_g_smg_bolt_X", EDoes::Bolt, 11.007, 0.0, 11.371 },
		{ "SCM_g_smg_handle_X", EDoes::Handle, 26.435, -1.579, 12.094 },
	};
	inline const double SmgRight[45] = {
		0.633, 0.380, 0.675, 0.927, 0.122, 0.354, 0.989, -0.029, 0.144,
		0.946, 0.0, 0.326, 0.875, 0.0, 0.485, 0.804, 0.0, 0.595,
		0.615, -0.030, 0.788, -0.182, -0.030, 0.983, -0.995, -0.030, 0.096,
		0.462, 0.020, 0.887, -0.156, 0.020, 0.988, -0.992, 0.020, 0.122,
		0.292, 0.060, 0.955, -0.052, 0.060, 0.997, -0.573, 0.060, 0.818,
	};
	inline const double SmgLeft[45] = {
		0.620, 0.620, 0.481, 0.445, 0.754, 0.483, 0.333, 0.816, 0.473,
		0.973, -0.100, 0.207, 0.520, -0.100, 0.848, -0.497, -0.100, 0.862,
		0.760, -0.030, 0.649, 0.182, -0.030, 0.983, -0.743, -0.030, 0.669,
		0.284, 0.030, 0.958, 0.078, 0.030, 0.997, -0.026, 0.030, 0.999,
		-0.078, 0.100, 0.992, -0.283, 0.100, 0.954, -0.381, 0.100, 0.919,
	};
	inline const FPart ShotgunParts[] = {
		{ "SCM_g_shotgun_body_X", EDoes::Body, 19.245, 0.0, -5.830 },
		{ "SCM_g_shotgun_pump_X", EDoes::Pump, 26.016, 0.0, 5.512 },
	};
	inline const double ShotgunRight[45] = {
		0.638, 0.540, 0.549, 0.961, 0.136, 0.243, 0.995, -0.092, 0.050,
		0.999, 0.0, -0.035, 0.731, 0.0, 0.682, 0.229, 0.0, 0.973,
		0.814, -0.030, 0.580, -0.522, -0.030, 0.852, -0.906, -0.030, 0.422,
		0.675, 0.020, 0.737, -0.477, 0.020, 0.879, -0.998, 0.020, -0.061,
		0.674, 0.060, 0.736, -0.233, 0.060, 0.971, -0.730, 0.060, 0.681,
	};
	inline const double ShotgunLeft[45] = {
		0.667, 0.572, 0.477, 0.586, 0.552, 0.593, 0.532, 0.534, 0.657,
		0.973, -0.100, 0.207, 0.357, -0.100, 0.929, -0.520, -0.100, 0.848,
		0.824, -0.030, 0.566, -0.078, -0.030, 0.997, -0.669, -0.030, 0.743,
		0.688, 0.030, 0.725, 0.233, 0.030, 0.972, -0.793, 0.030, 0.609,
		0.606, 0.100, 0.789, 0.428, 0.100, 0.898, 0.130, 0.100, 0.987,
	};
	inline const FPart RocketParts[] = {
		{ "SCM_g_rocket_body_X", EDoes::Body, -26.260, 0.0, -6.452 },
		{ "SCM_g_rocket_rocket_X", EDoes::Rocket, 28.099, -0.103, 6.304 },
	};
	inline const double RocketRight[45] = {
		0.480, 0.554, 0.680, 0.897, 0.167, 0.410, 0.976, -0.056, 0.211,
		0.935, 0.148, 0.322, 0.273, 0.148, 0.951, -0.422, 0.148, 0.894,
		0.675, -0.030, 0.737, -0.104, -0.030, 0.994, -0.798, -0.030, 0.602,
		0.731, 0.020, 0.682, 0.454, 0.020, 0.891, -0.731, 0.020, 0.682,
		0.748, 0.060, 0.661, 0.476, 0.060, 0.877, 0.398, 0.060, 0.915,
	};
	inline const double RocketLeft[45] = {
		0.371, 0.928, 0.037, 0.323, 0.946, 0.025, 0.294, 0.956, 0.018,
		-0.078, -0.100, 0.992, -0.973, -0.100, 0.207, -0.990, -0.100, 0.104,
		-0.078, -0.030, 0.997, -0.902, -0.030, 0.430, -0.942, -0.030, 0.334,
		-0.052, 0.030, 0.998, -0.824, 0.030, 0.566, -0.878, 0.030, 0.477,
		0.026, 0.100, 0.995, -0.497, 0.100, 0.862, -0.961, 0.100, 0.258,
	};
	inline const FPart KnifeParts[] = {
		{ "SCM_g_knife_body_X", EDoes::Body, 8.900, 0.0, -3.125 },
	};
	inline const double KnifeRight[45] = {
		0.852, 0.243, 0.463, 0.877, 0.224, 0.426, 0.890, 0.212, 0.403,
		0.961, -0.100, 0.258, 0.542, -0.100, 0.835, 0.452, -0.100, 0.887,
		0.777, -0.030, 0.629, -0.026, -0.030, 0.999, -0.942, -0.030, 0.334,
		0.544, 0.030, 0.838, -0.383, 0.030, 0.923, -0.999, 0.030, -0.026,
		0.156, 0.100, 0.983, -0.332, 0.100, 0.938, -0.968, 0.100, 0.232,
	};
	inline const FPart GrenadeParts[] = {
		{ "SCM_g_grenade_body_X", EDoes::Body, 0.0, 0.0, -3.200 },
		{ "SCM_g_grenade_pin_X", EDoes::Pin, -1.220, -0.592, 1.859 },
	};
	inline const double GrenadeRight[45] = {
		0.716, 0.537, 0.447, 0.622, 0.638, 0.455, 0.560, 0.692, 0.456,
		0.595, -0.215, 0.775, -0.178, -0.215, 0.960, -0.653, -0.215, 0.726,
		0.758, -0.070, 0.648, -0.052, -0.070, 0.996, -0.565, -0.070, 0.822,
		0.900, 0.080, 0.429, 0.207, 0.080, 0.975, -0.382, 0.080, 0.921,
		0.950, 0.215, 0.228, 0.672, 0.215, 0.708, 0.350, 0.215, 0.912,
	};

	// The left hand through each reload. (A pistol's magazine drops out by itself; a submachine gun's is pulled out and thrown down, and its
	// handle on the left is pulled back and let go; a pump shotgun takes its shells one at a time, from below; a rocket goes in at the front.)
	inline const FKey PistolReload[] = {
		{ 0.00, 0.0, { -1.1, 0.2, -11.2, 0.71, 0.51, 0.49, 0.51, -0.85, 0.13 } },
		{ 0.41, 0.0, { -4.4, -1.5, -24.0, 0.71, 0.51, 0.49, 0.51, -0.85, 0.13 } },
		{ 0.46, 1.0, { -4.4, 0.0, -21.0, 0.71, 0.51, 0.49, 0.51, -0.85, 0.13 } },
		{ 0.50, 1.0, { -1.3, 0.0, -10.4, 0.71, 0.51, 0.49, 0.51, -0.85, 0.13 } },
		{ 0.525, 1.0, { -1.3, 0.0, -10.4, 0.71, 0.51, 0.49, 0.51, -0.85, 0.13 } },
		{ 0.60, 0.0, { 3.4, -3.6, 10.9, -0.11, 0.85, 0.51, -0.94, -0.25, 0.22 } },
		{ 0.67, 1.0, { 3.2, -3.5, 10.7, -0.11, 0.85, 0.51, -0.94, -0.25, 0.22 } },
		{ 0.72, 1.0, { -0.6, -3.5, 10.7, -0.11, 0.85, 0.51, -0.94, -0.25, 0.22 } },
		{ 0.77, 0.0, { -4.5, -4.5, 11.5, -0.11, 0.85, 0.51, -0.94, -0.25, 0.22 } },
	};
	inline const FKey SmgReload[] = {
		{ 0.00, 0.0, { 15.6, -4.6, -5.2, 0.62, 0.52, 0.58, -0.64, -0.05, 0.76 } },
		{ 0.10, 1.0, { 15.6, -4.6, -5.2, 0.62, 0.52, 0.58, -0.64, -0.05, 0.76 } },
		{ 0.14, 1.0, { 15.6, -4.6, -5.2, 0.62, 0.52, 0.58, -0.64, -0.05, 0.76 } },
		{ 0.18, 1.0, { 17.8, -6.0, -16.5, 0.62, 0.52, 0.58, -0.64, -0.05, 0.76 } },
		{ 0.24, 0.0, { 19.0, -14.0, -26.0, 0.62, 0.52, 0.58, -0.64, -0.05, 0.76 } },
		{ 0.38, 0.0, { 18.0, -10.0, -24.0, 0.62, 0.52, 0.58, -0.64, -0.05, 0.76 } },
		{ 0.42, 1.0, { 17.8, -5.4, -16.5, 0.62, 0.52, 0.58, -0.64, -0.05, 0.76 } },
		{ 0.45, 1.0, { 15.6, -4.6, -5.2, 0.62, 0.52, 0.58, -0.64, -0.05, 0.76 } },
		{ 0.48, 1.0, { 15.6, -4.6, -5.2, 0.62, 0.52, 0.58, -0.64, -0.05, 0.76 } },
		{ 0.60, 1.0, { 27.4, -9.0, 13.6, 0.10, 0.72, 0.69, 0.98, -0.18, 0.05 } },
		{ 0.64, 1.0, { 26.6, -8.2, 12.6, 0.10, 0.72, 0.69, 0.98, -0.18, 0.05 } },
		{ 0.70, 1.0, { 18.6, -8.2, 12.6, 0.10, 0.72, 0.69, 0.98, -0.18, 0.05 } },
		{ 0.735, 1.0, { 16.0, -10.5, 14.0, 0.10, 0.72, 0.69, 0.98, -0.18, 0.05 } },
		{ 0.86, 1.0, { 25.27, -4.75, 6.47, 0.522, 0.742, -0.421, 0.796, -0.328, 0.507 } },
		{ 1.00, 1.0, { 25.27, -4.75, 6.47, 0.522, 0.742, -0.421, 0.796, -0.328, 0.507 } },
	};
	inline const FKey ShotgunReload[] = {
		{ 0.00, 1.0, { 31.0, -4.66, 6.26, 0.498, 0.762, -0.415, 0.819, -0.327, 0.472 } },
		{ 0.16, 1.0, { 2.0, -24.0, -20.0, 0.30, 0.25, -0.92, 0.20, 0.93, 0.32 } },
		{ 0.25, 1.0, { 7.6, -6.2, -3.4, 0.62, 0.50, 0.60, 0.55, -0.83, 0.10 } },
		{ 0.30, 1.0, { 10.4, -4.4, -0.6, 0.62, 0.50, 0.60, 0.55, -0.83, 0.10 } },
		{ 0.39, 1.0, { 2.0, -24.0, -20.0, 0.30, 0.25, -0.92, 0.20, 0.93, 0.32 } },
		{ 0.47, 1.0, { 7.6, -6.2, -3.4, 0.62, 0.50, 0.60, 0.55, -0.83, 0.10 } },
		{ 0.52, 1.0, { 10.4, -4.4, -0.6, 0.62, 0.50, 0.60, 0.55, -0.83, 0.10 } },
		{ 0.60, 1.0, { 2.0, -24.0, -20.0, 0.30, 0.25, -0.92, 0.20, 0.93, 0.32 } },
		{ 0.68, 1.0, { 7.6, -6.2, -3.4, 0.62, 0.50, 0.60, 0.55, -0.83, 0.10 } },
		{ 0.73, 1.0, { 10.4, -4.4, -0.6, 0.62, 0.50, 0.60, 0.55, -0.83, 0.10 } },
		{ 0.81, 1.0, { 31.0, -4.66, 6.26, 0.498, 0.762, -0.415, 0.819, -0.327, 0.472 } },
		{ 0.86, 1.0, { 24.5, -4.66, 6.26, 0.498, 0.762, -0.415, 0.819, -0.327, 0.472 } },
		{ 0.90, 1.0, { 31.0, -4.66, 6.26, 0.498, 0.762, -0.415, 0.819, -0.327, 0.472 } },
		{ 1.00, 1.0, { 31.0, -4.66, 6.26, 0.498, 0.762, -0.415, 0.819, -0.327, 0.472 } },
	};
	inline const FKey RocketReload[] = {
		{ 0.00, 0.0, { 32.0, -5.6, 8.0, 0.35, 0.72, 0.60, 0.90, -0.40, -0.05 } },
		{ 0.38, 0.0, { 74.0, -7.0, 8.0, 0.35, 0.72, 0.60, 0.90, -0.40, -0.05 } },
		{ 0.48, 1.0, { 68.0, -5.6, 8.0, 0.35, 0.72, 0.60, 0.90, -0.40, -0.05 } },
		{ 0.61, 1.0, { 32.0, -5.6, 8.0, 0.35, 0.72, 0.60, 0.90, -0.40, -0.05 } },
		{ 0.65, 1.0, { 32.0, -5.6, 8.0, 0.35, 0.72, 0.60, 0.90, -0.40, -0.05 } },
		{ 0.72, 0.6, { 12.0, -16.0, 0.0, 0.60, 0.70, 0.40, 0.60, -0.70, 0.40 } },
		{ 0.84, 0.0, { -10.0, -12.0, 0.0, 0.80, 0.58, 0.12, -0.08, -0.05, 1.0 } },
		{ 1.00, 0.0, { -10.0, -12.0, 0.0, 0.80, 0.58, 0.12, -0.08, -0.05, 1.0 } },
	};

	inline const FKit Kits[] = {
		{ "Pistol", PistolParts, 3, { 0.943, -0.092, 0.318, 0.106, 0.994, -0.028 }, { 0.897, 0.042, 0.449 },
		  PistolRight, true, { -0.500, -2.900, -1.900, 0.860, 0.500, -0.100, 0.100, -0.300, 0.950 }, nullptr,
		  { 15.8, 0.0, 7.1 }, { 6.6, 1.6, 8.4 }, 3.8, 0.0, PistolReload, 9, 0.18, 0.18, 0.34, 0.50, 2.0, 2.0 },
		{ "SMG", SmgParts, 4, { 0.989, -0.145, 0.026, 0.146, 0.988, -0.042 }, { 0.939, 0.147, 0.449 },
		  SmgRight, true, { 25.273, -4.751, 6.471, 0.521, 0.742, -0.421, 0.821, -0.302, 0.484 }, SmgLeft,
		  { 39.3, 0.0, 11.0 }, { 9.0, 2.0, 12.4 }, 6.5, 8.0, SmgReload, 15, 0.13, 0.21, 0.35, 0.45, 0.50, 0.60 },
		{ "Shotgun", ShotgunParts, 2, { 0.989, -0.145, 0.026, 0.146, 0.988, -0.042 }, { 0.855, -0.161, 0.343 },
		  ShotgunRight, true, { 31.000, -4.663, 6.265, 0.499, 0.758, -0.419, 0.839, -0.301, 0.454 }, ShotgunLeft,
		  { 68.9, 0.0, 10.7 }, { 17.5, 2.0, 9.6 }, 6.5, 0.0, ShotgunReload, 14, 2.0, 2.0, 2.0, 2.0, 0.75, 0.84 },
		{ "Rocket", RocketParts, 2, { 0.968, 0.0, 0.250, 0.0, 1.000, 0.0 }, { 0.981, 0.119, 0.449 },
		  RocketRight, true, { -13.024, -7.278, 0.860, 0.804, 0.583, 0.121, -0.101, -0.066, 0.993 }, RocketLeft,
		  { 57.3, 0.0, 10.5 }, { -75.0, 0.0, 10.5 }, 0.0, 0.0, RocketReload, 8, 2.0, 2.0, 0.30, 0.61, 2.0, 2.0 },
		{ "Knife", KnifeParts, 1, { 0.740, 0.669, 0.074, -0.666, 0.743, -0.067 }, { 0.987, 0.056, 0.385 },
		  KnifeRight, false, { 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0 }, nullptr,
		  { 24.0, 0.0, 0.0 }, { 0.0, 0.0, 0.0 }, 0.0, 0.0, nullptr, 0, 2.0, 2.0, 2.0, 2.0, 2.0, 2.0 },
		{ "Grenade", GrenadeParts, 2, { 0.980, -0.200, 0.0, 0.200, 0.980, 0.0 }, { 1.006, -0.082, 0.491 },
		  GrenadeRight, false, { 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0 }, nullptr,
		  { 0.0, 0.0, 0.0 }, { 0.0, 0.0, 0.0 }, 0.0, 0.0, nullptr, 0, 2.0, 2.0, 2.0, 2.0, 2.0, 2.0 },
	};
	inline constexpr int NumKits = 6, Knife = 5, Grenade = 6;

	// The kit of a weapon as the game numbers them (1 the pistol, 2 the submachine gun, 3 the shotgun, 4 the rocket launcher, 5 the knife, 6 a
	// grenade), or none.
	inline const FKit* KitOf(int Weapon) { return Weapon >= 1 && Weapon <= NumKits ? &Kits[Weapon - 1] : nullptr; }

	inline FVec V3(const double* V) { return Make(V[0], V[1], V[2]); }

	// A move that holds the gun: how the gun lies in the hand, and (bBoth) where the left hand and its fingers go.
	inline void Fit(FMove& M, const FKit& Kit, bool bBoth)
	{
		M.bGun = true;
		M.GunBarrel = SunsetMoves::Unit(V3(Kit.Barrel), Make(1, 0, 0));
		M.GunTop = SunsetMoves::Unit(SunsetMoves::Flat(V3(Kit.Barrel + 3), M.GunBarrel), Make(0, 1, 0));
		M.GunAt = V3(Kit.Grip);
		M.Fingers[1] = SunsetMoves::FingersOf(Kit.RightFingers);
		if (!bBoth) return;
		if (Kit.bLeft) M.Left = SunsetMoves::LeftOf(Kit.Left);
		if (Kit.LeftFingers) M.Fingers[0] = SunsetMoves::FingersOf(Kit.LeftFingers);
	}

	inline double Ease(double A) { A = std::fmin(1.0, std::fmax(0.0, A)); return A * A * (3.0 - 2.0 * A); }

	// Where the left hand goes at Share (0..1) of a reload, and how surely: false if the move alone says.
	inline bool ReloadHand(const FKit& Kit, double Share, FLeft& Out, double& Weight)
	{
		Weight = 0.0;
		if (!Kit.Reload || Kit.NumReload < 1) return false;
		// (after the last of them, back to where the hand holds the gun: the move's own end)
		if (Share <= Kit.Reload[0].At) { Out = SunsetMoves::LeftOf(Kit.Reload[0].Hand); Weight = Kit.Reload[0].Weight; return Weight > 0.0; }
		for (int I = 1; I < Kit.NumReload; ++I)
		{
			const FKey &K0 = Kit.Reload[I - 1], &K1 = Kit.Reload[I];
			if (Share > K1.At) continue;
			const double A = Ease((Share - K0.At) / std::fmax(1e-6, K1.At - K0.At));
			Out = SunsetMoves::Mix(SunsetMoves::LeftOf(K0.Hand), SunsetMoves::LeftOf(K1.Hand), A);
			Weight = K0.Weight + (K1.Weight - K0.Weight) * A;
			return Weight > 0.0;
		}
		const FKey& Last = Kit.Reload[Kit.NumReload - 1];
		Out = SunsetMoves::LeftOf(Last.Hand);
		Weight = Last.Weight * (1.0 - Ease((Share - Last.At) / std::fmax(1e-6, 1.0 - Last.At)));
		return Weight > 0.0;
	}

	// How much of the body a reload's own move has at Share (0..1) of it.
	inline double BodyShare(const FKit& Kit, double Share) { return Kit.Gone > Kit.Leave ? 1.0 - Ease((Share - Kit.Leave) / (Kit.Gone - Kit.Leave)) : 1.0; }

	// How far back the slide or the bolt is after a shot (0 forward, 1 all the way back), by the seconds since it.
	inline double SlideBack(double Since)
	{
		if (Since < 0.0 || Since >= 0.095) return 0.0;
		if (Since < 0.018) return Since / 0.018;
		if (Since < 0.040) return 1.0;
		return 1.0 - Ease((Since - 0.040) / 0.055);
	}
	// ... and the pump: worked by the left hand a moment after the shot.
	inline constexpr double PumpStarts = 0.20, PumpIsBack = 0.33, PumpGoes = 0.37, PumpIsHome = 0.52;
	inline double PumpBack(double Since)
	{
		if (Since < PumpStarts || Since >= PumpIsHome) return 0.0;
		if (Since < PumpIsBack) return Ease((Since - PumpStarts) / (PumpIsBack - PumpStarts));
		if (Since < PumpGoes) return 1.0;
		return 1.0 - Ease((Since - PumpGoes) / (PumpIsHome - PumpGoes));
	}

	// How the gun looks at a moment. Since: seconds since the last shot (below 0: none yet). Reloading: how far through the reload (0..1), or
	// below 0. Loaded: the rounds in it (they come in at the reload's end).
	struct FLook
	{
		double Back = 0.0, Handle = 0.0;              // the slide, the bolt or the pump; the cocking handle (0..1 of how far they go)
		bool bMag = true, bMagInHand = false;         // the magazine (a launcher: the rocket) is in the gun, or in the left hand
		bool bShellInHand = false;                    // (a shotgun being loaded)
	};
	inline FLook LookOf(int Weapon, double Since, double Reloading, int Loaded)
	{
		FLook L;
		const FKit* Kit = KitOf(Weapon);
		if (!Kit) return L;
		const bool bReload = Reloading >= 0.0;
		const double S = Reloading;
		if (Weapon == 4)
		{
			L.bMag = Loaded > 0 || (bReload && S >= Kit->In);
			L.bMagInHand = bReload && S >= Kit->New && S < Kit->In;
			return L;
		}
		if (Weapon == 3)
		{
			L.Back = PumpBack(Since);
			if (bReload)
			{
				L.Back = std::fmax(L.Back, S < 0.81 ? 0.0 : S < 0.86 ? Ease((S - 0.81) / 0.05) : S < 0.90 ? 1.0 - Ease((S - 0.86) / 0.04) : 0.0);
				for (double T : { 0.16, 0.39, 0.60 }) L.bShellInHand |= S >= T && S < T + 0.135;
			}
			return L;
		}
		if (Weapon != 1 && Weapon != 2) return L;
		L.Back = SlideBack(Since);
		if (!bReload)
		{
			if (Weapon == 1 && Loaded <= 0) L.Back = std::fmax(L.Back, Since < 0.018 && Since >= 0.0 ? L.Back : 1.0);          // (empty: it stays back)
			return L;
		}
		const double Gone = Weapon == 2 ? Kit->Grab : Kit->Out;
		L.bMag = S < Gone || S >= Kit->In;
		L.bMagInHand = (Weapon == 2 && S >= Kit->Grab && S < Kit->Out) || (S >= Kit->New && S < Kit->In);
		if (Weapon == 1)
		{
			if (Loaded <= 0) L.Back = S < 0.725 ? 1.0 : 1.0 - Ease((S - 0.725) / 0.02);
			else L.Back = S < 0.67 ? L.Back : S < 0.72 ? Ease((S - 0.67) / 0.05) : 1.0 - Ease((S - 0.725) / 0.02);
		}
		else L.Handle = S < 0.64 ? 0.0 : S < 0.70 ? Ease((S - 0.64) / 0.06) : S < 0.72 ? 1.0 : 1.0 - Ease((S - 0.72) / 0.015);
		return L;
	}

	// The left hand as something is held in it: how the gun would lie in that hand (its barrel and top in the hand's own directions, and its
	// grip's middle from the wrist, in centimetres) with the hand on the gun at On. Palm: the length of the palm.
	inline void GunInLeft(const FLeft& On, double Palm, FVec& Barrel, FVec& Top, FVec& At)
	{
		const FVec K = SunsetMoves::Unit(On.Knuckles, Make(1, 0, 0)), S = SunsetMoves::Unit(SunsetMoves::Flat(On.Side, K), Make(0, 0, 1)), N = SunsetMoves::Cross(S, K);
		Barrel = Make(K.X, S.X, N.X);
		Top = Make(K.Z, S.Z, N.Z);
		const FVec Wrist = On.Spot - K * (Palm * 0.55);
		At = Make(-SunsetMoves::Dot(Wrist, K), -SunsetMoves::Dot(Wrist, S), -SunsetMoves::Dot(Wrist, N));
	}
}
