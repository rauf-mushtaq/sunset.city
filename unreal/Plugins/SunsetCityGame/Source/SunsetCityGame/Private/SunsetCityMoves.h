// Moves made from videos (unreal/tools/video_to_move.py writes them into the plugin's Moves folder), played on any character's skeleton.
//
// A move file holds, for each frame, which way each part of the body points: the hips, the chest, the head, the upper arms, forearms and
// hands, the thighs, shins and feet (x forward, y right, z up, as the person faced at the start). Nothing about lengths or bones: here each
// bone of the character's own skeleton is turned so that its part points the same way. Which way a bone "points" is read from the
// skeleton's reference pose (from a bone to the next one down the arm or leg, and which way the body faces), never from the bone's own
// axes, so it works whatever way a skeleton's bones were set up (City Sample's MetaHumans and Lyra's mannequin alike).
//
// Plain C++ (no Unreal), so that it is tested here without Unreal: unreal/Tests/cpp/moves_test.cpp. The game turns Unreal's bones into
// these types and back (SunsetCityBodyAnim.cpp).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace SunsetMoves
{
	struct FVec
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};
	inline FVec Make(double InX, double InY, double InZ) { FVec V; V.X = InX; V.Y = InY; V.Z = InZ; return V; }
	inline FVec operator+(const FVec& A, const FVec& B) { return Make(A.X + B.X, A.Y + B.Y, A.Z + B.Z); }
	inline FVec operator-(const FVec& A, const FVec& B) { return Make(A.X - B.X, A.Y - B.Y, A.Z - B.Z); }
	inline FVec operator*(const FVec& A, double S) { return Make(A.X * S, A.Y * S, A.Z * S); }
	inline FVec Mul(const FVec& A, const FVec& B) { return Make(A.X * B.X, A.Y * B.Y, A.Z * B.Z); }
	inline FVec Div(const FVec& A, const FVec& B) { return Make(A.X / B.X, A.Y / B.Y, A.Z / B.Z); }
	inline double Dot(const FVec& A, const FVec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	inline FVec Cross(const FVec& A, const FVec& B) { return Make(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X); }
	inline double Length(const FVec& A) { return std::sqrt(Dot(A, A)); }
	inline FVec Unit(const FVec& A, const FVec& Otherwise = FVec())
	{
		const double L = Length(A);
		return L > 1e-9 ? A * (1.0 / L) : Otherwise;
	}
	// A without its part along Axis (a unit vector)
	inline FVec Flat(const FVec& A, const FVec& Axis) { return A - Axis * Dot(A, Axis); }

	// A rotation, as Unreal's FQuat: X, Y, Z, W; A * B turns by B first, then by A.
	struct FRot
	{
		double X = 0.0, Y = 0.0, Z = 0.0, W = 1.0;
	};
	inline FRot MakeRot(double InX, double InY, double InZ, double InW) { FRot Q; Q.X = InX; Q.Y = InY; Q.Z = InZ; Q.W = InW; return Q; }
	inline FRot operator*(const FRot& A, const FRot& B)
	{
		return MakeRot(A.W * B.X + A.X * B.W + A.Y * B.Z - A.Z * B.Y,
		               A.W * B.Y - A.X * B.Z + A.Y * B.W + A.Z * B.X,
		               A.W * B.Z + A.X * B.Y - A.Y * B.X + A.Z * B.W,
		               A.W * B.W - A.X * B.X - A.Y * B.Y - A.Z * B.Z);
	}
	inline FRot Inverse(const FRot& Q) { return MakeRot(-Q.X, -Q.Y, -Q.Z, Q.W); }
	inline FRot Normal(const FRot& Q)
	{
		const double L = std::sqrt(Q.X * Q.X + Q.Y * Q.Y + Q.Z * Q.Z + Q.W * Q.W);
		return L > 1e-12 ? MakeRot(Q.X / L, Q.Y / L, Q.Z / L, Q.W / L) : FRot();
	}
	inline FVec Turn(const FRot& Q, const FVec& V)
	{
		const FVec U = Make(Q.X, Q.Y, Q.Z);
		const FVec T = Cross(U, V) * 2.0;
		return V + T * Q.W + Cross(U, T);
	}
	inline FRot AxisAngle(const FVec& Axis, double Radians)
	{
		const FVec A = Unit(Axis, Make(0, 0, 1));
		const double S = std::sin(Radians * 0.5);
		return MakeRot(A.X * S, A.Y * S, A.Z * S, std::cos(Radians * 0.5));
	}
	// the smallest turn taking unit vector A to unit vector B
	inline FRot Between(const FVec& A, const FVec& B)
	{
		const double D = Dot(A, B);
		if (D < -0.999999)
		{
			FVec Side = Cross(Make(1, 0, 0), A);
			if (Length(Side) < 1e-6) Side = Cross(Make(0, 1, 0), A);
			return AxisAngle(Side, 3.14159265358979323846);
		}
		const FVec C = Cross(A, B);
		return Normal(MakeRot(C.X, C.Y, C.Z, 1.0 + D));
	}
	// the rotation that takes x to the unit vector Primary and y to Secondary (made square to Primary)
	inline FRot FromAxes(const FVec& Primary, const FVec& Secondary)
	{
		const FVec AX = Unit(Primary, Make(1, 0, 0));
		FVec AY = Unit(Flat(Secondary, AX));
		if (Length(AY) < 0.5) AY = Unit(Flat(std::fabs(AX.Z) < 0.9 ? Make(0, 0, 1) : Make(1, 0, 0), AX));
		const FVec AZ = Cross(AX, AY);
		// the matrix with columns AX, AY, AZ, as a quaternion
		const double M00 = AX.X, M11 = AY.Y, M22 = AZ.Z;
		const double Tr = M00 + M11 + M22;
		FRot Q;
		if (Tr > 0.0)
		{
			const double S = std::sqrt(Tr + 1.0) * 2.0;
			Q = MakeRot((AY.Z - AZ.Y) / S, (AZ.X - AX.Z) / S, (AX.Y - AY.X) / S, 0.25 * S);
		}
		else if (M00 > M11 && M00 > M22)
		{
			const double S = std::sqrt(1.0 + M00 - M11 - M22) * 2.0;
			Q = MakeRot(0.25 * S, (AY.X + AX.Y) / S, (AZ.X + AX.Z) / S, (AY.Z - AZ.Y) / S);
		}
		else if (M11 > M22)
		{
			const double S = std::sqrt(1.0 + M11 - M00 - M22) * 2.0;
			Q = MakeRot((AY.X + AX.Y) / S, 0.25 * S, (AZ.Y + AY.Z) / S, (AZ.X - AX.Z) / S);
		}
		else
		{
			const double S = std::sqrt(1.0 + M22 - M00 - M11) * 2.0;
			Q = MakeRot((AZ.X + AX.Z) / S, (AZ.Y + AY.Z) / S, 0.25 * S, (AX.Y - AY.X) / S);
		}
		return Normal(Q);
	}
	inline FRot Slerp(const FRot& A, const FRot& B0, double T)
	{
		FRot B = B0;
		double C = A.X * B.X + A.Y * B.Y + A.Z * B.Z + A.W * B.W;
		if (C < 0.0) { B = MakeRot(-B.X, -B.Y, -B.Z, -B.W); C = -C; }
		if (C > 0.9995) return Normal(MakeRot(A.X + (B.X - A.X) * T, A.Y + (B.Y - A.Y) * T, A.Z + (B.Z - A.Z) * T, A.W + (B.W - A.W) * T));
		const double Th = std::acos(C), Sn = std::sin(Th);
		const double WA = std::sin((1.0 - T) * Th) / Sn, WB = std::sin(T * Th) / Sn;
		return MakeRot(A.X * WA + B.X * WB, A.Y * WA + B.Y * WB, A.Z * WA + B.Z * WB, A.W * WA + B.W * WB);
	}
	// a share (0..1) of a turn
	inline FRot Part(const FRot& Q, double T) { return Slerp(FRot(), Q, T); }

	// A bone's place, as Unreal's FTransform: Mul(Local, Parent) is the bone in its parent's space (Unreal's Local * Parent).
	struct FXf
	{
		FRot R;
		FVec T;
		FVec S = Make(1, 1, 1);
	};
	inline FXf Mul(const FXf& Local, const FXf& Parent)
	{
		FXf O;
		O.R = Normal(Parent.R * Local.R);
		O.T = Turn(Parent.R, Mul(Parent.S, Local.T)) + Parent.T;
		O.S = Mul(Local.S, Parent.S);
		return O;
	}
	// Child relative to Parent (both in the same space): Mul(Relative(C, P), P) == C
	inline FXf Relative(const FXf& Child, const FXf& Parent)
	{
		FXf O;
		const FRot Back = Inverse(Parent.R);
		O.R = Normal(Back * Child.R);
		O.T = Div(Turn(Back, Child.T - Parent.T), Parent.S);
		O.S = Div(Child.S, Parent.S);
		return O;
	}

	// ------------------------------------------------------------------------------------------------------------------------ the move files

	enum EPart { Pelvis, Chest, Head, UpperArmL, LowerArmL, HandL, UpperArmR, LowerArmR, HandR, ThighL, CalfL, FootL, ThighR, CalfR, FootR, NumParts };
	inline const char* PartName(int P)
	{
		static const char* Names[NumParts] = { "pelvis", "chest", "head", "upperarm_l", "lowerarm_l", "hand_l", "upperarm_r", "lowerarm_r", "hand_r",
			"thigh_l", "calf_l", "foot_l", "thigh_r", "calf_r", "foot_r" };
		return P >= 0 && P < NumParts ? Names[P] : "";
	}
	// Parts given by one direction (the rest by two: along or forward, then the way it bends or up)
	inline bool OneWay(int P) { return P == LowerArmL || P == LowerArmR || P == CalfL || P == CalfR; }

	// Full: the whole body. Upper: the spine, the head and the arms, over the legs as they go. Torso: the spine and the head only (the arms go
	// with the chest as they are: a flinch while a gun is aimed). Hold: a gun held (the first frame aimed, the second low and ready). Added: the
	// spine, the head and the arms turned as far as the move turns them from its first frame, whatever they were doing (a shot, someone hit).
	enum class EMode { Full, Upper, Hold, Torso, Added };

	// What a hold's ready frame moves: Turned (a hold of one frame: that frame turned down, the right arm only), Right (the second frame's
	// right arm), Arms (both arms) or None (nothing: the hold shows only while aiming).
	enum class EReady { Turned, Right, Arms, None };

	// The fingers: the thumb, the index, the middle, the ring and the little finger, three bones each. Which way a finger's bone points is given
	// in its hand's own directions: x the knuckles' way (from the wrist to them), y the index finger's side, z the palm's side.
	enum { NumFingerBones = 15 };
	struct FFingers
	{
		bool bAny = false;
		FVec Way[NumFingerBones];
	};

	// The left hand on a gun: its palm at Spot in the gun's frame (x along the barrel, y right, z up, from the middle of its grip), its knuckles
	// and its index finger's side these ways.
	struct FLeft
	{
		bool bAny = false;
		FVec Spot, Knuckles, Side;
	};

	struct FFrame
	{
		double Lift = 0.0;          // how high the lowest foot is off the floor, as a share of the leg's length (jumps)
		FVec First[NumParts], Second[NumParts];
		bool bCollar = false;       // the shoulders: how far each collar bone points from where it does at rest (left, right), in the chest's directions
		FVec Collar[2];
		FFingers Fingers[2];        // (left, right)
		FLeft Left;                 // (a reload) where the left hand is on the gun just now
		double HipsX = 0.0, HipsY = 0.0;          // (someone's own steps) how far the hips are ahead and to the right of where the body is, in leg lengths
		bool bLow = false;          // it lies, kneels or leans on its hands: Lift is how high the lowest of the whole body is, not of the feet
	};

	struct FMove
	{
		std::string Name;
		double Fps = 30.0;
		EMode Mode = EMode::Full;
		double Aim = 0.0;                 // how far it turns to where the camera looks (0..1; its frames are aimed level and straight ahead)
		EReady Ready = EReady::Turned;    // (holds)
		FLeft Left;                       // (holds) the left hand holds the gun, there
		bool bGun = false;                // (holds) how the gun lies in the right hand, in the hand's own directions (as FFingers): its barrel, its top,
		FVec GunBarrel, GunTop, GunAt;    // and the middle of its grip from the wrist, in lengths of the palm (from the wrist to the knuckles)
		FFingers Fingers[2];              // (holds) the fingers round it (left, right)
		bool bLoop = false;               // it goes round and round (walking, breathing): the last frame is the first again
		double Stride = 0.0;              // (walking, running) how far the body goes from its first frame to its last, as a share of the leg's length
		int Rounds = 1;                   // (...) how many times round the legs go in it (a right step and a left one: once round)
		std::vector<double> Blows;        // (a punch, a kick, the knife) when each blow lands, in seconds, if the file says (else Strikes works it out)
		std::vector<double> Travel;       // (a roll) how far forward the body has gone at each frame, as a share of the leg's length
		std::vector<double> Path;         // (a fall, getting up, a step with a punch) where the hips have gone since the first frame: forward, right, forward,
		                                  // right..., as shares of the leg's length. The game takes the whole person along; its frames are bLow
		std::vector<double> Root;         // (someone's own steps: SunsetCityGait.h) where the body has got to at each frame since the first, and how far it has
		                                  // turned: forward, right (leg lengths), to the right (radians), forward...
		std::vector<FFrame> Frames;
		double Length() const { return Frames.size() > 1 ? double(Frames.size() - 1) / Fps : 0.0; }
	};

	// Numbers one after another, at most Max of them, into V: how many there were.
	inline int Numbers(const std::string& From, double* V, int Max)
	{
		const char* C = From.c_str();
		int N = 0;
		for (; N < Max; ++N)
		{
			char* Next = nullptr;
			V[N] = std::strtod(C, &Next);
			if (Next == C) break;
			C = Next;
		}
		return N;
	}

	inline FFingers FingersOf(const double* V)
	{
		FFingers F;
		F.bAny = true;
		for (int I = 0; I < NumFingerBones; ++I) F.Way[I] = Unit(Make(V[I * 3], V[I * 3 + 1], V[I * 3 + 2]), Make(1, 0, 0));
		return F;
	}

	inline FLeft LeftOf(const double* V)
	{
		FLeft L;
		L.bAny = true;
		L.Spot = Make(V[0], V[1], V[2]);
		L.Knuckles = Unit(Make(V[3], V[4], V[5]), Make(1, 0, 0));
		L.Side = Unit(Make(V[6], V[7], V[8]), Make(0, 0, 1));
		return L;
	}

	// Reads a move file (the text). False, with why, if it is not one.
	inline bool ParseMove(const std::string& Text, FMove& Out, std::string& Why)
	{
		Out = FMove();
		size_t Pos = 0;
		int Expect = -1, Line = 0;
		bool bAimSaid = false;
		std::vector<double> Hips;
		while (Pos < Text.size())
		{
			size_t End = Text.find('\n', Pos);
			if (End == std::string::npos) End = Text.size();
			std::string L = Text.substr(Pos, End - Pos);
			Pos = End + 1;
			++Line;
			if (!L.empty() && L.back() == '\r') L.pop_back();
			if (L.empty() || L[0] == '#') continue;
			const size_t Sp = L.find(' ');
			const std::string Key = L.substr(0, Sp);
			const std::string Rest = Sp == std::string::npos ? std::string() : L.substr(Sp + 1);
			if (Key == "move") Out.Name = Rest;
			else if (Key == "fps") Out.Fps = std::atof(Rest.c_str());
			else if (Key == "mode") Out.Mode = Rest == "upper" ? EMode::Upper : Rest == "hold" ? EMode::Hold : Rest == "torso" ? EMode::Torso : Rest == "added" ? EMode::Added : EMode::Full;
			else if (Key == "aim") { Out.Aim = std::fmin(1.0, std::fmax(0.0, std::atof(Rest.c_str()))); bAimSaid = true; }
			else if (Key == "loop") Out.bLoop = std::atoi(Rest.c_str()) != 0;
			else if (Key == "stride") Out.Stride = std::fmax(0.0, std::atof(Rest.c_str()));
			else if (Key == "rounds") Out.Rounds = std::max(1, std::atoi(Rest.c_str()));
			else if (Key == "travel" || Key == "blows" || Key == "path" || Key == "root" || Key == "hips")
			{
				std::vector<double>& Into = Key == "blows" ? Out.Blows : Key == "path" ? Out.Path : Key == "root" ? Out.Root : Key == "hips" ? Hips : Out.Travel;
				const char* C = Rest.c_str();
				for (char* Next = nullptr; ; C = Next)
				{
					const double V = std::strtod(C, &Next);
					if (Next == C) break;
					Into.push_back(V);
				}
			}
			else if (Key == "ready") Out.Ready = Rest == "right" ? EReady::Right : Rest == "arms" ? EReady::Arms : Rest == "none" ? EReady::None : EReady::Turned;
			else if (Key == "lefthand" || Key == "gun")
			{
				double V[9];
				const int N = Numbers(Rest, V, 9);
				if (N != 9) { Why = "line " + std::to_string(Line) + " (" + Key + ") has " + std::to_string(N) + " numbers, not 9"; return false; }
				if (Key == "lefthand") { Out.Left = LeftOf(V); continue; }
				Out.bGun = true;
				Out.GunBarrel = Unit(Make(V[0], V[1], V[2]), Make(1, 0, 0));
				Out.GunTop = Unit(Flat(Make(V[3], V[4], V[5]), Out.GunBarrel), Make(0, 1, 0));
				Out.GunAt = Make(V[6], V[7], V[8]);
			}
			else if (Key == "fingers_l" || Key == "fingers_r")
			{
				double V[NumFingerBones * 3];
				const int N = Numbers(Rest, V, NumFingerBones * 3);
				if (N != NumFingerBones * 3) { Why = "line " + std::to_string(Line) + " (" + Key + ") has " + std::to_string(N) + " numbers, not " + std::to_string(NumFingerBones * 3); return false; }
				Out.Fingers[Key.back() == 'r' ? 1 : 0] = FingersOf(V);
			}
			else if (Key == "c" || Key == "h" || Key == "l")          // (more about the frame just read: the shoulders, the fingers, the left hand on the gun)
			{
				if (Out.Frames.empty()) { Why = "line " + std::to_string(Line) + " (" + Key + ") comes before any frame"; return false; }
				FFrame& F = Out.Frames.back();
				const int Want = Key == "c" ? 6 : Key == "l" ? 9 : NumFingerBones * 6;
				double V[NumFingerBones * 6];
				const int N = Numbers(Rest, V, Want);
				if (N != Want) { Why = "line " + std::to_string(Line) + " (" + Key + ") has " + std::to_string(N) + " numbers, not " + std::to_string(Want); return false; }
				if (Key == "c") { F.bCollar = true; F.Collar[0] = Make(V[0], V[1], V[2]); F.Collar[1] = Make(V[3], V[4], V[5]); }
				else if (Key == "l") F.Left = LeftOf(V);
				else for (int Side = 0; Side < 2; ++Side) F.Fingers[Side] = FingersOf(V + Side * NumFingerBones * 3);
			}
			else if (Key == "frames") Expect = std::atoi(Rest.c_str());
			else if (Key == "parts")
			{
				std::string Want;
				for (int P = 0; P < NumParts; ++P) Want += std::string(P ? " " : "") + PartName(P);
				if (Rest != Want) { Why = "its parts are not the ones read here (line " + std::to_string(Line) + ")"; return false; }
			}
			else if (Key == "f")
			{
				double V[1 + NumParts * 6];
				const int N = Numbers(Rest, V, 1 + NumParts * 6);
				if (N != 1 + NumParts * 6) { Why = "line " + std::to_string(Line) + " has " + std::to_string(N) + " numbers, not " + std::to_string(1 + NumParts * 6); return false; }
				FFrame F;
				F.Lift = V[0];
				for (int P = 0; P < NumParts; ++P)
				{
					F.First[P] = Unit(Make(V[1 + P * 6], V[2 + P * 6], V[3 + P * 6]));
					F.Second[P] = Unit(Make(V[4 + P * 6], V[5 + P * 6], V[6 + P * 6]));
				}
				Out.Frames.push_back(F);
			}
		}
		if (Out.Name.empty()) { Why = "it has no name (no \"move\" line)"; return false; }
		if (Out.Fps <= 0.0) { Why = "its frame rate is not above 0"; return false; }
		if (Out.Frames.empty()) { Why = "it has no frames"; return false; }
		if (Expect >= 0 && Expect != int(Out.Frames.size())) { Why = "it says " + std::to_string(Expect) + " frames but has " + std::to_string(Out.Frames.size()); return false; }
		if (!Out.Travel.empty() && Out.Travel.size() != Out.Frames.size())
		{
			Why = "its travel has " + std::to_string(Out.Travel.size()) + " numbers for " + std::to_string(Out.Frames.size()) + " frames";
			return false;
		}
		if (!Out.Path.empty())
		{
			if (Out.Path.size() != Out.Frames.size() * 2)
			{
				Why = "its path has " + std::to_string(Out.Path.size()) + " numbers for " + std::to_string(Out.Frames.size()) + " frames";
				return false;
			}
			for (FFrame& F : Out.Frames) F.bLow = true;
		}
		if ((!Out.Root.empty() && Out.Root.size() != Out.Frames.size() * 3) || (!Hips.empty() && Hips.size() != Out.Frames.size() * 2))
		{
			Why = "its root and hips have " + std::to_string(Out.Root.size()) + " and " + std::to_string(Hips.size()) + " numbers for " + std::to_string(Out.Frames.size()) + " frames";
			return false;
		}
		for (size_t K = 0; K * 2 + 1 < Hips.size(); ++K) { Out.Frames[K].HipsX = Hips[K * 2]; Out.Frames[K].HipsY = Hips[K * 2 + 1]; }
		if (!bAimSaid) Out.Aim = Out.Mode == EMode::Hold ? 1.0 : 0.0;          // (a hold aims, unless it says otherwise)
		return true;
	}

	inline FFingers Mix(const FFingers& F0, const FFingers& F1, double A)
	{
		if (!F0.bAny || !F1.bAny) return F0.bAny ? F0 : F1;
		FFingers O;
		O.bAny = true;
		for (int I = 0; I < NumFingerBones; ++I) O.Way[I] = Unit(F0.Way[I] * (1.0 - A) + F1.Way[I] * A, F0.Way[I]);
		return O;
	}

	inline FLeft Mix(const FLeft& F0, const FLeft& F1, double A)
	{
		if (!F0.bAny || !F1.bAny) return F0.bAny ? F0 : F1;
		FLeft O;
		O.bAny = true;
		O.Spot = F0.Spot + (F1.Spot - F0.Spot) * A;
		O.Knuckles = Unit(F0.Knuckles * (1.0 - A) + F1.Knuckles * A, F0.Knuckles);
		O.Side = Unit(F0.Side * (1.0 - A) + F1.Side * A, F0.Side);
		return O;
	}

	// A share (A, 0..1) of the way from one frame to another.
	inline FFrame Mix(const FFrame& F0, const FFrame& F1, double A)
	{
		FFrame O;
		O.Lift = F0.Lift + (F1.Lift - F0.Lift) * A;
		O.HipsX = F0.HipsX + (F1.HipsX - F0.HipsX) * A;
		O.HipsY = F0.HipsY + (F1.HipsY - F0.HipsY) * A;
		for (int P = 0; P < NumParts; ++P)
		{
			O.First[P] = Unit(F0.First[P] * (1.0 - A) + F1.First[P] * A, F0.First[P]);
			O.Second[P] = Unit(F0.Second[P] * (1.0 - A) + F1.Second[P] * A, F0.Second[P]);
		}
		O.bCollar = F0.bCollar || F1.bCollar;
		for (int Side = 0; Side < 2; ++Side)
		{
			O.Collar[Side] = F0.Collar[Side] * (1.0 - A) + F1.Collar[Side] * A;
			O.Fingers[Side] = Mix(F0.Fingers[Side], F1.Fingers[Side], A);
		}
		O.Left = Mix(F0.Left, F1.Left, A);
		O.bLow = F0.bLow || F1.bLow;
		return O;
	}

	// The move at Time seconds (between two frames: in between them), held at its last frame after its end.
	inline FFrame Sample(const FMove& M, double Time)
	{
		if (M.Frames.size() == 1 || Time <= 0.0) return M.Frames.front();
		const double At = Time * M.Fps;
		const size_t K = size_t(At);
		if (K + 1 >= M.Frames.size()) return M.Frames.back();
		return Mix(M.Frames[K], M.Frames[K + 1], At - double(K));
	}

	// A move that goes round (bLoop) at Phase of the way round (any number: only what is after the point counts).
	inline FFrame SampleRound(const FMove& M, double Phase)
	{
		const double P = Phase - std::floor(Phase);
		return Sample(M, P * M.Length());
	}

	// How fast the body goes forward at Time in a move that travels (a roll), in leg lengths a second (never backwards; 0 for any other move).
	inline double TravelRate(const FMove& M, double Time)
	{
		if (M.Travel.size() < 2 || Time < 0.0) return 0.0;
		const size_t K = size_t(Time * M.Fps);
		if (K + 1 >= M.Travel.size()) return 0.0;
		return std::fmax(0.0, (M.Travel[K + 1] - M.Travel[K]) * M.Fps);
	}

	// Where the hips have gone at Time in a move with a path (X forward, Y right, in leg lengths; nowhere for any other move).
	inline FVec PathAt(const FMove& M, double Time)
	{
		const size_t N = M.Path.size() / 2;
		if (N < 2 || Time <= 0.0) return FVec();
		const double At = std::fmin(Time * M.Fps, double(N - 1));
		const size_t K = std::min(size_t(At), N - 2);
		const double A = At - double(K);
		return Make(M.Path[K * 2] + (M.Path[K * 2 + 2] - M.Path[K * 2]) * A, M.Path[K * 2 + 1] + (M.Path[K * 2 + 3] - M.Path[K * 2 + 1]) * A, 0.0);
	}

	// Which way someone lies at Time (towards their head, on the floor: X forward, Y right of how they face; short if they stand), and how far their
	// belly points up (1: on their back, -1: on their face).
	inline FVec LiesTo(const FFrame& F, double& BellyUp)
	{
		BellyUp = (F.First[Pelvis].Z + F.First[Chest].Z) * 0.5;
		const FVec Up = F.Second[Pelvis] + F.Second[Chest];
		return Make(Up.X * 0.5, Up.Y * 0.5, 0.0);
	}

	// When a blow lands (seconds into the move): each time a fist (or a foot or a knee, bFeet) is nearly as far forward as it gets, having
	// come from well behind that. One for a punch, several for several punches; the furthest of all, if none stands out. At most four.
	inline std::vector<double> Strikes(const FMove& M, bool bFeet)
	{
		if (!M.Blows.empty()) return M.Blows;
		std::vector<double> Out;
		const size_t N = M.Frames.size();
		if (N < 2) return Out;
		std::vector<double> Reach[2];
		double Most = -1e30;
		size_t MostAt = 0;
		const size_t Soonest = std::min(N - 1, size_t(M.Fps * 0.1)), Latest = std::max(Soonest, (N - 1) * 4 / 5);          // (nothing lands in the first tenth of a second, or as it ends)
		for (int Side = 0; Side < 2; ++Side)
		{
			const int Up = bFeet ? (Side ? ThighR : ThighL) : (Side ? UpperArmR : UpperArmL);
			for (size_t K = 0; K < N; ++K)
			{
				const FFrame& F = M.Frames[K];
				// (a leg to its foot, or to its knee if that is further forward; an arm, with the shoulder the chest's lean and turn give it)
				double R = F.First[Up].X * 0.5 + F.First[Up + 1].X * 0.45;
				if (bFeet) R = std::fmax(R, F.First[Up].X * 0.55);
				else R += F.Second[Chest].X * 0.6 + F.First[Chest].Y * (Side ? -0.3 : 0.3);
				Reach[Side].push_back(R);
				if (K >= Soonest && K <= Latest && R > Most) { Most = R; MostAt = K; }
			}
		}
		std::vector<std::pair<double, double>> Found;          // (when, how far)
		for (int Side = 0; Side < 2; ++Side)
		{
			const std::vector<double>& R = Reach[Side];
			double Behind = R[0];          // (the furthest back it has been since the last blow)
			for (size_t K = 1; K + 1 < N; ++K)
			{
				Behind = std::fmin(Behind, R[K]);
				if (K < Soonest || K > Latest || R[K] < R[K - 1] || R[K] < R[K + 1] || R[K] < Most * 0.85 || R[K] - Behind < 0.35) continue;
				Found.push_back(std::make_pair(double(K) / M.Fps, R[K]));
				Behind = R[K];
			}
		}
		if (Found.empty()) Found.push_back(std::make_pair(double(MostAt) / M.Fps, Most));
		std::sort(Found.begin(), Found.end());
		// (two within a fifth of a second are one blow: the further of them)
		std::vector<std::pair<double, double>> Apart;
		for (const std::pair<double, double>& B : Found)
		{
			if (Apart.empty() || B.first - Apart.back().first > 0.2) Apart.push_back(B);
			else if (B.second > Apart.back().second) Apart.back() = B;
		}
		for (const std::pair<double, double>& B : Apart) if (Out.size() < 4) Out.push_back(B.first);
		return Out;
	}

	// ------------------------------------------------------------------------------------------------------------------------ the skeleton

	inline std::string Lower(const std::string& S)
	{
		std::string O = S;
		for (char& C : O) if (C >= 'A' && C <= 'Z') C = char(C - 'A' + 'a');
		return O;
	}

	struct FRig
	{
		std::vector<int> Parents;
		std::vector<FXf> RefLocal, RefSpace;          // the reference pose: each bone in its parent's space, and in the character's space
		int Bone[NumParts];                           // the bone each part turns (the chest: the top of the spine)
		std::vector<int> Spine, Neck;                 // the spine's bones from the pelvis up, the neck's (with the head last)
		int Child[NumParts];                          // the next bone down each arm and leg (where a part points to), or -1
		int IndexBone[2] = { -1, -1 }, PinkyBone[2] = { -1, -1 }, BallBone[2] = { -1, -1 };
		int CollarBone[2] = { -1, -1 };               // (left, right)
		bool bFingers[2] = { false, false };          // (all fifteen finger bones found)
		int FingerBone[2][NumFingerBones];
		FVec FingerWay[2][NumFingerBones];            // which way each finger bone points, in its own space (to the next joint; the last as the one before it)
		FVec Fwd, Right, Up;                          // which way the reference pose faces, in the character's space
		FVec RefFirst[NumParts], RefSecond[NumParts]; // each part's directions in the reference pose
		double LegLength = 90.0;

		int Find(const std::vector<std::string>& Names, const char* Want) const
		{
			const std::string W = Want;
			for (size_t I = 0; I < Names.size(); ++I) if (Lower(Names[I]) == W) return int(I);
			return -1;
		}

		// From the skeleton's bone names, parents (each before its children) and reference pose. False, with why, if it is not a body.
		bool Build(const std::vector<std::string>& Names, const std::vector<int>& InParents, const std::vector<FXf>& InRefLocal, std::string& Why)
		{
			Parents = InParents;
			RefLocal = InRefLocal;
			const int N = int(Names.size());
			if (N == 0 || int(Parents.size()) != N || int(RefLocal.size()) != N) { Why = "no bones"; return false; }
			RefSpace.assign(size_t(N), FXf());
			for (int I = 0; I < N; ++I)
			{
				if (Parents[size_t(I)] >= I) { Why = "a bone comes before its parent"; return false; }
				RefSpace[size_t(I)] = Parents[size_t(I)] < 0 ? RefLocal[size_t(I)] : Mul(RefLocal[size_t(I)], RefSpace[size_t(Parents[size_t(I)])]);
			}
			for (int P = 0; P < NumParts; ++P) { Bone[P] = -1; Child[P] = -1; }
			static const char* Need[][2] = {
				{ "pelvis", nullptr }, { nullptr, nullptr }, { "head", nullptr },
				{ "upperarm_l", "lowerarm_l" }, { "lowerarm_l", "hand_l" }, { "hand_l", nullptr },
				{ "upperarm_r", "lowerarm_r" }, { "lowerarm_r", "hand_r" }, { "hand_r", nullptr },
				{ "thigh_l", "calf_l" }, { "calf_l", "foot_l" }, { "foot_l", nullptr },
				{ "thigh_r", "calf_r" }, { "calf_r", "foot_r" }, { "foot_r", nullptr } };
			for (int P = 0; P < NumParts; ++P)
			{
				if (!Need[P][0]) continue;
				Bone[P] = Find(Names, Need[P][0]);
				if (Bone[P] < 0) { Why = std::string("it has no ") + Need[P][0]; return false; }
				if (Need[P][1]) { Child[P] = Find(Names, Need[P][1]); if (Child[P] < 0) { Why = std::string("it has no ") + Need[P][1]; return false; } }
			}
			Spine.clear();
			for (const char* S : { "spine_01", "spine_02", "spine_03", "spine_04", "spine_05" }) { const int B = Find(Names, S); if (B >= 0) Spine.push_back(B); }
			if (Spine.empty()) { Why = "it has no spine_01"; return false; }
			Bone[Chest] = Spine.back();
			Neck.clear();
			for (const char* S : { "neck_01", "neck_02" }) { const int B = Find(Names, S); if (B >= 0) Neck.push_back(B); }
			Neck.push_back(Bone[Head]);
			const char* Side[2] = { "_l", "_r" };
			for (int K = 0; K < 2; ++K)
			{
				IndexBone[K] = Find(Names, (std::string("index_01") + Side[K]).c_str());
				PinkyBone[K] = Find(Names, (std::string("pinky_01") + Side[K]).c_str());
				BallBone[K] = Find(Names, (std::string("ball") + Side[K]).c_str());
				CollarBone[K] = Find(Names, (std::string("clavicle") + Side[K]).c_str());
				static const char* Finger[5] = { "thumb_0", "index_0", "middle_0", "ring_0", "pinky_0" };
				bFingers[K] = true;
				for (int F = 0; F < 5; ++F)
				{
					int B[3];
					for (int J = 0; J < 3; ++J)
					{
						B[J] = FingerBone[K][F * 3 + J] = Find(Names, (std::string(Finger[F]) + char('1' + J) + Side[K]).c_str());
						if (B[J] < 0) bFingers[K] = false;
					}
					if (B[0] < 0 || B[1] < 0 || B[2] < 0) continue;
					FingerWay[K][F * 3] = Turn(Inverse(RefSpace[size_t(B[0])].R), Unit(At(B[1]) - At(B[0])));
					FingerWay[K][F * 3 + 1] = Turn(Inverse(RefSpace[size_t(B[1])].R), Unit(At(B[2]) - At(B[1])));
					FingerWay[K][F * 3 + 2] = FingerWay[K][F * 3 + 1];
				}
			}

			// which way the body faces: up from the pelvis to the head; left from the right thigh to the left
			const FVec Zc = Make(0, 0, 1);
			const FVec ToHead = Unit(At(Bone[Head]) - At(Bone[Pelvis]), Zc);
			Up = Dot(ToHead, Zc) > 0.7 ? Zc : ToHead;
			const FVec Left = Unit(Flat(At(Bone[ThighL]) - At(Bone[ThighR]), Up));
			if (Length(Left) < 0.5) { Why = "its thighs are not side by side"; return false; }
			Fwd = Unit(Cross(Up, Left));          // (Unreal's axes: forward = up x left, right = up x forward)
			Right = Unit(Cross(Up, Fwd));
			LegLength = Length(At(Child[ThighL]) - At(Bone[ThighL])) + Length(At(Child[CalfL]) - At(Bone[CalfL]));

			RefFirst[Pelvis] = Fwd; RefSecond[Pelvis] = Up;
			RefFirst[Chest] = Fwd; RefSecond[Chest] = Up;
			RefFirst[Head] = Fwd; RefSecond[Head] = Up;
			for (int K = 0; K < 2; ++K)
			{
				const int UA = K ? UpperArmR : UpperArmL, LA = K ? LowerArmR : LowerArmL, HA = K ? HandR : HandL;
				const int TH = K ? ThighR : ThighL, CA = K ? CalfR : CalfL, FO = K ? FootR : FootL;
				RefFirst[UA] = Unit(At(Child[UA]) - At(Bone[UA]));
				RefSecond[UA] = Unit(Flat(Fwd, RefFirst[UA]));          // (an elbow bends forward)
				RefFirst[LA] = Unit(At(Child[LA]) - At(Bone[LA]));
				if (IndexBone[K] >= 0 && PinkyBone[K] >= 0)
				{
					const FVec Knuckles = (At(IndexBone[K]) + At(PinkyBone[K])) * 0.5;
					RefFirst[HA] = Unit(Knuckles - At(Bone[HA]), RefFirst[LA]);
					RefSecond[HA] = Unit(Flat(At(IndexBone[K]) - At(PinkyBone[K]), RefFirst[HA]));
				}
				else
				{
					RefFirst[HA] = RefFirst[LA];
					RefSecond[HA] = Unit(Flat(Fwd, RefFirst[HA]));
				}
				RefFirst[TH] = Unit(At(Child[TH]) - At(Bone[TH]));
				RefSecond[TH] = Unit(Flat(Fwd * -1.0, RefFirst[TH]));          // (a knee bends back)
				RefFirst[CA] = Unit(At(Child[CA]) - At(Bone[CA]));
				RefFirst[FO] = BallBone[K] >= 0 ? Unit(Flat(At(BallBone[K]) - At(Bone[FO]), Up), Fwd) : Fwd;
				RefSecond[FO] = Up;
			}
			return true;
		}

		FVec At(int B) const { return RefSpace[size_t(B)].T; }
		int Num() const { return int(Parents.size()); }
	};

	// ------------------------------------------------------------------------------------------------------------------------ posing

	// A pose being made: each bone in its parent's space and in the character's.
	struct FPose
	{
		std::vector<FXf> Local, Space;

		void From(const FRig& Rig, const std::vector<FXf>& InLocal)
		{
			Local = InLocal;
			Space.assign(InLocal.size(), FXf());
			Refresh(Rig, 0);
		}
		void Refresh(const FRig& Rig, int Start)
		{
			for (int I = Start; I < int(Local.size()); ++I)
			{
				const int Pa = Rig.Parents[size_t(I)];
				Space[size_t(I)] = Pa < 0 ? Local[size_t(I)] : Mul(Local[size_t(I)], Space[size_t(Pa)]);
			}
		}
		// turns bone B by Q (in the character's space, about the bone itself); what hangs from it follows
		void TurnBone(const FRig& Rig, int B, const FRot& Q)
		{
			FXf S = Space[size_t(B)];
			S.R = Normal(Q * S.R);
			const int Pa = Rig.Parents[size_t(B)];
			Local[size_t(B)] = Pa < 0 ? S : Relative(S, Space[size_t(Pa)]);
			Refresh(Rig, B);
		}
		void MoveBone(const FRig& Rig, int B, const FVec& By)
		{
			FXf S = Space[size_t(B)];
			S.T = S.T + By;
			const int Pa = Rig.Parents[size_t(B)];
			Local[size_t(B)] = Pa < 0 ? S : Relative(S, Space[size_t(Pa)]);
			Refresh(Rig, B);
		}
		FVec At(int B) const { return Space[size_t(B)].T; }
	};

	// How a part is turned now: the turn that takes its reference directions to where they are now.
	inline FRot PartNow(const FRig& Rig, const FPose& Pose, int Which)
	{
		const int B = Rig.Bone[Which];
		const FRot Since = Pose.Space[size_t(B)].R * Inverse(Rig.RefSpace[size_t(B)].R);
		return Since * FromAxes(Rig.RefFirst[Which], Rig.RefSecond[Which]);
	}

	// The turn that takes the part from how it is to the two directions wanted.
	inline FRot ToWanted(const FRig& Rig, const FPose& Pose, int Which, const FVec& First, const FVec& Second)
	{
		return FromAxes(First, Second) * Inverse(PartNow(Rig, Pose, Which));
	}

	// How high the lowest of the body is over the floor: the soles, the knees, the seat, the back and the chest, the shoulders, the elbows, the hands and
	// the head, each as thick as it is on a person whose legs are as long.
	inline double LowestOf(const FRig& Rig, const FPose& Pose, bool bFeetOnly = false)
	{
		double Low = 1e30;
		for (int K = 0; K < 2; ++K)
		{
			for (int B : { Rig.Bone[K ? FootR : FootL], Rig.BallBone[K] })
			{
				if (B >= 0) Low = std::fmin(Low, Dot(Pose.At(B), Rig.Up) - Dot(Rig.At(B), Rig.Up));
			}
		}
		if (bFeetOnly) return Low;
		const double Leg = Rig.LegLength;
		const auto Round = [&](const FVec& At, double Thick) { Low = std::fmin(Low, Dot(At, Rig.Up) - Thick * Leg); };
		const FRot Hips = PartNow(Rig, Pose, Pelvis), Trunk = PartNow(Rig, Pose, Chest), Skull = PartNow(Rig, Pose, Head);
		const FVec HipFwd = Turn(Hips, Make(1, 0, 0)), TrunkFwd = Turn(Trunk, Make(1, 0, 0)), Face = Turn(Skull, Make(1, 0, 0)), Crown = Turn(Skull, Make(0, 1, 0));
		Round(Pose.At(Rig.Bone[Chest]) + TrunkFwd * (0.05 * Leg), 0.125);
		Round(Pose.At(Rig.Bone[Head]) + Crown * (0.10 * Leg) + Face * (0.02 * Leg), 0.11);
		for (int K = 0; K < 2; ++K)
		{
			Round(Pose.At(Rig.Bone[K ? ThighR : ThighL]) - HipFwd * (0.02 * Leg), 0.115);
			Round(Pose.At(Rig.Bone[K ? CalfR : CalfL]), 0.062);
			Round(Pose.At(Rig.Bone[K ? UpperArmR : UpperArmL]), 0.07);
			Round(Pose.At(Rig.Bone[K ? LowerArmR : LowerArmL]), 0.045);
			Round(Pose.At(Rig.Bone[K ? HandR : HandL]), 0.035);
			if (Rig.IndexBone[K] >= 0) Round(Pose.At(Rig.IndexBone[K]), 0.022);
			if (Rig.PinkyBone[K] >= 0) Round(Pose.At(Rig.PinkyBone[K]), 0.022);
		}
		return Low;
	}

	// The move's directions (x forward, y right, z up) in the character's space.
	inline FVec InBody(const FRig& Rig, const FVec& V) { return Rig.Fwd * V.X + Rig.Right * V.Y + Rig.Up * V.Z; }

	// How a move is put on. Aimed: up (Pitch above 0) or down, and to the right (Yaw above 0) or left, in radians; the head, the arms and
	// the hands go all the way, the chest half. bOnlyRightArm: only the right arm and hand (the gun hand, held ready), the rest as it is.
	// bArmsOnly: both arms and hands, the rest as it is.
	struct FHow
	{
		double Pitch = 0.0, Yaw = 0.0;
		bool bOnlyRightArm = false, bArmsOnly = false;
		double LegsYaw = 0.0;          // (Full) the hips and the legs turned this far to the right (radians): walking to the side or back
	};

	// Poses Pose (which starts as the character's own) as the move's frame F. Full: the whole body, the feet put on the floor (or as high
	// as the move jumps); Upper and Hold: the spine, the head and the arms only, over the legs and hips as they are.
	inline void Apply(const FRig& Rig, FPose& Pose, const FFrame& F, EMode Mode, const FHow& How = FHow())
	{
		// (pitched about the body's right, then turned about its up: in Unreal's numbers a turn about up by + goes to the right, and one
		// about the right by - goes up)
		const FRot Aim = AxisAngle(Rig.Up, How.Yaw) * AxisAngle(Rig.Right, -How.Pitch);
		const FRot HalfAim = AxisAngle(Rig.Up, How.Yaw * 0.5) * AxisAngle(Rig.Right, -How.Pitch * 0.5);
		const bool bAimed = How.Pitch != 0.0 || How.Yaw != 0.0;
		const FRot Legs = AxisAngle(Rig.Up, How.LegsYaw);
		FVec W1[NumParts], W2[NumParts];
		for (int P = 0; P < NumParts; ++P)
		{
			W1[P] = InBody(Rig, F.First[P]);
			W2[P] = InBody(Rig, F.Second[P]);
			if (How.LegsYaw != 0.0 && (P == Pelvis || P >= ThighL))
			{
				W1[P] = Turn(Legs, W1[P]);
				W2[P] = Turn(Legs, W2[P]);
			}
			if (!bAimed || !(P == Chest || P == Head || (P >= UpperArmL && P <= HandR))) continue;
			const FRot& By = P == Chest ? HalfAim : Aim;
			W1[P] = Turn(By, W1[P]);
			W2[P] = Turn(By, W2[P]);
		}
		const bool bArmsOnly = How.bOnlyRightArm || How.bArmsOnly;
		const bool bFull = Mode == EMode::Full && !bArmsOnly;

		if (bFull) Pose.TurnBone(Rig, Rig.Bone[Pelvis], ToWanted(Rig, Pose, Pelvis, W1[Pelvis], W2[Pelvis]));

		// the chest, shared out along the spine; the head along the neck
		if (!bArmsOnly)
		{
			const FRot Q = ToWanted(Rig, Pose, Chest, W1[Chest], W2[Chest]);
			const double Share = 1.0 / double(Rig.Spine.size());
			for (int B : Rig.Spine) Pose.TurnBone(Rig, B, Part(Q, Share));
			const FRot H = ToWanted(Rig, Pose, Head, W1[Head], W2[Head]);
			const double HShare = 1.0 / double(Rig.Neck.size());
			for (int B : Rig.Neck) Pose.TurnBone(Rig, B, Part(H, HShare));
		}

		auto Limb = [&](int Top, int Mid, int Tip)
		{
			// the top bone by where it points and which way its joint bends; the middle one only by where it points (the joint's
			// bend is then right); the end (a hand, a foot) by both its directions
			Pose.TurnBone(Rig, Rig.Bone[Top], ToWanted(Rig, Pose, Top, W1[Top], W2[Top]));
			const FVec Now = Unit(Pose.At(Rig.Child[Mid]) - Pose.At(Rig.Bone[Mid]));
			Pose.TurnBone(Rig, Rig.Bone[Mid], Between(Now, W1[Mid]));
			Pose.TurnBone(Rig, Rig.Bone[Tip], ToWanted(Rig, Pose, Tip, W1[Tip], W2[Tip]));
		};
		if (Mode == EMode::Torso && !bArmsOnly) return;
		// the shoulders go up and forward with the arms, as the move says
		if (F.bCollar)
		{
			const FRot Since = Pose.Space[size_t(Rig.Bone[Chest])].R * Inverse(Rig.RefSpace[size_t(Rig.Bone[Chest])].R);
			for (int K = How.bOnlyRightArm ? 1 : 0; K < 2; ++K)
			{
				const int B = Rig.CollarBone[K], Arm = Rig.Bone[K ? UpperArmR : UpperArmL];
				if (B < 0) continue;
				const FVec Rest = Unit(Rig.At(Arm) - Rig.At(B)), Off = F.Collar[K];
				const FVec Want = Turn(Since, Unit(Rest + Rig.Fwd * Off.X + Rig.Right * Off.Y + Rig.Up * Off.Z, Rest));
				Pose.TurnBone(Rig, B, Between(Unit(Pose.At(Arm) - Pose.At(B), Want), Want));
			}
		}
		if (!How.bOnlyRightArm) Limb(UpperArmL, LowerArmL, HandL);
		Limb(UpperArmR, LowerArmR, HandR);
		if (!bFull) return;
		Limb(ThighL, CalfL, FootL);
		Limb(ThighR, CalfR, FootR);

		// on the floor with it: the feet (the lowest of the ankles and balls of the feet, against where they are in the reference pose), or whatever it lies on
		const double Lowest = LowestOf(Rig, Pose, !F.bLow);
		const double Want = F.Lift * Rig.LegLength;
		Pose.MoveBone(Rig, Rig.Bone[Pelvis], Rig.Up * (Want - Lowest) + Rig.Fwd * (F.HipsX * Rig.LegLength) + Rig.Right * (F.HipsY * Rig.LegLength));
	}

	// A move put on over the pose as it is, whatever that is (a shot's kick, a flinch: Added, Torso): each part turned as far as the move has turned it
	// since its first frame, Weight (0..1) of the way. So a gun kicks up from where it is aimed, and someone hit goes on walking. Torso: the chest and
	// the head only, the arms carried along with them.
	inline void AddMove(const FRig& Rig, FPose& Pose, const FMove& M, double Time, double Weight, const FHow& How = FHow())
	{
		if (M.Frames.size() < 2 || Weight <= 0.0) return;
		const FFrame Now = Sample(M, Time);
		const FFrame& First = M.Frames.front();
		const FRot Aim = AxisAngle(Rig.Up, How.Yaw) * AxisAngle(Rig.Right, -How.Pitch);
		const FRot HalfAim = AxisAngle(Rig.Up, How.Yaw * 0.5) * AxisAngle(Rig.Right, -How.Pitch * 0.5);
		const int Last = M.Mode == EMode::Torso ? int(Head) : int(HandR);
		FRot Want[NumParts];
		for (int P = Chest; P <= Last; ++P)
		{
			const FVec A1 = InBody(Rig, First.First[P]), B1 = InBody(Rig, Now.First[P]);
			const FRot Since = OneWay(P) ? Between(A1, B1)
				: FromAxes(B1, InBody(Rig, Now.Second[P])) * Inverse(FromAxes(A1, InBody(Rig, First.Second[P])));
			const FRot& By = P == Chest ? HalfAim : Aim;
			Want[P] = Part(By * Since * Inverse(By), std::fmin(1.0, Weight)) * PartNow(Rig, Pose, P);
		}
		const auto Go = [&](int P, const std::vector<int>& Along)
		{
			const FRot Q = Want[P] * Inverse(PartNow(Rig, Pose, P));
			const double Share = 1.0 / double(Along.size());
			for (int B : Along) Pose.TurnBone(Rig, B, Part(Q, Share));
		};
		Go(Chest, Rig.Spine);
		Go(Head, Rig.Neck);
		for (int P = UpperArmL; P <= Last; ++P) Pose.TurnBone(Rig, Rig.Bone[P], Want[P] * Inverse(PartNow(Rig, Pose, P)));
	}

	// Bone From and every bone that hangs from it, added to Mask (which has a place for every bone).
	inline void MarkFrom(const FRig& Rig, int From, std::vector<char>& Mask)
	{
		if (From < 0) return;
		for (int I = From; I < Rig.Num(); ++I)
		{
			const int Pa = Rig.Parents[size_t(I)];
			if (I == From || (Pa >= 0 && Mask[size_t(Pa)])) Mask[size_t(I)] = 1;
		}
	}

	// Which bones a mode changes: all (Full), or the spine and all above it (Upper, Hold, Torso); with bOnlyRightArm, the right arm and all
	// on it; with bArmsOnly, both arms.
	inline void Changes(const FRig& Rig, EMode Mode, std::vector<char>& Out, const FHow& How = FHow())
	{
		const int N = Rig.Num();
		const bool bAll = Mode == EMode::Full && !How.bOnlyRightArm && !How.bArmsOnly;
		Out.assign(size_t(N), bAll ? 1 : 0);
		if (bAll) return;
		if (How.bOnlyRightArm || How.bArmsOnly)
		{
			MarkFrom(Rig, Rig.CollarBone[1] >= 0 ? Rig.CollarBone[1] : Rig.Bone[UpperArmR], Out);
			if (!How.bOnlyRightArm) MarkFrom(Rig, Rig.CollarBone[0] >= 0 ? Rig.CollarBone[0] : Rig.Bone[UpperArmL], Out);
			return;
		}
		MarkFrom(Rig, Rig.Spine.front(), Out);
	}

	// Base blended towards Moved by Weight (0..1), for the bones in Mask.
	inline void Blend(std::vector<FXf>& Base, const std::vector<FXf>& Moved, double Weight, const std::vector<char>& Mask)
	{
		if (Weight <= 0.0) return;
		for (size_t I = 0; I < Base.size() && I < Moved.size(); ++I)
		{
			if (!Mask[I]) continue;
			if (Weight >= 1.0) { Base[I] = Moved[I]; continue; }
			Base[I].R = Slerp(Base[I].R, Moved[I].R, Weight);
			Base[I].T = Base[I].T + (Moved[I].T - Base[I].T) * Weight;
		}
	}

	// Where a move's blows land when this body does it: when (seconds into it), and how far ahead and to the right of where the hips began the fist or
	// the foot is then, and how high over the floor (cm).
	struct FStrike { double At = 0.0, Ahead = 0.0, Across = 0.0, High = 0.0; int Side = 1; };
	inline std::vector<FStrike> StrikesOf(const FRig& Rig, const FMove& M, bool bFeet)
	{
		std::vector<FStrike> Out;
		if (M.Frames.empty()) return Out;
		for (const double At : Strikes(M, bFeet))
		{
			FPose Pose;
			Pose.From(Rig, Rig.RefLocal);
			Apply(Rig, Pose, Sample(M, At), M.Mode);
			const FVec Gone = PathAt(M, At) * Rig.LegLength;
			FStrike S;
			S.At = At;
			S.Ahead = -1e30;
			for (int K = 0; K < 2; ++K)
			{
				const int Knuckle = Rig.IndexBone[K] >= 0 ? Rig.IndexBone[K] : Rig.Bone[K ? HandR : HandL];
				const int Ball = Rig.BallBone[K] >= 0 ? Rig.BallBone[K] : Rig.Bone[K ? FootR : FootL];
				const FVec P = Pose.At(bFeet ? Ball : Knuckle);
				const double Ahead = Dot(P, Rig.Fwd) + Gone.X;
				if (Ahead > S.Ahead) { S.Ahead = Ahead; S.Across = Dot(P, Rig.Right) + Gone.Y; S.High = Dot(P, Rig.Up); S.Side = K; }
			}
			Out.push_back(S);
		}
		return Out;
	}

	// One pose giving way to another without a jump. When what plays changes, how far each bone is just then from where the new one has it is kept,
	// and let go over a short while: so what plays is always the whole of it, from wherever the body was (walking, half way through a punch, limp on
	// the road). The lowest of the body goes from the height it had to the one it gets, so that nobody sinks in or floats on the way.
	struct FEase
	{
		std::vector<FXf> Last;          // (the pose shown last, each bone in its parent's space)
		std::vector<FRot> Turned;
		std::vector<FVec> Moved;
		double LowWas = 0.0, Time = 0.0, Over = 0.0;
		bool bOn = false;

		// New plays from now on.
		void Begin(const FRig& Rig, const std::vector<FXf>& New, double InOver)
		{
			bOn = InOver > 1e-4 && Last.size() == New.size() && int(New.size()) == Rig.Num();
			if (!bOn) return;
			Time = 0.0;
			Over = InOver;
			FPose Was;
			Was.From(Rig, Last);
			LowWas = LowestOf(Rig, Was);
			Turned.resize(New.size());
			Moved.resize(New.size());
			for (size_t I = 0; I < New.size(); ++I)
			{
				Turned[I] = Normal(Last[I].R * Inverse(New[I].R));
				Moved[I] = Last[I].T - New[I].T;
			}
		}
		// Base, what plays now, eased from what played before (Dt seconds after the last time).
		void Go(const FRig& Rig, std::vector<FXf>& Base, double Dt)
		{
			if (bOn && Turned.size() == Base.size())
			{
				Time += Dt;
				const double A = Time / Over;
				if (A >= 1.0) bOn = false;
				else
				{
					const double W = 1.0 - A * A * (3.0 - 2.0 * A);
					FPose P;
					P.From(Rig, Base);
					const double LowNow = LowestOf(Rig, P);
					for (size_t I = 0; I < Base.size(); ++I)
					{
						Base[I].R = Normal(Part(Turned[I], W) * Base[I].R);
						Base[I].T = Base[I].T + Moved[I] * W;
					}
					P.From(Rig, Base);
					P.MoveBone(Rig, Rig.Bone[Pelvis], Rig.Up * (LowNow + (LowWas - LowNow) * W - LowestOf(Rig, P)));
					Base = P.Local;
				}
			}
			else bOn = false;
			Last = Base;
		}
	};

	// (for trying a grip out while the game runs: added to every gun's place in the hand, in centimetres along the hand, to the index finger's
	// side and to the palm's, and turned by degrees up, to the palm's side and about the barrel)
	struct FGripTrim { double Move[3] = { 0.0, 0.0, 0.0 }, Tilt[3] = { 0.0, 0.0, 0.0 }; };
	inline FGripTrim& GripTrim() { static FGripTrim T; return T; }

	// A hand's palm: from the wrist to between the knuckles.
	inline double PalmOf(const FRig& Rig, int Side)
	{
		return Length((Rig.At(Rig.IndexBone[Side]) + Rig.At(Rig.PinkyBone[Side])) * 0.5 - Rig.At(Rig.Bone[Side ? HandR : HandL]));
	}

	// Where a hand holds a gun, in the hand bone's own space: Along, the way the barrel points; Top, the top of the gun; Grip, the middle of its
	// grip. As the hold says (Hold, a move file with a "gun" line), else as a hand closes round a pistol's grip: the barrel along the hand, a
	// little to the little finger's side and in towards the palm's, the grip in front of the palm. False if the hand has no fingers to tell by.
	inline bool GunInHand(const FRig& Rig, int Side, FVec& Along, FVec& Top, FVec& Grip, const FMove* Hold = nullptr)
	{
		const int Which = Side ? HandR : HandL, H = Rig.Bone[Which];
		if (H < 0 || Rig.IndexBone[Side] < 0 || Rig.PinkyBone[Side] < 0) return false;
		const FRot Back = Inverse(Rig.RefSpace[size_t(H)].R);
		const FVec P = Turn(Back, Rig.RefFirst[Which]), S = Turn(Back, Rig.RefSecond[Which]);
		const FVec N = Side ? Cross(P, S) : Cross(S, P);          // (the palm's side)
		FVec Barrel = Make(0.975, -0.12, 0.17), Up = Make(0.12, 0.99, -0.03), Place = Make(0.76, -0.07, 0.36);
		if (Hold && Hold->bGun) { Barrel = Hold->GunBarrel; Up = Hold->GunTop; Place = Hold->GunAt; }
		const FGripTrim& Trim = GripTrim();
		const auto Out = [&](const FVec& V) { return P * V.X + S * V.Y + N * V.Z; };
		Along = Unit(Out(Barrel));
		Top = Unit(Flat(Out(Up), Along));
		if (Trim.Tilt[0] != 0.0 || Trim.Tilt[1] != 0.0 || Trim.Tilt[2] != 0.0)
		{
			const double Deg = 3.14159265358979323846 / 180.0;
			const FVec Across = Cross(Along, Top);
			Along = Unit(Along + Top * std::tan(Trim.Tilt[0] * Deg) + Unit(Flat(N, Along), Across) * std::tan(Trim.Tilt[1] * Deg));
			Top = Unit(Flat(Turn(AxisAngle(Along, Trim.Tilt[2] * Deg), Top), Along));
		}
		Grip = Out(Place * PalmOf(Rig, Side) + Make(Trim.Move[0], Trim.Move[1], Trim.Move[2]));
		return true;
	}

	// Where the gun in the right hand is now (as GunInHand puts it): its frame's middle (its grip) and its ways (X along the barrel, Y its
	// right, Z its top), in the character's space. False if the hand has no fingers to tell by.
	inline bool GunNow(const FRig& Rig, const FPose& Pose, FVec& O, FVec& X, FVec& Y, FVec& Z, const FMove* Hold = nullptr)
	{
		FVec Along, Top, Grip;
		if (!GunInHand(Rig, 1, Along, Top, Grip, Hold)) return false;
		const FXf& H = Pose.Space[size_t(Rig.Bone[HandR])];
		O = H.T + Turn(H.R, Mul(H.S, Grip));
		X = Unit(Turn(H.R, Along));
		Z = Unit(Flat(Turn(H.R, Top), X));
		Y = Cross(Z, X);
		return true;
	}

	// The left hand put on the gun in the right hand: its palm at Spot (in the gun's frame: x along the barrel, y right, z up, from the middle
	// of its grip), its knuckles and its index finger's side pointing Knuckles and Side (also the gun's), the arm bent to reach it with the
	// elbow on the side it is on now, the shoulder brought forward if the arm alone does not get there. False if the hands have no fingers to
	// tell by. (Too far away: the arm straight towards it.)
	inline bool ReachLeftHand(const FRig& Rig, FPose& Pose, const FVec& Spot, const FVec& Knuckles, const FVec& Side, const FMove* Hold = nullptr)
	{
		FVec O, X, Y, Z;
		if (!GunNow(Rig, Pose, O, X, Y, Z, Hold) || Rig.IndexBone[0] < 0 || Rig.PinkyBone[0] < 0) return false;
		const FVec K = Unit(X * Knuckles.X + Y * Knuckles.Y + Z * Knuckles.Z, X);
		const FVec S = Unit(Flat(X * Side.X + Y * Side.Y + Z * Side.Z, K), Z);
		const int Ua = Rig.Bone[UpperArmL], La = Rig.Bone[LowerArmL], Hl = Rig.Bone[HandL];
		const double Palm = PalmOf(Rig, 0) * 0.55;
		const FVec Wrist = O + X * Spot.X + Y * Spot.Y + Z * Spot.Z - K * Palm;

		const double A = Length(Pose.At(La) - Pose.At(Ua)), B = Length(Pose.At(Hl) - Pose.At(La));
		if (A < 1e-3 || B < 1e-3) return false;
		if (const int Cb = Rig.CollarBone[0]; Cb >= 0)
		{
			// (the collar bone turned towards it just as far as it needs, up to 25 degrees)
			const FVec Root = Pose.At(Cb), Bone = Pose.At(Ua) - Root, To = Wrist - Root;
			const double C = Length(Bone), W = Length(To), Reach = (A + B) * 0.985;
			const FVec Axis = Unit(Cross(Bone, To));
			if (C > 1e-3 && W > 1e-3 && Length(Axis) > 0.5 && Length(Wrist - Pose.At(Ua)) > Reach)
			{
				const double Between0 = std::acos(std::fmin(1.0, std::fmax(-1.0, Dot(Bone, To) / (C * W))));
				const double Needs = std::acos(std::fmin(1.0, std::fmax(-1.0, (W * W + C * C - Reach * Reach) / (2.0 * W * C))));
				Pose.TurnBone(Rig, Cb, AxisAngle(Axis, std::fmin(0.436, std::fmax(0.0, Between0 - Needs))));
			}
		}
		const FVec Sh = Pose.At(Ua), El = Pose.At(La);
		const FVec U = Unit(Wrist - Sh, Rig.Fwd);
		const double D = std::fmin(A + B - 1e-3, std::fmax(std::fabs(A - B) + 1e-3, Length(Wrist - Sh)));
		const FVec Pole = Unit(Flat(El - Sh, U), Unit(Flat(Rig.Up * -1.0, U), Rig.Right * -1.0));
		const double Ca = std::fmin(1.0, std::fmax(-1.0, (A * A + D * D - B * B) / (2.0 * A * D)));
		const double Sa = std::sqrt(std::fmax(0.0, 1.0 - Ca * Ca));
		const FVec NewEl = Sh + (U * Ca + Pole * Sa) * A;
		Pose.TurnBone(Rig, Ua, Between(Unit(El - Sh), Unit(NewEl - Sh)));
		const FVec ElNow = Pose.At(La);
		Pose.TurnBone(Rig, La, Between(Unit(Pose.At(Hl) - ElNow), Unit(Sh + U * D - ElNow)));
		Pose.TurnBone(Rig, Hl, ToWanted(Rig, Pose, HandL, K, S));
		return true;
	}

	// The bones of an arm (its shoulder with it) added to Mask.
	inline void MarkArm(const FRig& Rig, int Side, std::vector<char>& Mask)
	{
		MarkFrom(Rig, Rig.CollarBone[Side] >= 0 ? Rig.CollarBone[Side] : Rig.Bone[Side ? UpperArmR : UpperArmL], Mask);
	}

	// A hand's fingers closed (or opened) as F says, Weight (0..1) of the way from how they are. The hand stays where it is.
	inline void PoseFingers(const FRig& Rig, FPose& Pose, int Side, const FFingers& F, double Weight)
	{
		if (!F.bAny || Weight <= 0.0 || !Rig.bFingers[Side]) return;
		const int Which = Side ? HandR : HandL, H = Rig.Bone[Which];
		const FRot Since = Pose.Space[size_t(H)].R * Inverse(Rig.RefSpace[size_t(H)].R);
		const FVec K = Turn(Since, Rig.RefFirst[Which]), S = Turn(Since, Rig.RefSecond[Which]), N = Side ? Cross(K, S) : Cross(S, K);
		for (int I = 0; I < NumFingerBones; ++I)
		{
			const size_t B = size_t(Rig.FingerBone[Side][I]);
			const FXf& Pa = Pose.Space[size_t(Rig.Parents[B])];
			FXf Here = Mul(Pose.Local[B], Pa);          // (its own finger's bones before it have turned)
			const FVec Want = Unit(K * F.Way[I].X + S * F.Way[I].Y + N * F.Way[I].Z, K);
			Here.R = Normal(Part(Between(Turn(Here.R, Rig.FingerWay[Side][I]), Want), std::fmin(1.0, Weight)) * Here.R);
			Pose.Space[B] = Here;
			Pose.Local[B] = Relative(Here, Pa);
		}
	}

	// How fingers lie, for the moves that do not say: a fist, a hand round a pistol's grip with a finger on the trigger, round something thick
	// (a gun's fore-end), round a handle (a knife), flat round another hand, or at rest.
	enum class EHand { Rest, Fist, Trigger, Round, Handle, Cup };
	inline FFingers HandOf(EHand How)
	{
		// each finger's three bones by how far they are bent from the knuckles' way towards the palm, in degrees; the thumb by its directions
		struct FBends { double Finger[4][3]; double Thumb[9]; };
		static const FBends All[6] = {
			{ { { 14, 38, 50 }, { 22, 52, 68 }, { 26, 60, 76 }, { 28, 62, 80 } }, { 0.80, 0.50, 0.33, 0.93, 0.20, 0.31, 0.96, 0.05, 0.28 } },
			{ { { 66, 158, 228 }, { 72, 164, 232 }, { 74, 164, 232 }, { 74, 160, 228 } }, { 0.62, 0.38, 0.69, 0.72, -0.18, 0.67, 0.60, -0.58, 0.55 } },
			{ { { 16, 52, 88 }, { 78, 146, 200 }, { 86, 146, 200 }, { 88, 146, 200 } }, { 0.62, 0.52, 0.59, 0.80, 0.18, 0.57, 0.86, 0.04, 0.51 } },
			{ { { 40, 82, 122 }, { 46, 90, 130 }, { 50, 94, 134 }, { 54, 98, 136 } }, { 0.50, 0.66, 0.56, 0.62, 0.40, 0.68, 0.58, 0.22, 0.78 } },
			{ { { 58, 138, 196 }, { 70, 148, 204 }, { 76, 150, 206 }, { 80, 150, 206 } }, { 0.55, 0.45, 0.70, 0.66, 0.02, 0.75, 0.62, -0.30, 0.72 } },
			{ { { 36, 74, 104 }, { 44, 84, 112 }, { 46, 86, 114 }, { 46, 84, 112 } }, { 0.70, 0.68, 0.22, 0.90, 0.40, 0.16, 0.95, 0.26, 0.17 } },
		};
		const FBends& B = All[int(How)];
		FFingers F;
		F.bAny = true;
		for (int J = 0; J < 3; ++J) F.Way[J] = Unit(Make(B.Thumb[J * 3], B.Thumb[J * 3 + 1], B.Thumb[J * 3 + 2]));
		static const double Spread[4] = { -0.02, -0.02, 0.0, 0.05 };
		for (int Each = 0; Each < 4; ++Each)
		{
			for (int J = 0; J < 3; ++J)
			{
				const double A = B.Finger[Each][J] * 3.14159265358979323846 / 180.0;
				F.Way[3 + Each * 3 + J] = Unit(Make(std::cos(A), Spread[Each], std::sin(A)));
			}
		}
		return F;
	}

	// The fingers of a move that does not say, by its name (what it is for): Side 0 the left hand, 1 the right.
	inline FFingers FingersFor(const std::string& Name, int Side)
	{
		const auto Has = [&Name](const char* Part) { return Name.find(Part) != std::string::npos; };
		if (Has("Fists") || Has("Punch") || Has("Kick") || Has("Swing_") || Has("Boot_") || Has("Block_") || Has("Dodge_")) return HandOf(EHand::Fist);
		if (Has("Fall_") || Has("Rise_") || Has("Cower_") || Has("Die")) return HandOf(EHand::Rest);
		if (Has("Knife") || Has("Stab")) return HandOf(Side ? EHand::Handle : EHand::Rest);
		if (Has("HostageHands")) return HandOf(EHand::Round);
		if (Has("Hostage")) return HandOf(Side ? EHand::Trigger : EHand::Fist);
		if (Has("Pistol")) return HandOf(Side ? EHand::Trigger : EHand::Cup);
		if (Has("SMG") || Has("Rifle") || Has("Shotgun") || Has("Rocket")) return HandOf(Side ? EHand::Trigger : EHand::Round);
		return FFingers();
	}
}
