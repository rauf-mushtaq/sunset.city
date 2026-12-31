// Tests for the moves made from videos (SunsetCityMoves.h, plain C++): the turns' arithmetic, reading a move file, and posing a made-up
// skeleton (bones named as Unreal's mannequins and City Sample's MetaHumans are, each bone's own axes turned at random, as a skeleton's can
// be) so that each part of the body points the way the move says, whatever those axes.
//
//   moves_test                          the tests
//   moves_test --preview MOVE OUT.csv   the made-up skeleton posed as MOVE (a move file), frame by frame: where its joints are (to draw)
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityGunParts.h"
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityMoves.h"

#include <cstdio>
#include <fstream>
#include <random>
#include <sstream>

using namespace SunsetMoves;

static int Failed = 0;
static void Check(const char* What, bool bOk, const std::string& Info = "")
{
	if (!bOk) ++Failed;
	std::printf("  %s %s%s\n", bOk ? "ok  " : "FAIL", What, (!bOk && !Info.empty()) ? ("  -> " + Info).c_str() : "");
}
static double Degrees(const FVec& A, const FVec& B) { return std::acos(std::fmax(-1.0, std::fmin(1.0, Dot(Unit(A), Unit(B))))) * 57.29577951308232; }
static std::string Str(const FVec& V) { char B[96]; std::snprintf(B, sizeof(B), "(%.3f %.3f %.3f)", V.X, V.Y, V.Z); return B; }

// ------------------------------------------------------------------------------------------------------------------------ a made-up body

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

static int Index(const FBody& B, const char* Name)
{
	for (size_t I = 0; I < B.Names.size(); ++I) if (B.Names[I] == Name) return int(I);
	return -1;
}

// The directions of the reference pose itself, as a move frame (in the move's x forward, y right, z up)
static SunsetMoves::FFrame RefFrame(const FRig& Rig)
{
	SunsetMoves::FFrame F;
	for (int P = 0; P < NumParts; ++P)
	{
		F.First[P] = Make(Dot(Rig.RefFirst[P], Rig.Fwd), Dot(Rig.RefFirst[P], Rig.Right), Dot(Rig.RefFirst[P], Rig.Up));
		F.Second[P] = Make(Dot(Rig.RefSecond[P], Rig.Fwd), Dot(Rig.RefSecond[P], Rig.Right), Dot(Rig.RefSecond[P], Rig.Up));
	}
	return F;
}

static FPose Posed(const FBody& B, unsigned Seed, const SunsetMoves::FFrame& F, EMode Mode, FRig& Rig)
{
	std::string Why;
	const std::vector<FXf> Local = B.Ref(Seed);
	Rig = FRig();
	if (!Rig.Build(B.Names, B.Parents, Local, Why)) std::printf("  (the rig: %s)\n", Why.c_str());
	FPose Pose;
	Pose.From(Rig, Local);
	Apply(Rig, Pose, F, Mode);
	return Pose;
}

// ------------------------------------------------------------------------------------------------------------------------ the tests

static void Arithmetic()
{
	std::printf("turns\n");
	const FVec P = Unit(Make(0.3, -0.8, 0.5)), S = Make(0.9, 0.2, 0.1);
	const FRot Q = FromAxes(P, S);
	Check("FromAxes takes x to the first direction", Degrees(Turn(Q, Make(1, 0, 0)), P) < 1e-6, Str(Turn(Q, Make(1, 0, 0))));
	Check("and y to the second (made square to it)", Degrees(Turn(Q, Make(0, 1, 0)), Flat(S, P)) < 1e-6);
	bool bAll = true;
	std::mt19937 Rng(7);
	std::uniform_real_distribution<double> U(-1.0, 1.0);
	for (int K = 0; K < 200; ++K)
	{
		const FVec A = Unit(Make(U(Rng), U(Rng), U(Rng))), Bv = Unit(Make(U(Rng), U(Rng), U(Rng)));
		const FRot R = FromAxes(A, Bv);
		bAll = bAll && Degrees(Turn(R, Make(1, 0, 0)), A) < 1e-4 && Degrees(Turn(R, Make(0, 0, 1)), Cross(A, Flat(Bv, A))) < 1e-4;
		bAll = bAll && Degrees(Turn(Between(A, Bv), A), Bv) < 1e-4;          // (to a ten-thousandth of a degree: acos near 1 is no finer)
	}
	Check("FromAxes and Between, 200 at random (all four cases of the matrix)", bAll);
	Check("Between opposite directions", Degrees(Turn(Between(Make(1, 0, 0), Make(-1, 0, 0)), Make(1, 0, 0)), Make(-1, 0, 0)) < 1e-6);
	const FRot A90 = AxisAngle(Make(0, 0, 1), 1.5707963267948966);
	Check("a quarter turn about z takes x to y", Degrees(Turn(A90, Make(1, 0, 0)), Make(0, 1, 0)) < 1e-6);
	Check("A * B turns by B first", Degrees(Turn(A90 * AxisAngle(Make(1, 0, 0), 1.5707963267948966), Make(0, 1, 0)), Turn(A90, Make(0, 0, 1))) < 1e-6);
	Check("half of a turn is half the angle", Degrees(Turn(Part(A90, 0.5), Make(1, 0, 0)), Unit(Make(1, 1, 0))) < 1e-6);
	FXf Pa, Ch;
	Pa.R = Normal(MakeRot(0.2, -0.4, 0.1, 0.8)); Pa.T = Make(3, -5, 7);
	Ch.R = Normal(MakeRot(-0.5, 0.1, 0.3, 0.6)); Ch.T = Make(-2, 4, 1);
	const FXf Back = Mul(Relative(Ch, Pa), Pa);
	Check("Relative then Mul gives the bone back", Length(Back.T - Ch.T) < 1e-9 && std::fabs(std::fabs(Back.R.W * Ch.R.W + Back.R.X * Ch.R.X + Back.R.Y * Ch.R.Y + Back.R.Z * Ch.R.Z) - 1.0) < 1e-9);
}

static std::string MoveText(int Frames, const char* Extra = "")
{
	std::ostringstream O;
	O << "# a test\nmove Test\nfps 30\nmode upper\nframes " << Frames << "\nparts";
	for (int P = 0; P < NumParts; ++P) O << ' ' << PartName(P);
	O << '\n' << Extra;
	for (int F = 0; F < Frames; ++F)
	{
		O << "f " << (F ? "0.25" : "0.000");
		for (int P = 0; P < NumParts; ++P) O << " 1 0 0 0 0 " << (F ? "2" : "1");
		O << "\r\n";
	}
	return O.str();
}

