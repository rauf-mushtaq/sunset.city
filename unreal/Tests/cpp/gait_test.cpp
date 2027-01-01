// How the game's people walk, run, turn and stop with recordings of their own (SunsetCityGait.h), tried out without the engine: each of them is let go
// along a street as the game does it, and the feet are watched.
//
//   gait_test --moves <folder> <file>...      everybody who has a walk of their own among those files
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityGait.h"
#include "made_up_body.h"

#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>

static int Failed = 0;
static void Check(const std::string& What, bool bOk, const std::string& Detail = std::string())
{
	std::printf("%s %s%s%s\n", bOk ? "  ok  " : "  FAIL", What.c_str(), Detail.empty() ? "" : ": ", Detail.c_str());
	if (!bOk) ++Failed;
}
static std::string Num(double V) { char B[40]; std::snprintf(B, sizeof(B), "%.2f", V); return B; }

using namespace SunsetGait;

// The game's own way of moving somebody (a character's movement in Unreal), one step of it.
struct FMover
{
	double X = 0.0, Y = 0.0, Yaw = 0.0, VX = 0.0, VY = 0.0;
	void Step(const FDrive& D, double PX, double PY, double Dt)
	{
		const double Push = std::hypot(PX, PY), Speed = std::hypot(VX, VY), Most = D.Most * Push;
		const bool bOver = Speed > Most * 1.01;
		if (Push < 1e-3 || bOver)
		{
			if (Speed > 1e-6)
			{
				double Now = Speed - (Speed * D.BrakeGrip + (Push < 1e-3 ? D.Brakes : D.Eases)) * Dt;
				Now = Push < 1e-3 ? (Now < 10.0 ? 0.0 : Now) : std::fmax(Now, Most);
				VX *= Now / Speed;
				VY *= Now / Speed;
			}
		}
		else
		{
			const double Share = std::fmin(1.0, Dt * D.Grip);
			VX -= (VX - PX / Push * Speed) * Share;
			VY -= (VY - PY / Push * Speed) * Share;
		}
		if (Push > 1e-3)
		{
			const double Was = std::hypot(VX, VY), Top = std::fmax(Was > Most * 1.01 ? Was : Most, 1.0);
			VX += PX * D.Speeds * Dt;
			VY += PY * D.Speeds * Dt;
			const double Now = std::hypot(VX, VY);
			if (Now > Top) { VX *= Top / Now; VY *= Top / Now; }
			Yaw += Clamp(Within(std::atan2(PY, PX) - Yaw), -9.4 * Dt, 9.4 * Dt);
		}
		X += VX * Dt;
		Y += VY * Dt;
	}
};

struct FGoes { double From, Speed, Yaw; };          // from this moment on: as fast as this (cm a second), that way (degrees)
struct FSeen
{
	double Slides = 0.0;          // how fast a foot that is on the ground slides, on average (cm a second)
	double Fastest = 0.0;         // the fastest a hand or a foot goes, seen from the hips
	double Lowest = 0.0;          // how far under the ground a foot gets
	double Own = 0.0;             // how much of the time it was one of their own recordings, while they went evenly
	double Behind = 0.0;          // how far the body shown gets from where the game has them
	int Changes = 0;
	bool bFinite = true;
	std::string Last;             // what they do at the end
};

