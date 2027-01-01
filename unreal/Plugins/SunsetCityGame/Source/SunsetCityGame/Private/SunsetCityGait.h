// How someone stands, sets off, walks, runs, turns and stops: real recordings of one person, and at every moment the piece of them in which that person
// did what this one is about to do. No engine in it, so that it can be tried out on its own (unreal/Tests/cpp/gait_test.cpp); SunsetCityBodyAnim.cpp
// shows it on the player and on everybody the game puts out, each with recordings of their own.
//
// The recordings are move files that also say where the recorded person had got to and how far they had turned at each frame ("root"). FWay cuts
// them into moments: for each, where the person was going to be in the next 0.7 seconds, how they were going to be turned, where their feet were
// and how these went. FGait looks for the moment nearest to what is wanted now, a few times a second, and goes on from there as it was
// recorded: weight is shifted before the first step, a turn is stepped round, a run is braked. From one piece to another nothing is faded: the
// new one plays at once, and what the body was still doing otherwise dies away (FDrift).
//
// The game moves the person, not the recording. The body may lag behind it a little (a hand's breadth), as a real one does, is played a little
// faster or slower, and takes longer or shorter steps (FFeet), so that a foot that is on the ground stays exactly where it came down.
#pragma once

#include "SunsetCityMoves.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace SunsetGait
{
	inline const double Pi = 3.14159265358979323846;
	inline double Within(double Radians) { return std::remainder(Radians, 2.0 * Pi); }          // (-pi..pi)
	inline double Clamp(double V, double Low, double High) { return V < Low ? Low : V > High ? High : V; }
	// how much of something is gone after Dt seconds, if half of it goes in Half
	inline double Gone(double Dt, double Half) { return 1.0 - std::exp2(-Dt / std::fmax(1e-4, Half)); }

	// Where a body is and how it is turned: X, Y (forward and right, or the world's), Yaw to the right.
	struct FPlace
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0;
		FPlace() {}
		FPlace(double InX, double InY, double InYaw) : X(InX), Y(InY), Yaw(InYaw) {}
	};
	// B, given as A sees it (ahead of A, to A's right, turned from A)
	inline FPlace Then(const FPlace& A, const FPlace& B)
	{
		const double C = std::cos(A.Yaw), S = std::sin(A.Yaw);
		return FPlace(A.X + B.X * C - B.Y * S, A.Y + B.X * S + B.Y * C, A.Yaw + B.Yaw);
	}
	// how A sees B: Then(A, From(A, B)) is B
	inline FPlace From(const FPlace& A, const FPlace& B)
	{
		const double C = std::cos(A.Yaw), S = std::sin(A.Yaw), DX = B.X - A.X, DY = B.Y - A.Y;
		return FPlace(DX * C + DY * S, DY * C - DX * S, B.Yaw - A.Yaw);
	}

	// ------------------------------------------------------------------------------------------------------------------------ the recordings

	enum { Ahead = 3, NumMarks = 26, NumKinds = 5 };
	inline double LookAt(int K) { return K == 0 ? 0.2 : K == 1 ? 0.4 : 0.7; }          // (seconds from now)

	// What a moment is told apart by, in this order: where they will be (6 numbers), how they will be turned (6), where the feet are (6), how fast the
	// feet go (6), how fast the body goes (2); and how much each of the five counts.
	inline int KindOf(int Mark) { return Mark < 6 ? 0 : Mark < 12 ? 1 : Mark < 18 ? 2 : Mark < 24 ? 3 : 4; }
	inline double Counts(int Kind) { return Kind == 1 ? 1.5 : Kind == 2 ? 0.75 : 1.0; }

	struct FClip
	{
		const SunsetMoves::FMove* Move = nullptr;
		int First = 0, Num = 0;          // its moments, among all
		FPlace Whole;                    // (one that goes round) how far once round takes them
		bool bAsked = false;             // only when asked for (a stretch, a look round), never found by itself
		double Dear = 0.0;               // (somebody else's, borrowed for setting off, stopping and turning) left again as soon as their own will do
	};

	// The ball of a foot, from the body's own place, in leg lengths; Z from the hip joints.
	inline SunsetMoves::FVec BallOf(const SunsetMoves::FFrame& F, int K)
	{
		using namespace SunsetMoves;
		const FVec Side = Cross(F.Second[Pelvis], F.First[Pelvis]);
		const FVec Hip = Make(F.HipsX, F.HipsY, 0.0) + Side * (K ? 0.11 : -0.11);
		return Hip + F.First[K ? ThighR : ThighL] * 0.5 + F.First[K ? CalfR : CalfL] * 0.5 + F.First[K ? FootR : FootL] * 0.16 - F.Second[K ? FootR : FootL] * 0.07;
	}
	inline double HeelOf(const SunsetMoves::FFrame& F, int K)          // (how high its ankle is, over where it would be with the foot flat under the ball)
	{
		using namespace SunsetMoves;
		return (Cross(F.Second[Pelvis], F.First[Pelvis]) * (K ? 0.11 : -0.11) + F.First[K ? ThighR : ThighL] * 0.5 + F.First[K ? CalfR : CalfL] * 0.5).Z - 0.07;
	}

	// All the recordings of one person's way of moving.
	class FWay
	{
	public:
		std::vector<FClip> Clips;
		std::vector<float> Marks;                 // NumMarks for each moment, ready to be compared
		std::vector<int> ClipOf;                  // which recording each moment is of
		std::vector<unsigned char> Down;          // which feet are on the ground (1: the left one, 2: the right one)
		double Per[NumKinds] = { 1, 1, 1, 1, 1 };

		int Num() const { return int(ClipOf.size()); }

		// From these moves (they must stay where they are). One that does not go round and whose name ends in "_" and a letter is only played when asked
		// for. Own: what the names of their own begin with (empty: all of them are their own); of the others only what it takes to get from one way of
		// going to another is used. False if there is nothing in them to go by.
		bool Build(const std::vector<const SunsetMoves::FMove*>& Moves, const std::string& Own = std::string())
		{
			Clips.clear();
			Marks.clear();
			ClipOf.clear();
			Down.clear();
			for (const SunsetMoves::FMove* M : Moves)
			{
				if (!M || M->Frames.size() < 4 || M->Root.size() != M->Frames.size() * 3) continue;
				FClip C;
				C.Move = M;
				C.First = Num();
				C.Num = int(M->Frames.size()) - (M->bLoop ? 1 : 0);          // (the last frame of one that goes round is its first)
				const size_t L = M->Root.size() - 3;
				if (M->bLoop) C.Whole = From(FPlace(M->Root[0], M->Root[1], M->Root[2]), FPlace(M->Root[L], M->Root[L + 1], M->Root[L + 2]));
				const std::string& N = M->Name;
				C.bAsked = !M->bLoop && N.size() > 2 && N[N.size() - 2] == '_' && N.back() >= 'A' && N.back() <= 'Z';
				C.Dear = Own.empty() || N.compare(0, Own.size(), Own) == 0 || (M->bLoop && std::hypot(C.Whole.X, C.Whole.Y) < 0.1) ? 0.0 : 1.6;
				Clips.push_back(C);
				for (int I = 0; I < C.Num; ++I) ClipOf.push_back(int(Clips.size()) - 1);
				Steps(Clips.back());
			}
			if (Clips.empty()) return false;
			std::vector<double> Raw(size_t(Num()) * NumMarks);
			for (int I = 0; I < Num(); ++I) MarksOf(I, &Raw[size_t(I) * NumMarks]);

			// each kind by how much it differs from moment to moment
			for (int Kind = 0; Kind < NumKinds; ++Kind)
			{
				double Sum = 0.0;
				int Many = 0;
				for (int J = 0; J < NumMarks; ++J)
				{
					if (KindOf(J) != Kind) continue;
					double Mean = 0.0, Off = 0.0;
					for (int I = 0; I < Num(); ++I) Mean += Raw[size_t(I) * NumMarks + size_t(J)];
					Mean /= double(Num());
					for (int I = 0; I < Num(); ++I) { const double D = Raw[size_t(I) * NumMarks + size_t(J)] - Mean; Off += D * D; }
					Sum += Off / double(Num());
					++Many;
				}
				static const double Least[NumKinds] = { 0.6, 0.45, 0.2, 1.2, 0.8 };          // (all of them walking straight on: not every hair's breadth counts)
				Per[Kind] = Counts(Kind) / std::fmax(Least[Kind], std::sqrt(Sum / double(std::max(1, Many))));
			}
			Marks.resize(Raw.size());
			for (size_t I = 0; I < Raw.size(); ++I) Marks[I] = float(Raw[I] * Per[KindOf(int(I % NumMarks))]);
			return true;
		}

		double LengthOf(int Clip) const { return Clips[size_t(Clip)].Move->Length(); }
		bool Loops(int Clip) const { return Clips[size_t(Clip)].Move->bLoop; }

		// The moment nearest to a time in a recording.
		int MomentAt(int Clip, double Time) const
		{
			const FClip& C = Clips[size_t(Clip)];
			int I = int(std::lround(Time * C.Move->Fps));
			if (C.Move->bLoop) { I %= C.Num; if (I < 0) I += C.Num; }
			return C.First + std::max(0, std::min(C.Num - 1, I));
		}
		double TimeOf(int Moment) const { const FClip& C = Clips[size_t(ClipOf[size_t(Moment)])]; return double(Moment - C.First) / C.Move->Fps; }

		// Where the recorded person had got to, any time before, in or after the recording (it goes on as it began or ended; round and round if it goes round).
		FPlace RootAt(int Clip, double Time) const
		{
			const FClip& C = Clips[size_t(Clip)];
			const double Long = C.Move->Length();
			if (C.Move->bLoop)
			{
				const double Times = std::floor(Time / Long);
				FPlace At = Track(*C.Move, Time - Times * Long);
				if (Times > 0.0) for (int I = 0; I < int(Times); ++I) At = Then(C.Whole, At);
				else for (int I = 0; I < int(-Times); ++I) At = Then(From(C.Whole, FPlace()), At);
				return At;
			}
			if (Time >= 0.0 && Time <= Long) return Track(*C.Move, Time);
			const double Step = 2.0 / C.Move->Fps, T0 = Time < 0.0 ? 0.0 : Long - Step;
			const FPlace A = Track(*C.Move, T0), B = Track(*C.Move, T0 + Step), End = Time < 0.0 ? A : B;
			const double Past = (Time < 0.0 ? Time : Time - Long) / Step;
			return FPlace(End.X + (B.X - A.X) * Past, End.Y + (B.Y - A.Y) * Past, End.Yaw);
		}
		// how it went on from one time to another, as seen from the first
		FPlace Between(int Clip, double T0, double T1) const { return From(RootAt(Clip, T0), RootAt(Clip, T1)); }

		SunsetMoves::FFrame FrameAt(int Clip, double Time) const
		{
			const SunsetMoves::FMove& M = *Clips[size_t(Clip)].Move;
			return M.bLoop ? SunsetMoves::SampleRound(M, Time / M.Length()) : SunsetMoves::Sample(M, Time);
		}
		// how fast the body goes there (leg lengths a second)
		double SpeedAt(int Clip, double Time) const { const FPlace D = Between(Clip, Time - 0.033, Time + 0.033); return std::hypot(D.X, D.Y) / 0.066; }

		// How fast they go in the recordings whose names begin so, where they go evenly (leg lengths a second; 0: there are none).
		double PaceOf(const std::string& Begins) const
		{
			std::vector<double> All;
			for (size_t K = 0; K < Clips.size(); ++K)
			{
				if (Clips[K].Move->Name.compare(0, Begins.size(), Begins) != 0) continue;
				for (double T = 0.0; T < Clips[K].Move->Length(); T += 0.1) if (const double S = SpeedAt(int(K), T); S > 0.8) All.push_back(S);
			}
			if (All.empty()) return 0.0;
			std::sort(All.begin(), All.end());
			return All[All.size() * 3 / 5];
		}

		int Named(const std::string& Name) const
		{
			for (size_t I = 0; I < Clips.size(); ++I) if (Clips[I].Move->Name == Name) return int(I);
			return -1;
		}

		// How far two moments are apart (one of them What is wanted, NumMarks numbers as Marks has them); no further than it takes to be more than Most.
		double Apart(const float* What, int Moment, double Most = 1e30) const
		{
			const float* M = &Marks[size_t(Moment) * NumMarks];
			float Sum = 0.f;
			for (int J = 0; J < 12; ++J) { const float D = What[J] - M[J]; Sum += D * D; }
			if (double(Sum) > Most) return double(Sum);
			for (int J = 12; J < NumMarks; ++J) { const float D = What[J] - M[J]; Sum += D * D; }
			return double(Sum);
		}

		// The moment nearest to what is wanted, but for those of one recording within a quarter of a second of a time; Cost: how near.
		int Nearest(const float* What, int NotClip, double NotTime, double& Cost) const
		{
			int Best = -1;
			Cost = 1e30;
			for (size_t K = 0; K < Clips.size(); ++K)
			{
				const FClip& C = Clips[K];
				if (C.bAsked) continue;
				const int Last = C.Move->bLoop ? C.Num : std::max(1, C.Num - int(C.Move->Fps * 0.27));          // (not into its very end: it would be over at once)
				const int Not = int(K) == NotClip ? int(std::lround(NotTime * C.Move->Fps)) : -1000, Near = int(C.Move->Fps * 0.25);
				for (int I = 0; I < Last; ++I)
				{
					if (std::abs(I - Not) <= Near) continue;
					// (what is over soon is worth less: it would only have to be left again)
					const double Over = C.Dear + (C.Move->bLoop ? 0.0 : 0.35 * std::fmax(0.0, 1.0 - double(C.Num - I) / (1.4 * C.Move->Fps)));
					const double D = Apart(What, C.First + I, Cost - Over) + Over;
					if (D < Cost) { Cost = D; Best = C.First + I; }
				}
			}
			return Best;
		}

	private:
		static FPlace Track(const SunsetMoves::FMove& M, double Time)
		{
			const double At = Clamp(Time * M.Fps, 0.0, double(M.Frames.size() - 1));
			const size_t K = std::min(size_t(At), M.Frames.size() - 2);
			const double A = At - double(K);
			const double* P = &M.Root[K * 3];
			return FPlace(P[0] + (P[3] - P[0]) * A, P[1] + (P[4] - P[1]) * A, P[2] + (P[5] - P[2]) * A);
		}

		// how high the ball of each foot is over the ground at a time
		void Heights(const FClip& C, double Time, double* Out) const
		{
			const SunsetMoves::FMove& M = *C.Move;
			const SunsetMoves::FFrame F = M.bLoop ? SunsetMoves::SampleRound(M, Time / M.Length()) : SunsetMoves::Sample(M, Time);
			const double L = BallOf(F, 0).Z, R = BallOf(F, 1).Z, Low = std::fmin(std::fmin(L, R), std::fmin(HeelOf(F, 0), HeelOf(F, 1)));
			Out[0] = L - Low + F.Lift;
			Out[1] = R - Low + F.Lift;
		}

		// which feet are on the ground at each moment of a recording: low, and hardly moving
		void Steps(const FClip& C)
		{
			const int Clip = int(Clips.size()) - 1;
			std::vector<char> On[2];
			for (int K = 0; K < 2; ++K) On[K].assign(size_t(C.Num), 0);
			for (int I = 0; I < C.Num; ++I)
			{
				const double T = double(I) / C.Move->Fps, Half = 0.5 / C.Move->Fps;
				double Up[2];
				Heights(C, T, Up);
				const FPlace A = RootAt(Clip, T - Half), B = RootAt(Clip, T + Half);
				const SunsetMoves::FFrame FA = FrameAt(Clip, C.Move->bLoop ? T - Half : std::fmax(0.0, T - Half)), FB = FrameAt(Clip, T + Half);
				for (int K = 0; K < 2; ++K)
				{
					const SunsetMoves::FVec PA = BallOf(FA, K), PB = BallOf(FB, K);
					const FPlace WA = Then(A, FPlace(PA.X, PA.Y, 0.0)), WB = Then(B, FPlace(PB.X, PB.Y, 0.0));
					const double Speed = std::hypot(WB.X - WA.X, WB.Y - WA.Y) * C.Move->Fps;
					On[K][size_t(I)] = Up[K] < 0.05 && Speed < 0.9 ? 1 : 0;
				}
			}
			for (int K = 0; K < 2; ++K)
			{
				// (not for a frame or two only, nor lost for a frame or two)
				for (int Pass = 0; Pass < 2; ++Pass)
				{
					const char Of = Pass == 0 ? 0 : 1;
					for (int I = 0; I < C.Num; )
					{
						int J = I;
						while (J < C.Num && On[K][size_t(J)] == On[K][size_t(I)]) ++J;
						if (On[K][size_t(I)] == Of && J - I <= 2 && I > 0 && J < C.Num) for (int Q = I; Q < J; ++Q) On[K][size_t(Q)] = Of ? 0 : 1;
						I = J;
					}
				}
			}
			for (int I = 0; I < C.Num; ++I) Down.push_back((unsigned char)((On[0][size_t(I)] ? 1 : 0) | (On[1][size_t(I)] ? 2 : 0)));
		}

		void MarksOf(int Moment, double* Out) const
		{
			const int Clip = ClipOf[size_t(Moment)];
			const FClip& C = Clips[size_t(Clip)];
			const double T = TimeOf(Moment), Step = 1.0 / C.Move->Fps;
			const FPlace Here = RootAt(Clip, T);
			for (int K = 0; K < Ahead; ++K)
			{
				const FPlace There = From(Here, RootAt(Clip, T + LookAt(K)));
				Out[K * 2] = There.X;
				Out[K * 2 + 1] = There.Y;
				Out[6 + K * 2] = std::cos(There.Yaw);
				Out[7 + K * 2] = std::sin(There.Yaw);
			}
			const double T0 = C.Move->bLoop ? T : std::fmin(T, C.Move->Length() - Step);
			const FPlace On = Between(Clip, T0, T0 + Step);
			const SunsetMoves::FFrame F = FrameAt(Clip, T), F0 = FrameAt(Clip, T0), F1 = FrameAt(Clip, T0 + Step);
			double Up[2], Up0[2], Up1[2];
			Heights(C, T, Up);
			Heights(C, T0, Up0);
			Heights(C, T0 + Step, Up1);
			for (int K = 0; K < 2; ++K)
			{
				const SunsetMoves::FVec P = BallOf(F, K), P0 = BallOf(F0, K), P1 = BallOf(F1, K);
				const FPlace Next = Then(On, FPlace(P1.X, P1.Y, 0.0));
				Out[12 + K * 3] = P.X;
				Out[13 + K * 3] = P.Y;
				Out[14 + K * 3] = Up[K];
				Out[18 + K * 3] = (Next.X - P0.X) / Step;
				Out[19 + K * 3] = (Next.Y - P0.Y) / Step;
				Out[20 + K * 3] = (Up1[K] - Up0[K]) / Step;
			}
			Out[24] = On.X / Step;
			Out[25] = On.Y / Step;
		}
	};

	// ------------------------------------------------------------------------------------------------------------------------ what is wanted

	// How the game moves someone (Unreal's own walking: UCharacterMovementComponent::CalcVelocity, the same sums).
	struct FDrive
	{
		double Most = 200.0;                      // cm a second
		double Speeds = 800.0, Brakes = 2000.0, Eases = 800.0;          // cm a second, a second: getting faster, stopping, slowing down to a slower pace
		double Grip = 5.0, BrakeGrip = 0.0;          // how fast a change of way takes, and how much stopping is helped by going fast (1/s)
		double Follows = 9.0, Turns = 6.5;          // how fast the body turns to the way it goes (1/s), and the fastest (radians a second)
		bool bFixed = false;                      // turned one way (Fixed), whichever way it goes
	};
	// ... for somebody whose own walk, run and sprint go this fast (cm a second): what the recordings were made with. Going now at Speed, wanting Most.
	inline FDrive DriveAt(double Speed, double Most, double Run, double Sprint)
	{
		FDrive D;
		D.Most = Most;
		D.Grip = 5.0 - 2.0 * Clamp(Speed / Run, 0.0, 1.0);
		D.Speeds = Most > (Run + Sprint) * 0.5 ? 800.0 - 500.0 * Clamp((Speed - 0.6 * Run) / (Sprint - 0.6 * Run), 0.0, 1.0) : 800.0;
		return D;
	}

	// Where someone will be in 0.2, 0.4 and 0.7 seconds (cm, from where they are now, along the world's axes) and how they will be turned (the world's):
	// going at VelX, VelY, pushed PushX, PushY (up to 1 long); the body turned Yaw now, and to Fixed once it stands (or all the time: bFixed).
	inline void Foresee(double VelX, double VelY, double PushX, double PushY, double Yaw, double Fixed, const FDrive& D, FPlace* Out)
	{
		const double Dt = 1.0 / 40.0;
		double X = 0.0, Y = 0.0;
		const double Push = std::fmin(1.0, std::hypot(PushX, PushY));
		const double WayX = Push > 1e-3 ? PushX / std::hypot(PushX, PushY) : 0.0, WayY = Push > 1e-3 ? PushY / std::hypot(PushX, PushY) : 0.0;
		int Next = 0;
		for (int I = 1; Next < Ahead && I < 100; ++I)
		{
			double Speed = std::hypot(VelX, VelY);
			const double Most = D.Most * Push;
			if (Push <= 1e-3 || Speed > Most * 1.01)
			{
				// braking
				if (Speed > 1e-6)
				{
					const double Less = (Speed * D.BrakeGrip + (Push > 1e-3 ? D.Eases : D.Brakes)) * Dt;
					const double Now = std::fmax(Speed - Less < 10.0 && Push <= 1e-3 ? 0.0 : Speed - Less, Push > 1e-3 ? std::fmin(Speed, Most) : 0.0);
					VelX *= Now / Speed;
					VelY *= Now / Speed;
				}
			}
			else
			{
				const double Share = std::fmin(1.0, Dt * D.Grip);
				VelX -= (VelX - WayX * Speed) * Share;
				VelY -= (VelY - WayY * Speed) * Share;
			}
			if (Push > 1e-3)
			{
				const double Before = std::hypot(VelX, VelY), Top = std::fmax(Before > Most * 1.01 ? Before : Most, 1e-6);
				VelX += WayX * D.Speeds * Push * Dt;
				VelY += WayY * D.Speeds * Push * Dt;
				Speed = std::hypot(VelX, VelY);
				if (Speed > Top) { VelX *= Top / Speed; VelY *= Top / Speed; }
			}
			X += VelX * Dt;
			Y += VelY * Dt;
			Speed = std::hypot(VelX, VelY);
			const double To = !D.bFixed && Speed > 20.0 ? std::atan2(VelY, VelX) : Fixed;
			if (D.bFixed || Speed > 20.0 || Push <= 1e-3) Yaw += Clamp(Within(To - Yaw) * (1.0 - std::exp(-D.Follows * Dt)), -D.Turns * Dt, D.Turns * Dt);
			while (Next < Ahead && double(I) * Dt >= LookAt(Next) - 1e-9) Out[Next++] = FPlace(X, Y, Yaw);
		}
	}

	// ------------------------------------------------------------------------------------------------------------------------ from one piece to another

	// The way a body was before a change, as far as it still differs from the way it should be now: it dies away, going on first as it went.
	class FDrift
	{
	public:
		enum { Size = SunsetMoves::NumParts * 6 + 6 + SunsetMoves::NumFingerBones * 6 + 3 };

		void Clear() { bAny = false; }
		// From is how it was shown last and Before how it was a moment (Dt) earlier; To how it should be now, and After a moment later.
		void Over(const SunsetMoves::FFrame& From, const SunsetMoves::FFrame& Before, const SunsetMoves::FFrame& To, const SunsetMoves::FFrame& After, double Dt)
		{
			double A[Size], B[Size], C[Size], D[Size];
			Lay(From, A);
			Lay(Before, B);
			Lay(To, C);
			Lay(After, D);
			const double Most[2] = { 6.0, 14.0 };          // (a jerk is not carried on for ever)
			for (int I = 0; I < Size; ++I)
			{
				Off[I] = A[I] - C[I];
				Goes[I] = Clamp(((A[I] - B[I]) - (D[I] - C[I])) / Dt, -Most[I < SunsetMoves::NumParts * 6], Most[I < SunsetMoves::NumParts * 6]);
			}
			bAny = true;
		}
		void Fade(double Dt, double Half)
		{
			if (!bAny) return;
			const double Y = 2.0 * 0.69314718056 / std::fmax(1e-3, Half), E = std::exp(-Y * Dt);
			double Most = 0.0;
			for (int I = 0; I < Size; ++I)
			{
				const double J = Goes[I] + Off[I] * Y;
				Off[I] = E * (Off[I] + J * Dt);
				Goes[I] = E * (Goes[I] - J * Y * Dt);
				Most = std::fmax(Most, std::fabs(Off[I]) + 0.05 * std::fabs(Goes[I]));
			}
			if (Most < 1e-4) bAny = false;
		}
		SunsetMoves::FFrame On(const SunsetMoves::FFrame& F) const
		{
			if (!bAny) return F;
			using namespace SunsetMoves;
			SunsetMoves::FFrame O = F;
			const double* V = Off;
			for (int P = 0; P < NumParts; ++P, V += 6)
			{
				O.First[P] = Unit(F.First[P] + Make(V[0], V[1], V[2]), F.First[P]);
				if (Dot(F.Second[P], F.Second[P]) > 0.01) O.Second[P] = Unit(F.Second[P] + Make(V[3], V[4], V[5]), F.Second[P]);
			}
			for (int K = 0; K < 2; ++K, V += 3) O.Collar[K] = F.Collar[K] + Make(V[0], V[1], V[2]);
			for (int K = 0; K < 2; ++K)
				for (int J = 0; J < NumFingerBones; ++J, V += 3) if (F.Fingers[K].bAny) O.Fingers[K].Way[J] = Unit(F.Fingers[K].Way[J] + Make(V[0], V[1], V[2]), F.Fingers[K].Way[J]);
			O.Lift = std::fmax(0.0, F.Lift + V[0]);
			O.HipsX = F.HipsX + V[1];
			O.HipsY = F.HipsY + V[2];
			return O;
		}

	private:
		bool bAny = false;
		double Off[Size] = {}, Goes[Size] = {};

		static void Lay(const SunsetMoves::FFrame& F, double* V)
		{
			using namespace SunsetMoves;
			const auto Put = [&V](const FVec& A) { *V++ = A.X; *V++ = A.Y; *V++ = A.Z; };
			for (int P = 0; P < NumParts; ++P) { Put(F.First[P]); Put(F.Second[P]); }
			for (int K = 0; K < 2; ++K) Put(F.bCollar ? F.Collar[K] : FVec());
			for (int K = 0; K < 2; ++K) for (int J = 0; J < NumFingerBones; ++J) Put(F.Fingers[K].bAny ? F.Fingers[K].Way[J] : Make(1, 0, 0));
			*V++ = F.Lift;
			*V++ = F.HipsX;
			*V++ = F.HipsY;
		}
	};

	// ------------------------------------------------------------------------------------------------------------------------ somebody moving

	struct FNow
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0;          // where the game has them (cm, radians; the world's)
		double VelX = 0.0, VelY = 0.0;               // cm a second
		FPlace Will[Ahead];                          // where they will be (Foresee)
		double Leg = 85.0;                           // how long their legs are, cm
		unsigned Dice = 0;
		// (to begin from, after a fall, a jump, a blow) where the balls of their feet are now: ahead and right of where the game has them, and up from
		// where they are when they stand on them (leg lengths); and how fast they go, with all of the body
		bool bFeet = false;
		SunsetMoves::FVec Foot[2], FootGoes[2];
	};

	class FGait
	{
	public:
		// how it stands now, from where the game has it: forward, right (leg lengths) and turned; Shown is turned and set like that already
		SunsetMoves::FFrame Shown;
		bool bOn = false;
		bool Down[2] = { true, true };
		double Stride = 1.0;                      // how much longer the steps are than the recorded ones...
		double WayX = 1.0, WayY = 0.0;            // ... this way (forward, right, from the game's own turn)
		// for the tests and the log
		int Clip = -1, Changed = 0, Begun = 0;          // (Begun goes up when it starts anew: the feet are to be put down anew, too)
		double Time = 0.0, Rate = 1.0, SlipX = 0.0, SlipY = 0.0, BodyYaw = 0.0, Stood = 0.0;

		const FWay* Way() const { return Of; }

		// Moves like this person from now on.
		void Use(const FWay* InWay)
		{
			if (Of == InWay) return;
			Of = InWay;
			bOn = false;
			Drift.Clear();
		}
		void Stop() { bOn = false; }

		// Plays one of the recordings that are only played when asked for (while standing).
		void Ask(int InClip) { Wanted = InClip; }

		void Tick(const FNow& N, double Dt)
		{
			if (!Of || Of->Num() == 0 || Dt <= 0.0) return;
			if (!bOn || std::hypot(N.X - LastX, N.Y - LastY) > 60.0 + 3.0 * Dt * std::hypot(N.VelX, N.VelY))
			{
				// at once, as if they had been going like this (with their feet where they are, if that is known)
				BodyYaw = N.Yaw;
				SlipX = SlipY = 0.0;
				float What[NumMarks];
				Drift.Clear();
				Clip = -1;
				Ask(-1);
				Wish(N, What);
				for (int J = 12; J < NumMarks; ++J) What[J] = 0.f;
				What[24] = What[2] * float(1.0 / LookAt(1)) * float(Of->Per[4] / Of->Per[0]);
				if (N.bFeet)
				{
					const double C = std::cos(N.Yaw), S = std::sin(N.Yaw);
					What[24] = float((N.VelX * C + N.VelY * S) / N.Leg * Of->Per[4]);
					What[25] = float((N.VelY * C - N.VelX * S) / N.Leg * Of->Per[4]);
					for (int K = 0; K < 2; ++K)
					{
						const double At[3] = { N.Foot[K].X, N.Foot[K].Y, N.Foot[K].Z }, Goes[3] = { N.FootGoes[K].X, N.FootGoes[K].Y, N.FootGoes[K].Z };
						for (int J = 0; J < 3; ++J)
						{
							What[12 + K * 3 + J] = float(Clamp(At[J], -1.2, 1.2) * Of->Per[2]);
							What[18 + K * 3 + J] = float(Clamp(Goes[J], -12.0, 12.0) * Of->Per[3]);
						}
					}
				}
				double Cost = 0.0;
				const int Best = Of->Nearest(What, -1, 0.0, Cost);
				if (Best < 0) return;
				Clip = Of->ClipOf[size_t(Best)];
				Time = Of->TimeOf(Best);
				if (!N.bFeet && std::hypot(N.Will[2].X, N.Will[2].Y) < 2.0)
				{
					// (standing: any of the ways they stand, from anywhere in it; two who stand there do not do it together)
					std::vector<int> Stands;
					for (size_t K = 0; K < Of->Clips.size(); ++K) if (Of->Loops(int(K)) && Of->SpeedAt(int(K), 0.5) < 0.1) Stands.push_back(int(K));
					if (!Stands.empty())
					{
						Clip = Stands[N.Dice % Stands.size()];
						Time = double((N.Dice >> 8) % 1000u) * 0.001 * Of->LengthOf(Clip);
					}
				}
				++Begun;
				Rate = 1.0;
				Since = 0.0;
				Waits = 0.0;
				Stood = 0.0;
				bOn = true;
				std::copy(What, What + 12, Last);
			}
			else
			{
				const double MoveX = N.X - LastX, MoveY = N.Y - LastY, Real = std::hypot(N.VelX, N.VelY) / N.Leg;
				Pace += (Real - Pace) * Gone(Dt, 0.06);

				// as fast as it goes, within what still looks like the same person; the rest in longer or shorter steps
				// (not while it sets off, brakes or turns: that has its own time)
				PaceWas += (Real - PaceWas) * Gone(Dt, 0.2);
				const double Own = Of->SpeedAt(Clip, Time);
				const bool bGoing = Own > 0.7 && Pace > 0.4;
				const bool bEven = bGoing && std::fabs(Pace - PaceWas) < 0.35 && std::fabs(Of->SpeedAt(Clip, Time + 0.12) - Of->SpeedAt(Clip, Time - 0.12)) < 0.8;
				const double Times = bEven ? Clamp(Pace / Own, 0.86, 1.16) : 1.0;
				Rate += (Times - Rate) * Gone(Dt, 0.1);
				Stride += ((bEven ? Clamp(Pace / (Own * Rate), 0.55, 1.3) : 1.0) - Stride) * Gone(Dt, 0.1);

				// the recording goes on, and takes the body along
				const FPlace On = Of->Between(Clip, Time, Time + Dt * Rate);
				const double C = std::cos(BodyYaw), S = std::sin(BodyYaw), Far = N.Leg * Stride;
				SlipX += (On.X * C - On.Y * S) * Far - MoveX;
				SlipY += (On.X * S + On.Y * C) * Far - MoveY;
				BodyYaw += On.Yaw;
				Time += Dt * Rate;
				if (Of->Loops(Clip)) { const double Long = Of->LengthOf(Clip); while (Time >= Long) Time -= Long; }

				// kept to where the game has it: put right by as much as it would be wrong a little later if it just went on
				const double Soon = 0.4;
				const FPlace More = Of->Between(Clip, Time, Time + Soon * Rate);
				const double C1 = std::cos(BodyYaw), S1 = std::sin(BodyYaw);
				const double OffX = SlipX + (More.X * C1 - More.Y * S1) * Far - N.Will[1].X, OffY = SlipY + (More.X * S1 + More.Y * C1) * Far - N.Will[1].Y;
				const double Back = Gone(Dt, bGoing ? 0.22 : 0.3);
				SlipX -= Clamp(OffX, -0.5 * N.Leg, 0.5 * N.Leg) * Back;
				SlipY -= Clamp(OffY, -0.5 * N.Leg, 0.5 * N.Leg) * Back;
				const double Slip = std::hypot(SlipX, SlipY), Most = 0.2 * N.Leg;
				if (Slip > Most) { SlipX *= Most / Slip; SlipY *= Most / Slip; }
				const double Later = Of->Between(Clip, Time, Time + LookAt(2) * Rate).Yaw;
				BodyYaw += Within(N.Will[2].Yaw - BodyYaw - Later) * Gone(Dt, bGoing ? 0.16 : 0.45);
				BodyYaw = N.Yaw + Within(BodyYaw - N.Yaw);

				Drift.Fade(Dt, 0.095);
				Since += Dt;
				// (how long it has been going, or standing, other than it should: the longer, the sooner anything else will do)
				{
					const double WantX = N.Will[2].X, WantY = N.Will[2].Y, C2 = std::cos(BodyYaw), S2 = std::sin(BodyYaw);
					const FPlace Goes = Of->Between(Clip, Time, Time + LookAt(2) * Rate);
					const double Wrong = std::hypot(WantX - (Goes.X * C2 - Goes.Y * S2) * Far, WantY - (Goes.X * S2 + Goes.Y * C2) * Far) / N.Leg;
					Waits = Wrong > 0.3 + 0.25 * Pace ? Waits + Dt : std::fmax(0.0, Waits - 3.0 * Dt);
				}
				Stood = Pace < 0.05 && std::hypot(N.Will[2].X, N.Will[2].Y) < 2.0 ? Stood + Dt : 0.0;
				Choose(N);
			}
			LastX = N.X;
			LastY = N.Y;

			const int Here = Of->MomentAt(Clip, Time);
			for (int K = 0; K < 2; ++K) Down[K] = (Of->Down[size_t(Here)] & (K ? 2 : 1)) != 0;
			Shown = Set(Drift.On(Of->FrameAt(Clip, Time)), N);
			const double Speed = std::hypot(N.VelX, N.VelY);
			if (Speed > 5.0)
			{
				const double C = std::cos(N.Yaw), S = std::sin(N.Yaw);
				WayX = (N.VelX * C + N.VelY * S) / Speed;
				WayY = (N.VelY * C - N.VelX * S) / Speed;
			}
		}

	private:
		const FWay* Of = nullptr;
		FDrift Drift;
		double LastX = 0.0, LastY = 0.0, Since = 0.0, Pace = 0.0, PaceWas = 0.0, Waits = 0.0;
		float Last[12] = {};
		int Wanted = -1;

		// what is wanted of the next moments, as the body sees it (the first twelve marks)
		void Wish(const FNow& N, float* Out) const
		{
			const double C = std::cos(BodyYaw), S = std::sin(BodyYaw);
			for (int K = 0; K < Ahead; ++K)
			{
				const double Part = Gone(LookAt(K), 0.25), X = N.Will[K].X - SlipX * Part, Y = N.Will[K].Y - SlipY * Part, Turn = N.Will[K].Yaw - BodyYaw;
				Out[K * 2] = float((X * C + Y * S) / N.Leg * Of->Per[0]);
				Out[K * 2 + 1] = float((Y * C - X * S) / N.Leg * Of->Per[0]);
				Out[6 + K * 2] = float(std::cos(Turn) * Of->Per[1]);
				Out[7 + K * 2] = float(std::sin(Turn) * Of->Per[1]);
			}
		}

		void Choose(const FNow& N)
		{
			const bool bLoop = Of->Loops(Clip), bAsked = Of->Clips[size_t(Clip)].bAsked;
			const double Long = Of->LengthOf(Clip);
			const bool bOver = !bLoop && Time >= Long - 0.034;
			float What[NumMarks];
			Wish(N, What);
			double News = 0.0;
			for (int J = 0; J < 12; ++J) News += double((What[J] - Last[J]) * (What[J] - Last[J]));
			if (Wanted >= 0)
			{
				if (Stood > 0.3 && !bAsked) { To(Wanted, Of->Loops(Wanted) ? double(N.Dice % 1000u) * 0.001 * Of->LengthOf(Wanted) : 0.0); Since = 0.0; }
				if (Stood <= 0.0 || bAsked) Wanted = -1;
				std::copy(What, What + 12, Last);
				return;
			}
			if (!bOver && Since < (News > 0.35 ? 0.03 : 0.12)) return;
			Since = 0.0;
			std::copy(What, What + 12, Last);
			const int Here = Of->MomentAt(Clip, Time);
			std::copy(&Of->Marks[size_t(Here) * NumMarks + 12], &Of->Marks[size_t(Here) * NumMarks] + NumMarks, What + 12);
			double Going = 1e30, Cost = 0.0;
			if (!bOver) Going = Of->Apart(What, Here) + Of->Clips[size_t(Clip)].Dear + 6.0 * std::fmax(0.0, Waits - 0.1);
			if (bAsked && !bOver && Going < 1.2) return;          // (it is watched to its end, unless they are off)
			const int Best = Of->Nearest(What, Clip, bLoop && bOver ? -1.0 : Time, Cost);
			if (Best < 0) return;
			if (Cost + 0.12 < Going * 0.8) To(Of->ClipOf[size_t(Best)], Of->TimeOf(Best));
		}

		void To(int NewClip, double NewTime)
		{
			const double Dt = 1.0 / 60.0;
			const SunsetMoves::FFrame Now = Drift.On(Of->FrameAt(Clip, Time));
			FDrift Was = Drift;          // (how it was a moment ago: what was still dying away then, too)
			Was.Fade(-Dt, 0.095);
			const SunsetMoves::FFrame Before = Was.On(Of->FrameAt(Clip, Of->Loops(Clip) ? Time - Dt : std::fmax(0.0, Time - Dt)));
			Drift.Over(Now, Before, Of->FrameAt(NewClip, NewTime), Of->FrameAt(NewClip, NewTime + Dt), Dt);
			Clip = NewClip;
			Time = NewTime;
			++Changed;
		}

		// turned and set as the body is, from where the game has it
		SunsetMoves::FFrame Set(SunsetMoves::FFrame F, const FNow& N) const
		{
			using namespace SunsetMoves;
			const double Turned = BodyYaw - N.Yaw, C = std::cos(Turned), S = std::sin(Turned);
			const auto Round = [C, S](const FVec& V) { return Make(V.X * C - V.Y * S, V.X * S + V.Y * C, V.Z); };
			for (int P = 0; P < NumParts; ++P) { F.First[P] = Round(F.First[P]); F.Second[P] = Round(F.Second[P]); }
			const double HX = F.HipsX * C - F.HipsY * S, HY = F.HipsX * S + F.HipsY * C, CW = std::cos(N.Yaw), SW = std::sin(N.Yaw);
			F.HipsX = HX + (SlipX * CW + SlipY * SW) / N.Leg;
			F.HipsY = HY + (SlipY * CW - SlipX * SW) / N.Leg;
			return F;
		}
	};

	// ------------------------------------------------------------------------------------------------------------------------ the feet

	// Turns a leg so that its ankle is at At (the character's space), the knee bent the way it was, the foot turned as it was.
	inline void Reach(const SunsetMoves::FRig& Rig, SunsetMoves::FPose& Pose, int K, const SunsetMoves::FVec& At)
	{
		using namespace SunsetMoves;
		const int Thigh = Rig.Bone[K ? ThighR : ThighL], Calf = Rig.Bone[K ? CalfR : CalfL], Foot = Rig.Bone[K ? FootR : FootL];
		const FVec Hip = Pose.At(Thigh), Knee = Pose.At(Calf), Ankle = Pose.At(Foot);
		if (Length(At - Ankle) < 0.05) return;
		const double L1 = Length(Knee - Hip), L2 = Length(Ankle - Knee);
		const FVec Line = Unit(At - Hip, Rig.Up * -1.0);
		const double Far = Clamp(Length(At - Hip), std::fabs(L1 - L2) + 1.0, (L1 + L2) * 0.9995);
		FVec Bend = Flat(Knee - Hip, Unit(Ankle - Hip, Line));
		Bend = Unit(Flat(Length(Bend) > 0.3 ? Bend : Turn(PartNow(Rig, Pose, K ? ThighR : ThighL), Make(0, -1, 0)), Line), Rig.Fwd);
		const double Along = (L1 * L1 - L2 * L2 + Far * Far) / (2.0 * Far), Out = std::sqrt(std::fmax(0.0, L1 * L1 - Along * Along));
		const FVec NewKnee = Hip + Line * Along + Bend * Out, NewAnkle = Hip + Line * Far;
		const FRot Was = Pose.Space[size_t(Foot)].R;
		Pose.TurnBone(Rig, Thigh, SunsetMoves::Between(Unit(Knee - Hip), Unit(NewKnee - Hip)));
		Pose.TurnBone(Rig, Calf, SunsetMoves::Between(Unit(Pose.At(Foot) - Pose.At(Calf)), Unit(NewAnkle - Pose.At(Calf))));
		Pose.TurnBone(Rig, Foot, Was * Inverse(Pose.Space[size_t(Foot)].R));
	}

	// Keeps a foot that is on the ground where it came down, and on the ground it stands on.
	class FFeet
	{
	public:
		double Off[2] = { 0.0, 0.0 };          // (for the tests: how far each is put from where the recording has it, cm)
		bool Held[2] = { false, false };

		void Clear()
		{
			for (int K = 0; K < 2; ++K) { Held[K] = bLost[K] = false; OffX[K] = OffY[K] = Up[K] = Lifts[K] = Off[K] = 0.0; }
			Hips = Sunk = 0.0;
			bNew = true;
		}

		// At: where the game has the person (cm in the world, as big as the character's own space), Down: which feet are on the ground, Ground: how high the ground
		// under each foot is over the one the person stands on (cm), Weight: how much of it all.
		// Slope: which way the ground under each foot points (the character's space; none: straight up).
		void Plant(const SunsetMoves::FRig& Rig, SunsetMoves::FPose& Pose, const FPlace& At, const bool* Down, double Stride, double WayX, double WayY,
			const double* Ground, double Dt, double Weight = 1.0, const SunsetMoves::FVec* Slope = nullptr)
		{
			using namespace SunsetMoves;
			const double Leg = Rig.LegLength, C = std::cos(At.Yaw), S = std::sin(At.Yaw);
			FVec Want[2];
			double Lowest = 0.0;
			for (int K = 0; K < 2; ++K)
			{
				const int Foot = Rig.Bone[K ? FootR : FootL], Ball = Rig.BallBone[K] >= 0 ? Rig.BallBone[K] : Foot;
				const FVec P = Pose.At(Ball);
				double F = Dot(P, Rig.Fwd), R = Dot(P, Rig.Right);
				// longer or shorter steps, along the way they go, from under the hips
				const FVec H = Pose.At(Rig.Bone[Pelvis]);
				const double Before = (F - Dot(H, Rig.Fwd)) * WayX + (R - Dot(H, Rig.Right)) * WayY, More = Before * (Stride - 1.0);
				F += WayX * More;
				R += WayY * More;
				const double X = At.X + F * C - R * S, Y = At.Y + F * S + R * C;
				if (bNew) { HoldX[K] = X; HoldY[K] = Y; }
				if (Down[K] && !bLost[K])
				{
					if (!Held[K]) { Held[K] = true; HoldX[K] = X + OffX[K]; HoldY[K] = Y + OffY[K]; }
					OffX[K] = HoldX[K] - X;
					OffY[K] = HoldY[K] - Y;
					// (too far: it has to come along after all)
					if (std::hypot(OffX[K], OffY[K]) > 0.32 * Leg) { Held[K] = false; bLost[K] = true; }
				}
				else
				{
					Held[K] = false;
					if (!Down[K] || std::hypot(OffX[K], OffY[K]) < 0.03 * Leg) bLost[K] = false;
					const double Less = 1.0 - Gone(Dt, 0.07);
					OffX[K] *= Less;
					OffY[K] *= Less;
				}
				Off[K] = std::hypot(OffX[K], OffY[K]);
				Up[K] += (Clamp(Ground ? Ground[K] : 0.0, -0.45 * Leg, 0.45 * Leg) - Up[K]) * Gone(Dt, 0.05);
				Lowest = std::fmin(Lowest, Up[K]);
				const double DX = OffX[K] * C + OffY[K] * S + WayX * More, DY = OffY[K] * C - OffX[K] * S + WayY * More;
				// (one that has to come along after all is lifted for it, as in a little step)
				Lifts[K] += ((bLost[K] ? 0.35 * Off[K] : 0.0) - Lifts[K]) * Gone(Dt, 0.03);
				Want[K] = Pose.At(Foot) + (Rig.Fwd * DX + Rig.Right * DY + Rig.Up * (Up[K] + Lifts[K])) * Weight;
			}
			bNew = false;
			// the hips go down as far as the lower foot has to, and as far as a leg is too short
			Hips += (Lowest - Hips) * Gone(Dt, 0.07);
			double Short = 0.0;
			for (int K = 0; K < 2; ++K)
			{
				const FVec Hip = Pose.At(Rig.Bone[K ? ThighR : ThighL]) + Rig.Up * (Hips * Weight);
				const double Over = SunsetMoves::Length(Want[K] - Hip) - Leg * 0.997;
				if (Over > 0.0 && Held[K]) Short = std::fmax(Short, std::fmin(Over * 1.1, 0.045 * Leg));
			}
			Sunk += (Short - Sunk) * Gone(Dt, 0.05);
			Pose.MoveBone(Rig, Rig.Bone[Pelvis], Rig.Up * (Hips * Weight - Sunk));
			for (int K = 0; K < 2; ++K)
			{
				Reach(Rig, Pose, K, Want[K]);
				if (!Slope) continue;
				Tilt[K] = Tilt[K] + (Slope[K] - Tilt[K]) * Gone(Dt, 0.06);
				const int Foot = Rig.Bone[K ? FootR : FootL], Ball = Rig.BallBone[K] >= 0 ? Rig.BallBone[K] : Foot;
				const double Over = Dot(Pose.At(Ball) - Rig.At(Ball), Rig.Up) - Up[K] + Hips;
				const double Share = Clamp(1.0 - Over / (0.12 * Leg), 0.0, 1.0) * Weight;
				if (Share > 0.01) Pose.TurnBone(Rig, Foot, Part(SunsetMoves::Between(Rig.Up, Unit(Tilt[K], Rig.Up)), Share));
			}
		}

	private:
		bool bLost[2] = { false, false }, bNew = true;
		double HoldX[2] = { 0.0, 0.0 }, HoldY[2] = { 0.0, 0.0 }, OffX[2] = { 0.0, 0.0 }, OffY[2] = { 0.0, 0.0 }, Up[2] = { 0.0, 0.0 }, Lifts[2] = { 0.0, 0.0 };
		double Hips = 0.0, Sunk = 0.0;
		SunsetMoves::FVec Tilt[2] = { SunsetMoves::Make(0, 0, 1), SunsetMoves::Make(0, 0, 1) };
	};
}