static void Reading()
{
	std::printf("move files\n");
	FMove M;
	std::string Why;
	Check("a move file is read", ParseMove(MoveText(2), M, Why), Why);
	Check("its name, rate, mode and frames", M.Name == "Test" && M.Fps == 30.0 && M.Mode == EMode::Upper && M.Frames.size() == 2);
	Check("the directions come out unit length", std::fabs(Length(M.Frames[1].Second[FootR]) - 1.0) < 1e-9 && M.Frames[1].Lift == 0.25);
	Check("it lasts from the first frame to the last", std::fabs(M.Length() - 1.0 / 30.0) < 1e-12);
	const SunsetMoves::FFrame Mid = Sample(M, 0.5 / 30.0);
	Check("between two frames, in between", std::fabs(Mid.Lift - 0.125) < 1e-9);
	Check("after the end, the last frame", Sample(M, 9.0).Lift == 0.25);
	std::string Bad = MoveText(2);
	Bad.replace(Bad.rfind("1 0 0"), 5, "1 0");
	Check("a line short of a number is not read", !ParseMove(Bad, M, Why) && Why.find("numbers") != std::string::npos, Why);
	Check("a frame count that is wrong is not read", !ParseMove(MoveText(2).replace(MoveText(2).find("frames 2"), 8, "frames 3"), M, Why), Why);
	std::string Parts = MoveText(1);
	Parts.replace(Parts.find("pelvis"), 6, "hips");
	Check("other parts are not read", !ParseMove(Parts, M, Why), Why);
	Check("an empty file is not read", !ParseMove("", M, Why), Why);

	// what a hold says: how far it aims, what its ready frame moves, where the left hand holds the gun
	std::string Hold = MoveText(2, "aim 0.4\nready arms\nlefthand 23 -1.5 3 0 2 0 1 0 0\n");
	Hold.replace(Hold.find("mode upper"), 10, "mode hold");
	Check("a hold is read with how far it aims, what its ready frame moves and where the left hand holds the gun",
	      ParseMove(Hold, M, Why) && M.Mode == EMode::Hold && M.Aim == 0.4 && M.Ready == EReady::Arms && M.Left.bAny && M.Left.Spot.X == 23.0 &&
	      M.Left.Spot.Y == -1.5 && std::fabs(M.Left.Knuckles.Y - 1.0) < 1e-12 && std::fabs(M.Left.Side.X - 1.0) < 1e-12, Why);
	std::string Plain = MoveText(1);
	Plain.replace(Plain.find("mode upper"), 10, "mode hold");
	Check("a hold that says no more aims all the way, its one frame turned down when ready, with no left hand",
	      ParseMove(Plain, M, Why) && M.Aim == 1.0 && M.Ready == EReady::Turned && !M.Left.bAny, Why);
	Check("any other move does not aim unless it says so", ParseMove(MoveText(1), M, Why) && M.Aim == 0.0 && !M.Left.bAny, Why);
	std::string Flinch = MoveText(1);
	Flinch.replace(Flinch.find("mode upper"), 10, "mode torso");
	Check("a flinch (the spine and the head only) is read", ParseMove(Flinch, M, Why) && M.Mode == EMode::Torso, Why);
	Check("a left hand short of a number is not read", !ParseMove(MoveText(1, "lefthand 1 2 3\n"), M, Why) && Why.find("lefthand") != std::string::npos, Why);

	// a cycle: round and round, and how far the body goes in one time round
	Check("a walk is read as going round, with its stride", ParseMove(MoveText(3, "loop 1\nstride 1.64\n"), M, Why) && M.bLoop && M.Stride == 1.64, Why);
	Check("round a cycle, a phase past one is that much into the next time round, and below nought from the end",
	      std::fabs(SampleRound(M, 1.25).Lift - Sample(M, 0.25 * M.Length()).Lift) < 1e-9 &&
	      std::fabs(SampleRound(M, -0.25).Lift - Sample(M, 0.75 * M.Length()).Lift) < 1e-9);
	Check("any other move does not go round", ParseMove(MoveText(2), M, Why) && !M.bLoop && M.Stride == 0.0, Why);

	// a roll: how far along at each frame, and so how fast
	Check("a roll is read with how far it goes", ParseMove(MoveText(3, "travel 0 0.1 0.4\n"), M, Why) && M.Travel.size() == 3, Why);
	Check("and goes as fast as from one frame to the next, not at all once over",
	      std::fabs(TravelRate(M, 0.5 / 30.0) - 3.0) < 1e-9 && std::fabs(TravelRate(M, 1.5 / 30.0) - 9.0) < 1e-9 && TravelRate(M, 1.0) == 0.0 && TravelRate(M, -1.0) == 0.0);
	Check("a roll with a frame's travel missing is not read", !ParseMove(MoveText(3, "travel 0 0.1\n"), M, Why) && Why.find("travel") != std::string::npos, Why);

	// when a blow lands: as the file says, else as the fist gets furthest forward
	Check("blows land when the file says", ParseMove(MoveText(3, "blows 0.2 0.55\n"), M, Why) && Strikes(M, false).size() == 2 && Strikes(M, false)[1] == 0.55, Why);
	FMove Jab;
	Jab.Frames.resize(31);
	for (int K = 0; K <= 30; ++K)
	{
		SunsetMoves::FFrame& F = Jab.Frames[size_t(K)];
		for (int P = 0; P < NumParts; ++P) { F.First[P] = Make(0, 0, -1); F.Second[P] = Make(1, 0, 0); }
		F.First[Chest] = Make(1, 0, 0); F.Second[Chest] = Make(0, 0, 1);
		const double Out = std::fmax(0.0, 1.0 - std::fabs(double(K) - 12.0) / 6.0);          // (the left arm out and back, straight at the 12th frame)
		F.First[UpperArmL] = F.First[LowerArmL] = Unit(Make(Out, 0, Out - 1.0), Make(1, 0, 0));
		F.First[ThighR] = F.First[CalfR] = K >= 20 && K <= 22 ? Make(1, 0, 0) : Make(0, 0, -1);
	}
	Check("else as the fist gets furthest forward, once", Strikes(Jab, false).size() == 1 && std::fabs(Strikes(Jab, false)[0] - 0.4) < 0.02, std::to_string(Strikes(Jab, false)[0]));
	Check("and a kick as the foot does", Strikes(Jab, true).size() == 1 && std::fabs(Strikes(Jab, true)[0] - 21.0 / 30.0) < 0.05, std::to_string(Strikes(Jab, true)[0]));
	const SunsetMoves::FFrame Between = Mix(Jab.Frames[0], Jab.Frames[12], 1.0);
	Check("one frame mixed all the way into another is that other", Length(Between.First[UpperArmL] - Jab.Frames[12].First[UpperArmL]) < 1e-9);
}