static FSeen Go(const FRig& Rig, const std::vector<FXf>& Ref, const FWay& Way, const std::string& Own, double Run, const std::vector<FGoes>& Script)
{
	FSeen R;
	FGait G;
	G.Use(&Way);
	FFeet Feet;
	Feet.Clear();
	FMover M;
	FNow N;
	N.Leg = Rig.LegLength;
	unsigned Dice = 12345;
	FVec Was[2], Hips, Hand[2];
	bool bWasDown[2] = { false, false };
	double Down = 0.0, Even = 0.0, Mine = 0.0;
	const double Dt = 1.0 / 60.0;
	int Tick = 0;
	size_t At = 0;
	for (double T = 0.0; T < Script.back().From; T += Dt, ++Tick)
	{
		while (At + 1 < Script.size() && Script[At + 1].From <= T) ++At;
		const FGoes& K = Script[At];
		const double PX = K.Speed > 0.0 ? std::cos(K.Yaw / 57.29578) : 0.0, PY = K.Speed > 0.0 ? std::sin(K.Yaw / 57.29578) : 0.0;
		const FDrive D = DriveAt(std::hypot(M.VX, M.VY), K.Speed > 0.0 ? K.Speed : Run, Run, Run * 1.35);
		M.Step(D, PX, PY, Dt);
		N.X = M.X; N.Y = M.Y; N.Yaw = M.Yaw; N.VelX = M.VX; N.VelY = M.VY;
		N.Dice = Dice = Dice * 1103515245u + 12345u;
		Foresee(M.VX, M.VY, PX, PY, G.bOn ? G.BodyYaw : M.Yaw, M.Yaw, D, N.Will);
		const int Before = G.Changed;
		G.Tick(N, Dt);
		R.Changes += G.Changed != Before ? 1 : 0;
		if (G.Changed != Before && std::getenv("TELL")) std::printf("  %.2f %s@%.2f\n", T, Way.Clips[size_t(G.Clip)].Move->Name.c_str(), G.Time);
		FPose P;
		P.From(Rig, Ref);
		Apply(Rig, P, G.Shown, EMode::Full);
		Feet.Plant(Rig, P, FPlace(M.X, M.Y, M.Yaw), G.Down, G.Stride, G.WayX, G.WayY, nullptr, Dt);
		const double C = std::cos(M.Yaw), S = std::sin(M.Yaw);
		const auto World = [&](int Bone) { const FVec V = P.At(Bone); const double F = Dot(V, Rig.Fwd), A = Dot(V, Rig.Right); return Make(M.X + F * C - A * S, M.Y + F * S + A * C, Dot(V, Rig.Up)); };
		const FVec H = World(Rig.Bone[Pelvis]);
		for (int Q = 0; Q < 2; ++Q)
		{
			const FVec B = World(Rig.BallBone[Q]), A = World(Rig.Bone[Q ? HandR : HandL]);
			R.bFinite = R.bFinite && std::isfinite(B.X + B.Y + B.Z + A.X + A.Y + A.Z);
			R.Lowest = std::fmin(R.Lowest, B.Z - Dot(Rig.At(Rig.BallBone[Q]), Rig.Up));
			if (Tick > 0)
			{
				if (G.Down[Q] && bWasDown[Q]) { R.Slides += std::hypot(B.X - Was[Q].X, B.Y - Was[Q].Y); Down += Dt; }
				R.Fastest = std::fmax(R.Fastest, std::fmax(Length((B - H) - (Was[Q] - Hips)), Length((A - H) - (Hand[Q] - Hips))) / Dt);
			}
			Was[Q] = B;
			Hand[Q] = A;
			bWasDown[Q] = G.Down[Q];
		}
		Hips = H;
		R.Behind = std::fmax(R.Behind, std::hypot(G.SlipX, G.SlipY));
		const std::string& Name = Way.Clips[size_t(G.Clip)].Move->Name;
		// (a second and a half after anything changed)
		if (T > K.From + 1.5 && K.Speed > 0.0) { Even += 1.0; Mine += Name.compare(0, Own.size(), Own) == 0 ? 1.0 : 0.0; }
		R.Last = Name;
	}
	R.Slides = Down > 0.0 ? R.Slides / Down : 0.0;
	R.Own = Even > 0.0 ? Mine / Even : 1.0;
	return R;
}

// Where the game will have them, as they are told it: the way it then takes them.
static void TheWayAhead()
{
	std::printf("the way ahead\n");
	double Worst = 0.0, Turned = 0.0;
	for (int A = 0; A < 240; ++A)
	{
		FMover M;
		const double Speed = (A % 6) * 120.0, Goes = (A % 5) * 0.7, Push = (A % 4) ? 1.0 : 0.0, To = (A % 7) * 0.9 - 2.7, Most = 200.0 + (A % 3) * 170.0;
		M.VX = Speed * std::cos(Goes);
		M.VY = Speed * std::sin(Goes);
		M.Yaw = Goes;
		FDrive D = DriveAt(Speed, Most, 515.0, 720.0);
		FPlace Will[3];
		Foresee(M.VX, M.VY, Push * std::cos(To), Push * std::sin(To), M.Yaw, M.Yaw, D, Will);
		const double When[3] = { 0.2, 0.4, 0.7 };
		double T = 0.0;
		for (int K = 0; K < 3; ++K)
		{
			for (; T < When[K] - 1e-6; T += 1.0 / 240.0) M.Step(D, Push * std::cos(To), Push * std::sin(To), 1.0 / 240.0);
			Worst = std::fmax(Worst, std::hypot(M.X - Will[K].X, M.Y - Will[K].Y));
			Turned = std::fmax(Turned, std::fabs(Will[K].Yaw));
		}
	}
	Check("where they are told they will be is where the game takes them", Worst < 9.0 && std::isfinite(Turned), Num(Worst) + " cm off at the most");
}