static void Posing()
{
	std::printf("posing a skeleton\n");
	const FBody B = MakeBody();
	FRig Rig;
	std::string Why;
	Check("the made-up skeleton is a body", Rig.Build(B.Names, B.Parents, B.Ref(3), Why), Why);
	// (Unreal's axes: x forward, y right, z up; turned a quarter to face +y, the right is -x)
	Check("it faces +y, up +z, its right is -x", Degrees(Rig.Fwd, Make(0, 1, 0)) < 1e-4 && Degrees(Rig.Up, Make(0, 0, 1)) < 1e-4 && Degrees(Rig.Right, Make(-1, 0, 0)) < 1e-4,
	      Str(Rig.Fwd) + Str(Rig.Right));
	Check("its legs are measured", std::fabs(Rig.LegLength - 83.0) < 1.0, std::to_string(Rig.LegLength));

	// the reference pose's own directions change nothing
	{
		FRig R2;
		const FPose P = Posed(B, 3, RefFrame(Rig), EMode::Full, R2);
		double Worst = 0.0;
		for (int I = 0; I < R2.Num(); ++I) Worst = std::fmax(Worst, Length(P.At(I) - R2.At(I)));
		Check("posed as itself, every joint stays where it is", Worst < 0.01, std::to_string(Worst) + " cm");
	}

	// a pose: turned a quarter to the right, the right arm out forward with the forearm up, the left knee up with the shin hanging
	SunsetMoves::FFrame F = RefFrame(Rig);
	const FVec Fw = Make(1, 0, 0), Rt = Make(0, 1, 0), Upv = Make(0, 0, 1);
	F.First[Pelvis] = Rt; F.Second[Pelvis] = Upv;
	F.First[Chest] = Unit(Fw + Rt); F.Second[Chest] = Upv;
	F.First[UpperArmR] = Fw; F.Second[UpperArmR] = Upv;
	F.First[LowerArmR] = Upv;
	F.First[HandR] = Unit(Upv + Fw * 0.2); F.Second[HandR] = Rt * -1.0;
	F.First[ThighL] = Unit(Rt + Upv * -0.1); F.Second[ThighL] = Upv * -1.0;
	F.First[CalfL] = Upv * -1.0;
	F.First[FootL] = Rt; F.Second[FootL] = Upv;
	F.First[ThighR] = Upv * -1.0; F.Second[ThighR] = Fw * -1.0;
	F.First[CalfR] = Upv * -1.0;
	F.First[FootR] = Rt; F.Second[FootR] = Upv;

	for (unsigned Seed : { 0u, 3u, 11u })
	{
		FRig R;
		const FPose P = Posed(B, Seed, F, EMode::Full, R);
		auto Dir = [&](const char* A, const char* Bn) { return Unit(P.At(Index(B, Bn)) - P.At(Index(B, A))); };
		auto Want = [&](const FVec& V) { return InBody(R, V); };
		const std::string S = " (bones' own axes " + std::string(Seed ? "turned at random, seed " + std::to_string(Seed) : "not turned") + ")";
		Check(("the right upper arm points forward" + S).c_str(), Degrees(Dir("upperarm_r", "lowerarm_r"), Want(Fw)) < 0.5, std::to_string(Degrees(Dir("upperarm_r", "lowerarm_r"), Want(Fw))));
		Check(("the right forearm points up" + S).c_str(), Degrees(Dir("lowerarm_r", "hand_r"), Want(Upv)) < 0.5);
		const FVec Knuckles = (P.At(Index(B, "index_01_r")) + P.At(Index(B, "pinky_01_r"))) * 0.5;
		Check(("the right hand points where it should" + S).c_str(), Degrees(Knuckles - P.At(Index(B, "hand_r")), Want(F.First[HandR])) < 0.5);
		Check(("its index finger is on the side it should be" + S).c_str(),
		      Degrees(Flat(P.At(Index(B, "index_01_r")) - P.At(Index(B, "pinky_01_r")), Want(F.First[HandR])), Want(Rt * -1.0)) < 1.0);
		Check(("the left thigh points out to the side" + S).c_str(), Degrees(Dir("thigh_l", "calf_l"), Want(F.First[ThighL])) < 0.5);
		Check(("the left shin hangs down" + S).c_str(), Degrees(Dir("calf_l", "foot_l"), Want(Upv * -1.0)) < 0.5);
		const FVec Hips = Cross(R.Up, P.At(Index(B, "thigh_l")) - P.At(Index(B, "thigh_r")));
		Check(("the hips face right" + S).c_str(), Degrees(Flat(Hips, R.Up), Want(Rt)) < 0.5, std::to_string(Degrees(Flat(Hips, R.Up), Want(Rt))));
		const FVec Shoulders = Cross(R.Up, P.At(Index(B, "upperarm_l")) - P.At(Index(B, "upperarm_r")));
		Check(("the chest faces forward-right" + S).c_str(), Degrees(Flat(Shoulders, R.Up), Want(Unit(Fw + Rt))) < 2.0, std::to_string(Degrees(Flat(Shoulders, R.Up), Want(Unit(Fw + Rt)))));
		const double FootZ = std::fmin(Dot(P.At(Index(B, "foot_r")), R.Up) - Dot(R.At(Index(B, "foot_r")), R.Up),
		                               Dot(P.At(Index(B, "ball_r")), R.Up) - Dot(R.At(Index(B, "ball_r")), R.Up));
		Check(("the standing foot is on the floor" + S).c_str(), std::fabs(FootZ) < 0.01, std::to_string(FootZ));
		// the twist bone, which no part turns, goes with its upper arm
		Check(("a bone no part turns goes with its parent" + S).c_str(), Degrees(Dir("upperarm_r", "upperarm_twist_01_r"), Want(Fw)) < 0.5);
	}
	// the same pose whatever the bones' own axes
	{
		FRig R0, R1;
		const FPose P0 = Posed(B, 0, F, EMode::Full, R0), P1 = Posed(B, 29, F, EMode::Full, R1);
		double Worst = 0.0;
		for (int I = 0; I < R0.Num(); ++I) Worst = std::fmax(Worst, Length(P0.At(I) - P1.At(I)));
		Check("the joints end up in the same places whatever the bones' own axes", Worst < 0.01, std::to_string(Worst) + " cm");
	}
	// a jump: off the floor by the share of the leg
	{
		SunsetMoves::FFrame J = F;
		J.Lift = 0.3;
		FRig R;
		const FPose P = Posed(B, 5, J, EMode::Full, R);
		const double FootZ = Dot(P.At(Index(B, "foot_r")), R.Up) - Dot(R.At(Index(B, "foot_r")), R.Up);
		Check("a jump lifts the lowest foot by its share of the leg", std::fabs(FootZ - 0.3 * R.LegLength) < 0.01, std::to_string(FootZ));
	}
	// over the legs: the legs and hips stay as they are
	{
		FRig R;
		const FPose P = Posed(B, 5, F, EMode::Upper, R);
		Check("over the legs, the legs stay as they were", Length(P.At(Index(B, "foot_l")) - R.At(Index(B, "foot_l"))) < 1e-6 &&
		      Length(P.At(Index(B, "calf_r")) - R.At(Index(B, "calf_r"))) < 1e-6);
		Check("and the arm still points forward", Degrees(P.At(Index(B, "lowerarm_r")) - P.At(Index(B, "upperarm_r")), InBody(R, Fw)) < 0.5);
		std::vector<char> Mask;
		Changes(R, EMode::Upper, Mask);
		Check("over the legs changes the spine and above, not the thighs",
		      Mask[size_t(Index(B, "spine_01"))] && Mask[size_t(Index(B, "hand_l"))] && Mask[size_t(Index(B, "head"))] && !Mask[size_t(Index(B, "thigh_l"))] && !Mask[size_t(Index(B, "pelvis"))]);
		std::vector<FXf> Base = B.Ref(5);
		Blend(Base, P.Local, 0.5, Mask);
		FPose Half;
		Half.From(R, Base);
		const double Angle = Degrees(Half.At(Index(B, "lowerarm_r")) - Half.At(Index(B, "upperarm_r")), InBody(R, Fw));
		Check("half way in, the arm is between where it was and where it goes", Angle > 10.0 && Angle < 80.0, std::to_string(Angle));
	}
	// a gun in the right hand: along the hand, the top on the index finger's side
	{
		FRig R;
		R.Build(B.Names, B.Parents, B.Ref(13), Why);
		FVec Along, Top, Grip;
		Check("where a gun is held is found", GunInHand(R, 1, Along, Top, Grip));
		const FXf Hand = R.RefSpace[size_t(R.Bone[HandR])];
		const FVec AlongNow = Turn(Hand.R, Along), TopNow = Turn(Hand.R, Top);
		Check("the barrel points out along the hand", Degrees(AlongNow, R.RefFirst[HandR]) < 15.0, std::to_string(Degrees(AlongNow, R.RefFirst[HandR])));
		Check("the top of the gun is on the index finger's side", Dot(TopNow, R.RefSecond[HandR]) > 0.9);
		Check("the grip is in the palm, a few cm from the wrist", Length(Grip) > 2.0 && Length(Grip) < 8.0, std::to_string(Length(Grip)));
	}
	// aiming: up and to the right, the arms, hands and head all the way, the chest half
	{
		FRig R;
		R.Build(B.Names, B.Parents, B.Ref(19), Why);
		SunsetMoves::FFrame Out = RefFrame(R);
		Out.First[UpperArmR] = Fw; Out.Second[UpperArmR] = Upv;
		Out.First[LowerArmR] = Fw;
		const double Rad = 3.14159265358979323846 / 180.0;
		FHow How;
		How.Pitch = 30.0 * Rad;
		How.Yaw = 40.0 * Rad;
		FPose P;
		P.From(R, B.Ref(19));
		Apply(R, P, Out, EMode::Hold, How);
		const FVec Arm = Unit(P.At(Index(B, "hand_r")) - P.At(Index(B, "lowerarm_r")));
		const FVec WantArm = InBody(R, Make(std::cos(30.0 * Rad) * std::cos(40.0 * Rad), std::cos(30.0 * Rad) * std::sin(40.0 * Rad), std::sin(30.0 * Rad)));
		Check("aimed 30 degrees up and 40 to the right, the forearm points there", Degrees(Arm, WantArm) < 0.5, std::to_string(Degrees(Arm, WantArm)));
		const FVec Shoulders = Cross(R.Up, P.At(Index(B, "upperarm_l")) - P.At(Index(B, "upperarm_r")));
		const double Turned = std::atan2(Dot(Shoulders, R.Right), Dot(Shoulders, R.Fwd)) / Rad;
		Check("the chest turns half as far", std::fabs(Turned - 20.0) < 2.0, std::to_string(Turned));
		Check("and the legs stay as they were", Length(P.At(Index(B, "foot_l")) - R.At(Index(B, "foot_l"))) < 1e-6);
	}
	// the gun hand only, held ready: the rest stays as it is
	{
		FRig R;
		R.Build(B.Names, B.Parents, B.Ref(23), Why);
		SunsetMoves::FFrame Out = RefFrame(R);
		Out.First[UpperArmR] = Fw; Out.Second[UpperArmR] = Upv;
		Out.First[LowerArmR] = Fw;
		Out.First[UpperArmL] = Fw; Out.Second[UpperArmL] = Upv;
		Out.First[Chest] = Unit(Fw + Rt);
		FHow How;
		How.bOnlyRightArm = true;
		How.Pitch = -0.8;
		FPose P;
		P.From(R, B.Ref(23));
		Apply(R, P, Out, EMode::Hold, How);
		const FVec Arm = Unit(P.At(Index(B, "hand_r")) - P.At(Index(B, "lowerarm_r")));
		Check("the right arm alone, pointed down and forward", Degrees(Arm, InBody(R, Make(std::cos(0.8), 0.0, -std::sin(0.8)))) < 0.5);
		Check("the left arm and the chest stay as they were", Length(P.At(Index(B, "hand_l")) - R.At(Index(B, "hand_l"))) < 1e-6 &&
		      Length(P.At(Index(B, "upperarm_r")) - R.At(Index(B, "upperarm_r"))) < 1e-6);
		std::vector<char> Mask;
		Changes(R, EMode::Hold, Mask, How);
		Check("the right arm alone changes the right arm, its shoulder and what is on it, nothing else",
		      Mask[size_t(Index(B, "upperarm_r"))] && Mask[size_t(Index(B, "index_01_r"))] && Mask[size_t(Index(B, "upperarm_twist_01_r"))] &&
		      Mask[size_t(Index(B, "clavicle_r"))] && !Mask[size_t(Index(B, "clavicle_l"))] && !Mask[size_t(Index(B, "hand_l"))] &&
		      !Mask[size_t(Index(B, "spine_05"))]);
	}
	// both arms, held ready: the spine and the head stay as they are
	{
		FRig R;
		R.Build(B.Names, B.Parents, B.Ref(29), Why);
		SunsetMoves::FFrame Out = RefFrame(R);
		for (int Up : { UpperArmL, UpperArmR }) { Out.First[Up] = Fw; Out.Second[Up] = Upv; Out.First[Up + 1] = Fw; }
		Out.First[Chest] = Unit(Fw + Rt);
		Out.First[Head] = Unit(Fw + Rt);
		FHow How;
		How.bArmsOnly = true;
		FPose P;
		P.From(R, B.Ref(29));
		Apply(R, P, Out, EMode::Hold, How);
		Check("both arms alone, each forearm pointed forward",
		      Degrees(P.At(Index(B, "hand_l")) - P.At(Index(B, "lowerarm_l")), InBody(R, Fw)) < 0.5 &&
		      Degrees(P.At(Index(B, "hand_r")) - P.At(Index(B, "lowerarm_r")), InBody(R, Fw)) < 0.5);
		Check("the chest and the head stay as they were", Length(P.At(Index(B, "upperarm_r")) - R.At(Index(B, "upperarm_r"))) < 1e-6 &&
		      Length(P.At(Index(B, "head")) - R.At(Index(B, "head"))) < 1e-6 && Length(P.At(Index(B, "foot_l")) - R.At(Index(B, "foot_l"))) < 1e-6);
		std::vector<char> Mask;
		Changes(R, EMode::Hold, Mask, How);
		Check("both arms alone change both arms, their shoulders and what is on them, not the spine",
		      Mask[size_t(Index(B, "upperarm_l"))] && Mask[size_t(Index(B, "index_01_l"))] && Mask[size_t(Index(B, "hand_r"))] &&
		      Mask[size_t(Index(B, "upperarm_twist_01_r"))] && Mask[size_t(Index(B, "clavicle_l"))] && !Mask[size_t(Index(B, "spine_05"))] &&
		      !Mask[size_t(Index(B, "head"))]);
	}
	// a flinch: the spine and the head bend, the arms go with the chest as they are
	{
		FRig R;
		const std::vector<FXf> Local = B.Ref(41);
		R.Build(B.Names, B.Parents, Local, Why);
		SunsetMoves::FFrame Out = RefFrame(R);
		Out.First[Chest] = Unit(Fw - Upv * 0.6);
		Out.Second[Chest] = Unit(Upv + Fw * 0.6);
		Out.First[UpperArmR] = Upv;          // (not for a flinch)
		FPose P;
		P.From(R, Local);
		Apply(R, P, Out, EMode::Torso);
		Check("a flinch bends the chest forward", Dot(P.At(Index(B, "neck_01")) - R.At(Index(B, "neck_01")), InBody(R, Fw)) > 5.0);
		bool bSame = true;
		for (const char* N : { "upperarm_r", "lowerarm_r", "hand_r", "upperarm_l", "hand_l" })
		{
			const FXf& A = P.Local[size_t(Index(B, N))];
			const FXf& Was = Local[size_t(Index(B, N))];
			bSame = bSame && Length(A.T - Was.T) < 1e-9 && std::fabs(std::fabs(A.R.X * Was.R.X + A.R.Y * Was.R.Y + A.R.Z * Was.R.Z + A.R.W * Was.R.W) - 1.0) < 1e-9;
		}
		Check("and leaves each arm as it was on the chest", bSame);
	}
	// the left hand put on the gun in the right hand
	{
		FRig R;
		R.Build(B.Names, B.Parents, B.Ref(37), Why);
		SunsetMoves::FFrame Out = RefFrame(R);
		Out.First[UpperArmR] = Unit(Fw * 0.3 - Upv); Out.Second[UpperArmR] = Fw;
		Out.First[LowerArmR] = Fw;
		Out.First[HandR] = Fw; Out.Second[HandR] = Upv;
		FPose P;
		P.From(R, B.Ref(37));
		Apply(R, P, Out, EMode::Hold);
		const FVec RightHand = P.At(Index(B, "hand_r"));
		const FVec Spot = Make(2.0, -12.0, 4.0), Kn = Unit(Make(0.2, 0.8, 0.5)), Sd = Make(1.0, 0.0, 0.0);          // (within reach)
		Check("the left hand is put on the gun", ReachLeftHand(R, P, Spot, Kn, Sd));
		FVec O, X, Y, Z;
		GunNow(R, P, O, X, Y, Z);
		Check("the gun's frame is square, its barrel along the hand", std::fabs(Dot(X, Y)) < 1e-9 && std::fabs(Dot(Y, Z)) < 1e-9 &&
		      Degrees(X, InBody(R, Fw)) < 15.0, Str(X));
		const FVec Hand = P.At(Index(B, "hand_l")), Knuckles = (P.At(Index(B, "index_01_l")) + P.At(Index(B, "pinky_01_l"))) * 0.5;
		const FVec Palm = Hand + (Knuckles - Hand) * 0.55;
		const FVec Want = O + X * Spot.X + Y * Spot.Y + Z * Spot.Z;
		Check("its palm is where the gun says", Length(Palm - Want) < 0.05, Str(Palm) + " " + Str(Want));
		const FVec KnWant = X * Kn.X + Y * Kn.Y + Z * Kn.Z;
		Check("its knuckles point the way the gun says", Degrees(Knuckles - Hand, KnWant) < 0.5, std::to_string(Degrees(Knuckles - Hand, KnWant)));
		const FVec Index1 = Flat(P.At(Index(B, "index_01_l")) - P.At(Index(B, "pinky_01_l")), Unit(Knuckles - Hand));
		Check("its index finger is on the side the gun says", Degrees(Index1, Flat(X * Sd.X + Y * Sd.Y + Z * Sd.Z, Unit(KnWant))) < 1.0);
		double Stretch = 0.0;
		for (int I = 0; I < R.Num(); ++I)
		{
			const int Pa = R.Parents[size_t(I)];
			if (Pa >= 0) Stretch = std::fmax(Stretch, std::fabs(Length(P.At(I) - P.At(Pa)) - Length(R.At(I) - R.At(Pa))));
		}
		Check("no bone is stretched, and the right hand stays where it was", Stretch < 0.01 && Length(P.At(Index(B, "hand_r")) - RightHand) < 1e-9,
		      std::to_string(Stretch));
		FPose Far = P;
		ReachLeftHand(R, Far, Make(300.0, 0.0, 0.0), Kn, Sd);
		const FVec Sh = Far.At(Index(B, "upperarm_l")), El = Far.At(Index(B, "lowerarm_l")), Wr = Far.At(Index(B, "hand_l"));
		const FVec FarWant = O + X * 300.0;
		Check("a gun too far away: the arm reaches straight out for it", Degrees(El - Sh, Wr - El) < 1.0 && Degrees(Wr - Sh, FarWant - Sh) < 1.0,
		      std::to_string(Degrees(El - Sh, Wr - El)));
	}
	// a skeleton that is not a body
	{
		FRig R;
		std::vector<std::string> Names = { "root", "bone" };
		Check("a skeleton with no arms or legs is not used", !R.Build(Names, { -1, 0 }, { FXf(), FXf() }, Why), Why);
	}
}