int main(int Count, char** Args)
{
	TheWayAhead();

	std::string Folder = ".", Why;
	std::map<std::string, std::vector<std::unique_ptr<FMove>>> Who;
	std::unique_ptr<FMove> Stand;
	for (int I = 1; I < Count; ++I)
	{
		const std::string A = Args[I];
		if (A == "--moves" && I + 1 < Count) { Folder = Args[++I]; continue; }
		const size_t Cut = A.find('_');
		std::string Group = A.substr(0, Cut);
		const bool bWalk = Group.size() > 4 && Group.compare(Group.size() - 4, 4, "Walk") == 0, bRun = Group.size() > 3 && Group.compare(Group.size() - 3, 3, "Run") == 0;
		if (!bWalk && !bRun && A != "Idle_Stand.txt") continue;
		std::ifstream F(Folder + "/" + A);
		std::stringstream T;
		T << F.rdbuf();
		auto M = std::make_unique<FMove>();
		if (!ParseMove(T.str(), *M, Why)) { Check(A + " is read", false, Why); continue; }
		if (A == "Idle_Stand.txt")
		{
			M->Root.assign(M->Frames.size() * 3, 0.0);
			M->Stride = 0.0;
			Stand = std::move(M);
			continue;
		}
		if (M->Root.empty()) { Check(A + " says where the body is", false); continue; }
		Who[Group.substr(0, Group.size() - (bWalk ? 4 : 3))].push_back(std::move(M));
	}
	Check("there are people with a walk of their own, and a way to stand", Who.size() > 20 && Stand, Num(double(Who.size())));
	if (!Stand) return 1;

	const FBody B = MakeBody();
	FRig Rig;
	const std::vector<FXf> Ref = B.Ref(5);
	if (!Rig.Build(B.Names, B.Parents, Ref, Why)) { Check("the made-up skeleton is a body", false, Why); return 1; }

	std::printf("everybody's own walk and run\n");
	std::vector<double> Walks;
	for (const auto& [Name, Own] : Who)
	{
		std::vector<const FMove*> Moves = { Stand.get() };
		for (const auto& M : Own) Moves.push_back(M.get());
		FWay Way;
		if (!Way.Build(Moves, Name)) { Check(Name + ": there is something to go by", false); continue; }
		const double Walk = Way.PaceOf((Name + "Walk").c_str()) * Rig.LegLength, Run = Way.PaceOf((Name + "Run").c_str()) * Rig.LegLength;
		Walks.push_back(Walk);
		const FSeen S = Go(Rig, Ref, Way, Name, Run, { { 0.0, 0.0, 0.0 }, { 1.0, Walk, 0.0 }, { 7.0, Run, 0.0 }, { 12.0, 0.0, 0.0 }, { 15.0, 0.0, 0.0 } });
		Check(Name + ": walks and runs as they do, the feet where they came down, and stands at the end",
			S.bFinite && S.Slides < 30.0 && S.Fastest < 1400.0 && S.Lowest > -2.0 && S.Own > 0.97 && S.Behind < 25.0 && S.Last == Stand->Name && Walk > 50.0 && Walk < 180.0 && Run > 200.0 && Run < 480.0,
			"walks at " + Num(Walk) + ", runs at " + Num(Run) + ", a foot slides " + Num(S.Slides) + " cm a second, the fastest part " + Num(S.Fastest) + ", lowest " + Num(S.Lowest)
			+ ", their own " + Num(S.Own * 100.0) + "%, " + Num(double(S.Changes)) + " changes, at the end " + S.Last);
	}
	std::sort(Walks.begin(), Walks.end());
	Check("they do not all go at one pace", !Walks.empty() && Walks.back() > Walks.front() * 1.5, Walks.empty() ? "" : Num(Walks.front()) + " to " + Num(Walks.back()) + " cm a second");

	// with somebody else's recordings among them, to set off and turn with: their own again as soon as they go evenly
	{
		std::vector<std::string> Names;
		for (const auto& [Name, Own] : Who) Names.push_back(Name);
		double Least = 1.0;
		std::string Whose;
		for (size_t I = 0; I + 1 < Names.size(); I += 3)
		{
			std::vector<const FMove*> Moves = { Stand.get() };
			for (const auto& M : Who[Names[I]]) Moves.push_back(M.get());
			for (const auto& M : Who[Names[I + 1]]) Moves.push_back(M.get());
			FWay Way;
			if (!Way.Build(Moves, Names[I])) continue;
			const double Walk = Way.PaceOf((Names[I] + "Walk").c_str()) * Rig.LegLength, Run = Way.PaceOf((Names[I] + "Run").c_str()) * Rig.LegLength;
			const FSeen S = Go(Rig, Ref, Way, Names[I], Run, { { 0.0, Walk, 0.0 }, { 5.0, Run, 40.0 }, { 9.0, Walk, 0.0 }, { 13.0, 0.0, 0.0 } });
			if (S.Own < Least) { Least = S.Own; Whose = Names[I] + " with " + Names[I + 1] + "'s"; }
		}
		Check("with somebody else's among them, it is their own as soon as they go evenly", Least > 0.95, Num(Least * 100.0) + "% at the least " + Whose);
	}

	std::printf(Failed ? "%d FAILED\n" : "all passed\n", Failed);
	return Failed ? 1 : 0;
}