// Falling, lying and getting up: a path along the ground, the lowest of the whole body on the floor, and one pose giving way to another.
static void Falling()
{
	std::printf("falling and getting up\n");
	std::string Why;
	FMove M;
	Check("a fall is read with where the hips go", ParseMove(MoveText(3, "path 0 0 -0.5 0.1 -1.5 0.3\n"), M, Why) && M.Path.size() == 6 && M.Frames[0].bLow, Why);
	Check("half way between two frames, half way along", Length(PathAt(M, 0.5 / M.Fps) - Make(-0.25, 0.05, 0.0)) < 1e-9, Str(PathAt(M, 0.5 / M.Fps)));
	Check("before it starts nowhere, after its end where it ended", Length(PathAt(M, -1.0)) < 1e-9 && Length(PathAt(M, 99.0) - Make(-1.5, 0.3, 0.0)) < 1e-9);
	Check("a path with a frame missing is not read", !ParseMove(MoveText(3, "path 0 0 -0.5 0.1\n"), M, Why) && Why.find("path") != std::string::npos, Why);
	Check("any other move goes nowhere", ParseMove(MoveText(3), M, Why) && Length(PathAt(M, 1.0)) < 1e-9 && !M.Frames[0].bLow, Why);

	const FBody B = MakeBody();
	FRig R;
	const std::vector<FXf> Local = B.Ref(21);
	if (!R.Build(B.Names, B.Parents, Local, Why)) { Check("the made-up skeleton", false, Why); return; }
	const FVec Fw = Make(1, 0, 0), Upv = Make(0, 0, 1);
	FPose Stood;
	Stood.From(R, Local);
	Check("standing, the soles are the lowest", std::fabs(LowestOf(R, Stood)) < 1e-6 && std::fabs(LowestOf(R, Stood, true)) < 1e-6, std::to_string(LowestOf(R, Stood)));

	// flat on the back, the head behind
	SunsetMoves::FFrame Back;
	const FVec Behind = Fw * -1.0;
	for (int P : { Pelvis, Chest, Head }) { Back.First[P] = Upv; Back.Second[P] = Behind; }
	for (int P : { UpperArmL, LowerArmL, HandL, UpperArmR, LowerArmR, HandR }) { Back.First[P] = Fw; Back.Second[P] = Upv; }
	for (int P : { ThighL, CalfL, ThighR, CalfR }) { Back.First[P] = Fw; Back.Second[P] = Upv; }
	for (int P : { FootL, FootR }) { Back.First[P] = Upv; Back.Second[P] = Behind; }
	Back.bLow = true;
	double Belly = 0.0;
	const FVec Lies = LiesTo(Back, Belly);
	Check("on their back, the head behind them", Belly > 0.99 && Degrees(Lies, Behind) < 1e-3, std::to_string(Belly) + " " + Str(Lies));
	SunsetMoves::FFrame Face = Back;
	for (int P : { Pelvis, Chest, Head }) { Face.First[P] = Upv * -1.0; Face.Second[P] = Fw; }
	const FVec Down = LiesTo(Face, Belly);
	Check("on their face, the head in front", Belly < -0.99 && Degrees(Down, Fw) < 1e-3);
	FPose Flat1;
	Flat1.From(R, Local);
	Apply(R, Flat1, Back, EMode::Full);
	const double HipsUp = Dot(Flat1.At(R.Bone[Pelvis]), R.Up);
	Check("lying, the lowest of the whole body is on the floor and the hips are just over it", std::fabs(LowestOf(R, Flat1)) < 1e-6 && HipsUp > 4.0 && HipsUp < 25.0, std::to_string(HipsUp) + " cm");
	bool bUnder = false;
	for (int Which : { int(Chest), int(Head), int(UpperArmL), int(LowerArmR), int(HandL), int(CalfR), int(FootL) }) bUnder |= Dot(Flat1.At(R.Bone[Which]), R.Up) < 0.0;
	Check("and no joint is under it", !bUnder);

	// from standing to lying, and half way through that to standing again: never a jump, never through the floor
	FEase E;
	std::vector<FXf> Now = Local;
	E.Go(R, Now, 1.0 / 60.0);
	const auto Furthest = [&](const std::vector<FXf>& A0, const std::vector<FXf>& A1)
	{
		FPose P0, P1;
		P0.From(R, A0);
		P1.From(R, A1);
		double Most = 0.0;
		for (int I = 0; I < R.Num(); ++I) Most = std::fmax(Most, Length(P0.At(I) - P1.At(I)));
		return Most;
	};
	std::vector<FXf> Was = Now;
	double Jump = 0.0, Lowest = 1e9, Highest = -1e9;
	Now = Flat1.Local;
	E.Begin(R, Now, 0.3);
	for (int I = 0; I < 9; ++I)
	{
		Now = Flat1.Local;
		E.Go(R, Now, 1.0 / 60.0);
		Jump = std::fmax(Jump, Furthest(Was, Now));
		FPose P;
		P.From(R, Now);
		Lowest = std::fmin(Lowest, LowestOf(R, P));
		Highest = std::fmax(Highest, LowestOf(R, P));
		Was = Now;
	}
	const double Way1 = Furthest(Was, Flat1.Local), Way0 = Furthest(Was, Local);
	Check("half way from one pose to the other it is between them", Way0 > 20.0 && Way1 > 20.0, std::to_string(Way0) + ", " + std::to_string(Way1));
	Now = Local;
	E.Begin(R, Now, 0.2);
	for (int I = 0; I < 13; ++I)
	{
		Now = Local;
		E.Go(R, Now, 1.0 / 60.0);
		Jump = std::fmax(Jump, Furthest(Was, Now));
		FPose P;
		P.From(R, Now);
		Lowest = std::fmin(Lowest, LowestOf(R, P));
		Highest = std::fmax(Highest, LowestOf(R, P));
		Was = Now;
	}
	Check("changed again on the way, still no jump, and always on the floor", Jump < 30.0 && Lowest > -1e-6 && Highest < 1e-6,
	      std::to_string(Jump) + " cm in a frame, " + std::to_string(Lowest) + " to " + std::to_string(Highest));
	Check("and at the end it is the new pose, exactly", Furthest(Was, Local) < 1e-9 && !E.bOn);
	E.Begin(R, Now, 0.0);
	Check("with no time to go over in, at once", !E.bOn);
}

// ------------------------------------------------------------------------------------------------------------------------ the game's moves

// The weapons in their parts, and the left hand's way through a reload (SunsetCityGunParts.h).
static void Weapons()
{
	using namespace SunsetGunParts;
	std::printf("the weapons' parts\n");
	const FBody B = MakeBody();
	for (int W = 1; W <= NumKits; ++W)
	{
		const FKit& K = *KitOf(W);
		const std::string N = std::string(K.Name) + ": ";
		FMove Hold;
		Fit(Hold, K, true);
		bool bParts = K.NumParts > 0;
		for (int I = 0; I < K.NumParts; ++I) bParts = bParts && std::string(K.Parts[I].Mesh).compare(0, 6, "SCM_g_") == 0;
		Check((N + "has its parts, a barrel with its top square to it, and closed fingers").c_str(), bParts && std::fabs(Length(Hold.GunBarrel) - 1.0) < 1e-6 && std::fabs(Dot(Hold.GunBarrel, Hold.GunTop)) < 1e-6 && Hold.Fingers[1].bAny);
		if (!K.Reload) continue;

		// the hand goes from place to place without a jump, the slide and the rest never further than they go, and the magazine is somewhere
		FLeft Was, Now;
		double WasSure = 0.0, Sure = 0.0, Jump = 0.0, Most = 0.0, BodyWas = 1.0;
		bool bWas = false, bRange = true, bFalls = true, bOne = true;
		for (int I = 0; I <= 1000; ++I)
		{
			const double S = I / 1000.0;
			const bool bOn = ReloadHand(K, S, Now, Sure);
			if (bOn && bWas) Jump = std::fmax(Jump, Length(Now.Spot - Was.Spot));
			if (I) Most = std::fmax(Most, std::fabs(Sure - WasSure));
			bRange = bRange && Sure >= 0.0 && Sure <= 1.0;
			bWas = bOn; Was = Now; WasSure = Sure;
			const double Bs = BodyShare(K, S);
			bFalls = bFalls && Bs <= BodyWas + 1e-9 && Bs >= -1e-9;
			BodyWas = Bs;
			for (int Loaded = 0; Loaded < 2; ++Loaded)
			{
				const FLook L = LookOf(W, 100.0, S, Loaded);
				bRange = bRange && L.Back >= 0.0 && L.Back <= 1.0 && L.Handle >= 0.0 && L.Handle <= 1.0;
				bOne = bOne && !(L.bMag && L.bMagInHand && W != 4 && Loaded == 0);
			}
		}
		Check((N + "the left hand goes through the reload without a jump").c_str(), Jump < 1.2 && Most < 0.06 && bRange, std::to_string(Jump) + " cm, " + std::to_string(Most));
		Check((N + "the reload lets go of the body once, and there is never a magazine in the gun and the same one in the hand").c_str(), bFalls && bOne);
		const FLook End = LookOf(W, 100.0, 1.0, 1);
		Check((N + "at the end it is closed, loaded and nothing is left in the hand").c_str(), End.Back < 1e-6 && End.Handle < 1e-6 && End.bMag && !End.bMagInHand && !End.bShellInHand);

		// a magazine in the left hand is where the gun wants it when the hand puts it in
		if (W == 3) continue;
		FRig R;
		std::string Why;
		const std::vector<FXf> Local = B.Ref(7);
		if (!R.Build(B.Names, B.Parents, Local, Why)) { Check((N + "the made-up skeleton").c_str(), false, Why); continue; }
		FPose P;
		P.From(R, Local);
		FLeft On;
		ReloadHand(K, K.In, On, Sure);
		FVec O, X, Y, Z;
		if (!GunNow(R, P, O, X, Y, Z, &Hold) || !ReachLeftHand(R, P, On.Spot, On.Knuckles, On.Side, &Hold)) { Check((N + "the left hand reaches the gun").c_str(), false); continue; }
		FVec Barrel, Top, At;
		GunInLeft(On, PalmOf(R, 0), Barrel, Top, At);
		const FVec H = P.At(R.Bone[HandL]);
		const FVec Kn = Unit((P.At(R.IndexBone[0]) + P.At(R.PinkyBone[0])) * 0.5 - H);
		const FVec Sd = Unit(Flat(P.At(R.IndexBone[0]) - P.At(R.PinkyBone[0]), Kn)), Nn = Cross(Sd, Kn);
		const FVec X2 = Kn * Barrel.X + Sd * Barrel.Y + Nn * Barrel.Z, Z2 = Kn * Top.X + Sd * Top.Y + Nn * Top.Z;
		Check((N + "what it carries points as the gun does where it goes in").c_str(), Degrees(X, X2) < 6.0 && Degrees(Z, Z2) < 6.0, std::to_string(Degrees(X, X2)) + ", " + std::to_string(Degrees(Z, Z2)));
	}
	// a shot: back at once, home again before the next one, and the pump only after the shot
	double Back = 0.0;
	for (int I = 0; I < 40; ++I) Back = std::fmax(Back, LookOf(2, I * 0.003, -1.0, 9).Back);
	Check("a bolt goes all the way back and is home before the next shot", Back > 0.99 && LookOf(2, 0.0955, -1.0, 9).Back < 1e-6 && LookOf(1, 0.0955, -1.0, 9).Back < 1e-6);
	Check("an empty pistol stays open, a loaded one does not", LookOf(1, 5.0, -1.0, 0).Back > 0.99 && LookOf(1, 5.0, -1.0, 3).Back < 1e-6);
	Check("the pump is worked after the shot", LookOf(3, 0.1, -1.0, 3).Back < 1e-6 && LookOf(3, 0.35, -1.0, 3).Back > 0.99 && LookOf(3, 0.6, -1.0, 3).Back < 1e-6);
	Check("a launcher shows its rocket only when it is loaded", LookOf(4, 9.0, -1.0, 1).bMag && !LookOf(4, 9.0, -1.0, 0).bMag);
}

static std::string ReadFile(const std::string& Path)
{
	std::ifstream In(Path, std::ios::binary);
	std::stringstream Text;
	Text << In.rdbuf();
	return Text.str();
}

// Every move in the plugin's Moves folder (their names given after --moves) is read and posed on the made-up skeleton: every joint stays
// a finite number, no bone is stretched, and (the whole body) a foot is on the floor unless the move jumps.
static void Shipped(const std::string& Dir, const std::vector<std::string>& Files)
{
	std::printf("the game's moves (%d in %s)\n", int(Files.size()), Dir.c_str());
	const FBody B = MakeBody();
	FRig Rig;
	std::string Why;
	const std::vector<FXf> Local = B.Ref(31);
	Rig.Build(B.Names, B.Parents, Local, Why);
	for (const std::string& F : Files)
	{
		FMove M;
		const bool bRead = ParseMove(ReadFile(Dir + "/" + F), M, Why);
		Check((F + " is read").c_str(), bRead, Why);
		if (!bRead) continue;
		Check((F + ": its name is its file's").c_str(), M.Name + ".txt" == F, M.Name);
		bool bFinite = true, bFloor = true;
		double Stretch = 0.0;
		for (size_t K = 0; K < M.Frames.size(); ++K)
		{
			FPose P;
			P.From(Rig, Local);
			Apply(Rig, P, M.Frames[K], M.Mode);
			double Low = 1e30;
			for (int I = 0; I < Rig.Num(); ++I)
			{
				const FVec V = P.At(I);
				bFinite = bFinite && std::isfinite(V.X) && std::isfinite(V.Y) && std::isfinite(V.Z);
				const int Pa = Rig.Parents[size_t(I)];
				if (Pa >= 0 && I != Rig.Bone[Pelvis])          // (the hips themselves are moved, up or down, to put a foot on the floor)
					Stretch = std::fmax(Stretch, std::fabs(Length(P.At(I) - P.At(Pa)) - Length(Rig.At(I) - Rig.At(Pa))));
				if (I == Rig.Bone[FootL] || I == Rig.Bone[FootR] || I == Rig.BallBone[0] || I == Rig.BallBone[1])
					Low = std::fmin(Low, Dot(V, Rig.Up) - Dot(Rig.At(I), Rig.Up));
			}
			if (M.Frames[K].bLow) Low = LowestOf(Rig, P);          // (lying, kneeling: whatever of the body it is on)
			if (M.Mode == EMode::Full) bFloor = bFloor && std::fabs(Low - M.Frames[K].Lift * Rig.LegLength) < 0.01;
		}
		Check((F + ": every frame poses (no joint lost, no bone stretched" + (M.Mode == EMode::Full ? ", on the floor with it)" : ")")).c_str(),
		      bFinite && bFloor && Stretch < 0.01, std::to_string(Stretch) + " cm");
		// a punch, a kick, the knife: its blows land while it plays, not in its first moment or as it ends, and never two at once
		if (F.rfind("Punch_", 0) == 0 || F.rfind("Kick_", 0) == 0 || F.rfind("Stab_", 0) == 0)
		{
			const std::vector<double> At = Strikes(M, F[0] == 'K');
			bool bGood = !At.empty();
			std::string Said;
			for (size_t K = 0; K < At.size(); ++K)
			{
				bGood = bGood && At[K] > 0.08 && At[K] < M.Length() * 0.85 && (K == 0 || At[K] - At[K - 1] > 0.12);
				Said += std::to_string(At[K]) + " ";
			}
			Check((F + ": its blows land while it plays").c_str(), bGood, Said + "of " + std::to_string(M.Length()));
		}
		// a cycle ends where it starts
		if (M.bLoop)
		{
			double Off = std::fabs(M.Frames.front().Lift - M.Frames.back().Lift);
			for (int P = 0; P < NumParts; ++P) Off = std::fmax(Off, Length(M.Frames.front().First[P] - M.Frames.back().First[P]));
			Check((F + ": it goes round (its last frame is its first)").c_str(), Off < 1e-6, std::to_string(Off));
		}
		// walking and running at the speed its stride says: a foot on the floor stays where it is on the floor, not sliding (the body
		// going forward as fast as the floor goes back under the foot)
		if (M.bLoop && M.Stride > 0.0 && M.Mode == EMode::Full)
		{
			const double Speed = M.Stride * Rig.LegLength / M.Length();
			// (flat out, from a clip of someone really running: a foot is down for two or three frames and goes back faster and faster as it
			// pushes off, so there it is how it goes back over all of them that must be about as fast as the floor)
			const bool bFlatOut = Speed > 700.0;
			// (else: within a centimetre a frame, or a quarter of how far the floor goes in one, as the foot pushes off)
			const double Near = bFlatOut ? 6.0 : 0.4, Allowed = bFlatOut ? 0.4 * Speed / M.Fps : std::fmax(1.0, 0.25 * Speed / M.Fps);
			double Slide = 0.0, All = 0.0;
			int Planted = 0;
			std::vector<FPose> Poses(M.Frames.size());
			for (size_t K = 0; K < M.Frames.size(); ++K)
			{
				Poses[K].From(Rig, Local);
				Apply(Rig, Poses[K], M.Frames[K], M.Mode);
			}
			for (size_t K = 0; K + 1 < M.Frames.size(); ++K)
			{
				// (the ball of the foot, while it is on the floor: the foot flat, or rolling over it; not the heel, which is no bone)
				auto Up = [&](int Side, size_t At) { return Dot(Poses[At].At(Rig.BallBone[Side]), Rig.Up) - Dot(Rig.At(Rig.BallBone[Side]), Rig.Up); };
				auto Along = [&](int Side, size_t At) { return Dot(Poses[At].At(Rig.BallBone[Side]), Rig.Fwd) + Speed * double(At) / M.Fps; };
				for (int S = 0; S < 2; ++S)
				{
					const int Ball = Rig.BallBone[S];
					if (Ball < 0 || Up(S, K) > Near || Up(S, K + 1) > Near || M.Frames[K].Lift > 0.0 || M.Frames[K + 1].Lift > 0.0) continue;
					const double Was = Along(S, K), Now = Along(S, K + 1);
					// (a foot on its way up, skimming the floor, once the other has come down in front of it and stands still)
					const int O = 1 - S;
					if (!bFlatOut && Now > Was && Rig.BallBone[O] >= 0 && Up(O, K) < 1.5 && Up(O, K + 1) < 1.5 && Along(O, K) > Was
						&& std::fabs(Along(O, K + 1) - Along(O, K)) < 0.5) continue;
					All += Now - Was;
					Slide = std::fmax(Slide, std::fabs(Now - Was));
					++Planted;
				}
			}
			if (bFlatOut && Planted > 0) Slide = std::fabs(All / Planted);
			Check((F + ": at the speed its stride says, a foot on the floor does not slide").c_str(), Planted > (bFlatOut ? 1 : 4) && Slide < Allowed,
			      std::to_string(Slide) + " cm in a frame, " + std::to_string(Planted) + " times on the floor");
		}
		// a hold with the left hand on the gun: it reaches it, aimed (and ready, if both hands hold it then)
		if (M.Mode == EMode::Hold && M.Left.bAny)
		{
			double Miss = 0.0;
			for (size_t K = 0; K < M.Frames.size() && K < (M.Ready == EReady::Arms ? 2u : 1u); ++K)
			{
				FPose P;
				P.From(Rig, Local);
				Apply(Rig, P, M.Frames[K], M.Mode);
				ReachLeftHand(Rig, P, M.Left.Spot, M.Left.Knuckles, M.Left.Side);
				FVec O, X, Y, Z;
				GunNow(Rig, P, O, X, Y, Z);
				const FVec Hand = P.At(Rig.Bone[HandL]), Knuckles = (P.At(Rig.IndexBone[0]) + P.At(Rig.PinkyBone[0])) * 0.5;
				Miss = std::fmax(Miss, Length(Hand + (Knuckles - Hand) * 0.55 - (O + X * M.Left.Spot.X + Y * M.Left.Spot.Y + Z * M.Left.Spot.Z)));
			}
			Check((F + ": the left hand reaches where it holds the gun").c_str(), Miss < 1.0, std::to_string(Miss) + " cm");
		}
	}
}

// ------------------------------------------------------------------------------------------------------------------------ a preview

static int Preview(const char* MovePath, const char* OutPath)
{
	std::ifstream In(MovePath, std::ios::binary);
	std::stringstream Text;
	Text << In.rdbuf();
	FMove M;
	std::string Why;
	if (!ParseMove(Text.str(), M, Why)) { std::printf("%s: %s\n", MovePath, Why.c_str()); return 1; }
	const FBody B = MakeBody();
	FRig Rig;
	const std::vector<FXf> Local = B.Ref(17);
	if (!Rig.Build(B.Names, B.Parents, Local, Why)) { std::printf("rig: %s\n", Why.c_str()); return 1; }
	std::ofstream Out(OutPath);
	Out << "frame";
	for (const std::string& N : B.Names) Out << ',' << N << "_f," << N << "_r," << N << "_u";
	if (M.Left.bAny) Out << ",support_f,support_r,support_u";
	Out << '\n';
	const int Frames = int(M.Frames.size());
	for (int K = 0; K < Frames; ++K)
	{
		FPose P;
		P.From(Rig, Local);
		Apply(Rig, P, M.Frames[size_t(K)], M.Mode);
		// (the left hand on the gun as the game keeps it: aimed, and ready if both hands hold it then)
		const bool bSupport = M.Left.bAny && (K == 0 || M.Ready == EReady::Arms);
		if (bSupport) ReachLeftHand(Rig, P, M.Left.Spot, M.Left.Knuckles, M.Left.Side);
		Out << K;
		for (int I = 0; I < Rig.Num(); ++I)
		{
			const FVec V = P.At(I);
			Out << ',' << Dot(V, Rig.Fwd) << ',' << Dot(V, Rig.Right) << ',' << Dot(V, Rig.Up);
		}
		if (M.Left.bAny)
		{
			FVec O, X, Y, Z;
			GunNow(Rig, P, O, X, Y, Z);
			const FVec V = O + X * M.Left.Spot.X + Y * M.Left.Spot.Y + Z * M.Left.Spot.Z;
			Out << ',' << Dot(V, Rig.Fwd) << ',' << Dot(V, Rig.Right) << ',' << Dot(V, Rig.Up);
		}
		Out << '\n';
	}
	std::printf("%s: %d frames\n", OutPath, Frames);
	return 0;
}

int main(int Argc, char** Argv)
{
	if (Argc == 4 && std::string(Argv[1]) == "--preview") return Preview(Argv[2], Argv[3]);
	Arithmetic();
	Reading();
	Posing();
	Falling();
	Weapons();
	if (Argc > 2 && std::string(Argv[1]) == "--moves") Shipped(Argv[2], std::vector<std::string>(Argv + 3, Argv + Argc));
	std::printf(Failed ? "%d FAILED\n" : "all passed\n", Failed);
	return Failed ? 1 : 0;
}
