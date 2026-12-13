// The weapons in the player's hand, as meshes: each part turned on a lathe (barrels, tubes, the rocket, handles) or cut from a side outline
// with rounded edges (slides, frames, grips, stocks), and each weapon in its own skin. The edges are marked so the paint can wear off there.
//
// Plain C++ (no Unreal), so that unreal/Tests/cpp/guns_test.cpp can build and check the models without Unreal. SunsetCityGuns.cpp turns them
// into Unreal meshes: the rocket launcher always (Lyra has none), the others when Lyra's own models are not there. Lyra's models get the skin
// of the weapon too.
//
// A model's space is in centimetres: x along the barrel, z up (the top of the gun, the index finger's side), y to the right, and the origin in
// the middle of the palm, where the hand holds the grip. Triangles go counter-clockwise round their outward side (Unreal's go the other way:
// SunsetCityGuns.cpp turns them over).
#pragma once

#include <cmath>
#include <vector>

namespace SunsetGunMesh
{
	// ------------------------------------------------------------------------------------------------------------------------ arithmetic

	struct FV { double X = 0.0, Y = 0.0, Z = 0.0; };
	inline FV Vec(double X, double Y, double Z) { FV R; R.X = X; R.Y = Y; R.Z = Z; return R; }
	inline FV operator+(const FV& A, const FV& B) { return Vec(A.X + B.X, A.Y + B.Y, A.Z + B.Z); }
	inline FV operator-(const FV& A, const FV& B) { return Vec(A.X - B.X, A.Y - B.Y, A.Z - B.Z); }
	inline FV operator*(const FV& A, double Times) { return Vec(A.X * Times, A.Y * Times, A.Z * Times); }
	inline double Dot(const FV& A, const FV& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	inline FV Cross(const FV& A, const FV& B) { return Vec(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X); }
	inline double Len(const FV& A) { return std::sqrt(Dot(A, A)); }
	inline FV Unit(const FV& A) { const double L = Len(A); return L > 1e-12 ? A * (1.0 / L) : Vec(0.0, 0.0, 1.0); }

	// a point of an outline (x and z) or of a lathe's profile (x along the axis and r, the radius); Dark: the stretch from it to the next is
	// inside something (a bore), and drawn dark
	struct FP { double X = 0.0, R = 0.0; bool bDark = false; };
	inline FP Pt(double X, double R, bool bDark = false) { FP P; P.X = X; P.R = R; P.bDark = bDark; return P; }

	// ------------------------------------------------------------------------------------------------------------------------ paints

	struct FColour { float R, G, B; };

	// A paint: Base with blotches of Second and of Third (a camouflage) the size of Blotch (cm; 0: plain), stretched along x by Grain (wood,
	// patterned steel), with edges as sharp as Edge; Metal and Rough; and where the edges are worn, Bare shows (as metal as BareMetal), as
	// much as Wear.
	struct FPaint
	{
		const char* Name;
		FColour Base, Second, Third;
		float Blotch, Grain, Edge;
		float Metal, Rough;
		FColour Bare;
		float BareMetal, Wear;
	};

	// ------------------------------------------------------------------------------------------------------------------------ meshes

	struct FVert
	{
		FV P, N;
		double U = 0.0, V = 0.0;
		float Worn = 0.f;          // (on an edge: the paint wears off here)
		float Hollow = 0.f;        // (inside a bore or a port: dark)
	};

	struct FSection
	{
		int Paint = 0;
		bool bRound = false;       // the round in the gun (the rocket): shown only while it is loaded
		std::vector<FVert> Verts;
		std::vector<int> Tris;
	};

	// one part, for the tests: which section, and its triangles there
	struct FPart { const char* Name; int Section; size_t FirstTri, NumTris; };

	struct FModel
	{
		const char* Skin = "";
		const FPaint* Paints = nullptr;
		int NumPaints = 0;
		std::vector<FSection> Sections;
		std::vector<FPart> Parts;
		bool bGun = false;
		FV Muzzle;                 // where a shot leaves it
	};

	// where a part goes: its own x, y and z axes in the model, its origin, and how it is stretched along its own axes
	struct FPlace
	{
		FV O, Ax = Vec(1.0, 0.0, 0.0), Ay = Vec(0.0, 1.0, 0.0), Az = Vec(0.0, 0.0, 1.0), S = Vec(1.0, 1.0, 1.0);
		FV Point(const FV& P) const { return O + Ax * (P.X * S.X) + Ay * (P.Y * S.Y) + Az * (P.Z * S.Z); }
		FV Normal(const FV& N) const { return Unit(Ax * (N.X / S.X) + Ay * (N.Y / S.Y) + Az * (N.Z / S.Z)); }
	};
	inline FPlace At(double X, double Y, double Z) { FPlace P; P.O = Vec(X, Y, Z); return P; }
	// a lathe turned to point along y (a screw head, a knob): its axis to the right (Side 1) or to the left (-1)
	inline FPlace Across(double X, double Y, double Z, double Side)
	{
		FPlace P = At(X, Y, Z);
		P.Ax = Vec(0.0, Side, 0.0);
		P.Ay = Vec(1.0, 0.0, 0.0);
		P.Az = Vec(0.0, 0.0, 1.0);
		return P;
	}
	inline FPlace Scaled(FPlace P, double Sy, double Sz) { P.S = Vec(1.0, Sy, Sz); return P; }

	namespace Build
	{
		inline FSection& SectionFor(FModel& M, int Coat, bool bRound)
		{
			for (FSection& Sec : M.Sections) if (Sec.Paint == Coat && Sec.bRound == bRound) return Sec;
			M.Sections.push_back(FSection());
			M.Sections.back().Paint = Coat;
			M.Sections.back().bRound = bRound;
			return M.Sections.back();
		}

		// A part made in its own space (Local) put into the model: its points and normals placed, and each triangle turned to go
		// counter-clockwise round the side its corners' normals face (so no part can come out inside out).
		inline void Add(FModel& M, const char* Label, int Coat, bool bRound, const FPlace& Place, const std::vector<FVert>& Local, const std::vector<int>& Tris)
		{
			FSection& Sec = SectionFor(M, Coat, bRound);
			int SectionIndex = 0;
			for (size_t i = 0; i < M.Sections.size(); ++i) if (&M.Sections[i] == &Sec) SectionIndex = int(i);
			const int Base = int(Sec.Verts.size());
			for (const FVert& L : Local)
			{
				FVert W = L;
				W.P = Place.Point(L.P);
				W.N = Place.Normal(L.N);
				Sec.Verts.push_back(W);
			}
			FPart Part;
			Part.Name = Label;
			Part.Section = SectionIndex;
			Part.FirstTri = Sec.Tris.size() / 3;
			for (size_t i = 0; i + 2 < Tris.size(); i += 3)
			{
				const int A = Base + Tris[i], B = Base + Tris[i + 1], C = Base + Tris[i + 2];
				const FV& PA = Sec.Verts[size_t(A)].P;
				const FV Face = Cross(Sec.Verts[size_t(B)].P - PA, Sec.Verts[size_t(C)].P - PA);
				if (Len(Face) < 1e-10) continue;          // (a sliver at a lathe's axis)
				const FV Ns = Sec.Verts[size_t(A)].N + Sec.Verts[size_t(B)].N + Sec.Verts[size_t(C)].N;
				Sec.Tris.push_back(A);
				if (Dot(Face, Ns) >= 0.0) { Sec.Tris.push_back(B); Sec.Tris.push_back(C); }
				else { Sec.Tris.push_back(C); Sec.Tris.push_back(B); }
			}
			Part.NumTris = Sec.Tris.size() / 3 - Part.FirstTri;
			M.Parts.push_back(Part);
		}

		inline void Quad(std::vector<int>& T, int A, int B, int C, int Dd)
		{
			T.push_back(A); T.push_back(B); T.push_back(C);
			T.push_back(A); T.push_back(C); T.push_back(Dd);
		}

		inline double Cross2(double AX, double AZ, double BX, double BZ) { return AX * BZ - AZ * BX; }

		// Corners sharper than about 35 degrees cut off (a small chamfer of size Bevel on each), the cuts marked as edges (worn).
		// Out: the points, and for each stretch from a point to the next whether it is such an edge. Closed: the outline goes round.
		inline void Chamfer(const std::vector<FP>& In, double Bevel, bool bClosed, std::vector<FP>& Out, std::vector<char>& EdgeAfter)
		{
			Out.clear();
			EdgeAfter.clear();
			const size_t N = In.size();
			for (size_t i = 0; i < N; ++i)
			{
				const bool bEnd = !bClosed && (i == 0 || i + 1 == N);
				const FP& P = In[i];
				if (bEnd || Bevel <= 0.0) { Out.push_back(P); EdgeAfter.push_back(0); continue; }
				const FP& A = In[(i + N - 1) % N];
				const FP& B = In[(i + 1) % N];
				const double AX = P.X - A.X, AR = P.R - A.R, BX = B.X - P.X, BR = B.R - P.R;
				const double LA = std::sqrt(AX * AX + AR * AR), LB = std::sqrt(BX * BX + BR * BR);
				if (LA < 1e-9 || LB < 1e-9) { Out.push_back(P); EdgeAfter.push_back(0); continue; }
				const double Cos = (AX * BX + AR * BR) / (LA * LB);
				if (Cos > 0.82) { Out.push_back(P); EdgeAfter.push_back(0); continue; }          // (gentle: left as it is)
				const double Cut = std::fmin(Bevel, 0.4 * std::fmin(LA, LB));
				FP P1 = Pt(P.X - AX / LA * Cut, P.R - AR / LA * Cut, A.bDark);
				FP P2 = Pt(P.X + BX / LB * Cut, P.R + BR / LB * Cut, P.bDark);
				// (on a lathe's axis a point must stay on it)
				P1.bDark = P.bDark && A.bDark;
				Out.push_back(P1); EdgeAfter.push_back(1);
				Out.push_back(P2); EdgeAfter.push_back(0);
			}
		}
	}

	// ------------------------------------------------------------------------------------------------------------------------ parts

	// A part turned on a lathe round its x axis: Profile goes from the back of it to the front round the outside (x, radius), starting and
	// ending on the axis; Segments round; corners rounded off by Bevel.
	inline void Lathe(FModel& M, const char* Label, int Coat, const FPlace& Place, const std::vector<FP>& Profile, int Segments = 28, double Bevel = 0.08, bool bRound = false)
	{
		std::vector<FP> Pts;
		std::vector<char> Edge;
		// (the ends on the axis are not chamfered; every corner between is)
		Build::Chamfer(Profile, Bevel, false, Pts, Edge);
		const size_t N = Pts.size();
		if (N < 2) return;
		// each stretch's normal in the profile's plane (x, r): to the left of its way, for a profile going back to front round the outside
		std::vector<double> SX(N, 0.0), SR(N, 0.0);
		for (size_t i = 0; i + 1 < N; ++i)
		{
			const double DX = Pts[i + 1].X - Pts[i].X, DR = Pts[i + 1].R - Pts[i].R;
			const double L = std::sqrt(DX * DX + DR * DR);
			if (L > 1e-12) { SX[i] = -DR / L; SR[i] = DX / L; }
		}
		std::vector<FVert> V;
		std::vector<int> T;
		const double Pi2 = 6.283185307179586;
		double Along = 0.0;
		for (size_t i = 0; i + 1 < N; ++i)
		{
			const double DX = Pts[i + 1].X - Pts[i].X, DR = Pts[i + 1].R - Pts[i].R;
			const double L = std::sqrt(DX * DX + DR * DR);
			if (L < 1e-12) continue;
			// the normals at the stretch's two ends: a rounded-off corner takes its neighbours' (so it looks round and they stay flat); two
			// ordinary stretches at a gentle turn share theirs (a curved surface)
			double NX[2], NR[2];
			for (int End = 0; End < 2; ++End)
			{
				NX[End] = SX[i];
				NR[End] = SR[i];
				if ((End == 0 && i == 0) || (End == 1 && i + 2 >= N)) continue;
				const size_t J = End == 0 ? i - 1 : i + 1;
				const bool bMine = Edge[i] != 0, bTheirs = Edge[J] != 0;
				if (bMine && !bTheirs) { NX[End] = SX[J]; NR[End] = SR[J]; }
				else if ((bMine && bTheirs) || (!bTheirs && SX[i] * SX[J] + SR[i] * SR[J] > 0.6))
				{
					const double AX = SX[i] + SX[J], AR = SR[i] + SR[J], AL = std::sqrt(AX * AX + AR * AR);
					if (AL > 1e-9) { NX[End] = AX / AL; NR[End] = AR / AL; }
				}
			}
			const int First = int(V.size());
			for (int k = 0; k <= Segments; ++k)
			{
				const double A = Pi2 * double(k) / double(Segments), C = std::cos(A), Sn = std::sin(A);
				for (int End = 0; End < 2; ++End)
				{
					const FP& P = Pts[i + size_t(End)];
					FVert Vt;
					Vt.P = Vec(P.X, P.R * C, P.R * Sn);
					Vt.N = Unit(Vec(NX[End], NR[End] * C, NR[End] * Sn));
					Vt.U = double(k) / double(Segments);
					Vt.V = (Along + (End ? L : 0.0)) * 0.1;
					Vt.Worn = Edge[i] ? 1.f : 0.f;
					Vt.Hollow = Pts[i].bDark ? 1.f : 0.f;
					V.push_back(Vt);
				}
			}
			for (int k = 0; k < Segments; ++k)
			{
				const int A = First + 2 * k;
				Build::Quad(T, A, A + 2, A + 3, A + 1);
			}
			Along += L;
		}
		Build::Add(M, Label, Coat, bRound, Place, V, T);
	}

	// A part cut from a side outline (x and z) Thick across (y), its edges rounded off by Bevel. Taper (1: none) thins it towards the bottom of
	// the outline (a blade's edge): the bottom is Taper as thick as the top.
	inline void Slab(FModel& M, const char* Label, int Coat, const FPlace& Place, std::vector<FP> Outline, double Thick, double Bevel = 0.15, double Taper = 1.0, bool bRound = false)
	{
		// counter-clockwise in (x, z)
		double Area = 0.0;
		for (size_t i = 0; i < Outline.size(); ++i)
		{
			const FP& A = Outline[i];
			const FP& B = Outline[(i + 1) % Outline.size()];
			Area += A.X * B.R - B.X * A.R;
		}
		if (Area < 0.0) { std::vector<FP> Rev(Outline.rbegin(), Outline.rend()); Outline = Rev; }
		std::vector<FP> Pts;
		std::vector<char> Edge;
		Build::Chamfer(Outline, Bevel * 1.2, true, Pts, Edge);
		const size_t N = Pts.size();
		if (N < 3) return;
		double ZMin = 1e9, ZMax = -1e9;
		for (const FP& P : Pts) { ZMin = std::fmin(ZMin, P.R); ZMax = std::fmax(ZMax, P.R); }
		const double Half = Thick * 0.5;
		auto HalfAt = [&](double Z) { const double T01 = ZMax > ZMin ? (Z - ZMin) / (ZMax - ZMin) : 1.0; return Half * (Taper + (1.0 - Taper) * T01); };
		const double B = std::fmin(Bevel, Half * 0.45);
		const double Slope = Taper < 1.0 && ZMax > ZMin ? Half * (1.0 - Taper) / (ZMax - ZMin) : 0.0;          // (the sides' lean, thinned)

		// each stretch's outward normal (to the right of its way, for a counter-clockwise outline), and each point's (between its two)
		std::vector<double> EX(N), EZ(N), PX(N), PZ(N);
		for (size_t i = 0; i < N; ++i)
		{
			const FP& A = Pts[i];
			const FP& C = Pts[(i + 1) % N];
			const double DX = C.X - A.X, DZ = C.R - A.R, L = std::sqrt(DX * DX + DZ * DZ);
			EX[i] = L > 1e-12 ? DZ / L : 0.0;
			EZ[i] = L > 1e-12 ? -DX / L : 0.0;
		}
		std::vector<FP> Inset(N);
		for (size_t i = 0; i < N; ++i)
		{
			const size_t J = (i + N - 1) % N;
			double MX = EX[J] + EX[i], MZ = EZ[J] + EZ[i];
			const double Dt = 1.0 + EX[J] * EX[i] + EZ[J] * EZ[i];
			if (Dt > 0.2) { MX /= Dt; MZ /= Dt; } else { MX = EX[i]; MZ = EZ[i]; }
			const double ML = std::sqrt(MX * MX + MZ * MZ);
			if (ML > 2.5) { MX *= 2.5 / ML; MZ *= 2.5 / ML; }
			PX[i] = MX; PZ[i] = MZ;
			Inset[i] = Pt(Pts[i].X - MX * B, Pts[i].R - MZ * B);
		}

		std::vector<FVert> V;
		std::vector<int> T;
		auto Vert = [&](double X, double Y, double Z, const FV& Nm, float Worn, float Hollow)
		{
			FVert Vt;
			Vt.P = Vec(X, Y, Z);
			Vt.N = Unit(Nm);
			Vt.U = X * 0.1;
			Vt.V = (Z + Y) * 0.1;
			Vt.Worn = Worn;
			Vt.Hollow = Hollow;
			V.push_back(Vt);
			return int(V.size()) - 1;
		};

		// the two flat sides: the inset outline, cut into triangles (ear by ear)
		std::vector<int> Ears;
		{
			std::vector<size_t> Left(N);
			for (size_t i = 0; i < N; ++i) Left[i] = i;
			size_t Guard = 0;
			while (Left.size() > 3 && Guard++ < N * N)
			{
				bool bCut = false;
				for (size_t k = 0; k < Left.size(); ++k)
				{
					const size_t IA = Left[(k + Left.size() - 1) % Left.size()], IB = Left[k], IC = Left[(k + 1) % Left.size()];
					const FP &A = Inset[IA], &Bp = Inset[IB], &C = Inset[IC];
					const double Turn = Build::Cross2(Bp.X - A.X, Bp.R - A.R, C.X - Bp.X, C.R - Bp.R);
					if (Turn <= 1e-12) continue;          // (not a convex corner)
					bool bInside = false;
					for (size_t Q : Left)
					{
						if (Q == IA || Q == IB || Q == IC) continue;
						const FP& P = Inset[Q];
						const double D1 = Build::Cross2(Bp.X - A.X, Bp.R - A.R, P.X - A.X, P.R - A.R);
						const double D2 = Build::Cross2(C.X - Bp.X, C.R - Bp.R, P.X - Bp.X, P.R - Bp.R);
						const double D3 = Build::Cross2(A.X - C.X, A.R - C.R, P.X - C.X, P.R - C.R);
						if (D1 >= -1e-12 && D2 >= -1e-12 && D3 >= -1e-12) { bInside = true; break; }
					}
					if (bInside) continue;
					Ears.push_back(int(IA)); Ears.push_back(int(IB)); Ears.push_back(int(IC));
					Left.erase(Left.begin() + std::ptrdiff_t(k));
					bCut = true;
					break;
				}
				if (!bCut) break;
			}
			// (whatever is left, as a fan)
			for (size_t k = 1; k + 1 < Left.size(); ++k) { Ears.push_back(int(Left[0])); Ears.push_back(int(Left[k])); Ears.push_back(int(Left[k + 1])); }
		}
		for (int Side = -1; Side <= 1; Side += 2)
		{
			const int First = int(V.size());
			for (size_t i = 0; i < N; ++i)
			{
				const double Y = double(Side) * HalfAt(Inset[i].R);
				Vert(Inset[i].X, Y, Inset[i].R, Vec(0.0, double(Side), -Slope), 0.f, 0.f);
			}
			for (size_t k = 0; k + 2 < Ears.size(); k += 3) { T.push_back(First + Ears[k]); T.push_back(First + Ears[k + 1]); T.push_back(First + Ears[k + 2]); }
		}

		// the rounded edges and the wall round the outline
		for (size_t i = 0; i < N; ++i)
		{
			const size_t J = (i + 1) % N;
			// the wall's normals at the two ends: a rounded-off corner takes its neighbours' (so it looks round and they stay flat); two
			// ordinary stretches at a gentle turn share theirs (a curved outline)
			double WX[2] = { EX[i], EX[i] }, WZ[2] = { EZ[i], EZ[i] };
			const size_t Prev = (i + N - 1) % N;
			const size_t Near[2] = { Prev, J };
			for (int E = 0; E < 2; ++E)
			{
				const size_t Kn = Near[E];
				const bool bMine = Edge[i] != 0, bTheirs = Edge[Kn] != 0;
				if (bMine && !bTheirs) { WX[E] = EX[Kn]; WZ[E] = EZ[Kn]; }
				else if ((bMine && bTheirs) || (!bTheirs && EX[i] * EX[Kn] + EZ[i] * EZ[Kn] > 0.6))
				{
					const double AX = EX[i] + EX[Kn], AZ = EZ[i] + EZ[Kn], AL = std::sqrt(AX * AX + AZ * AZ);
					if (AL > 1e-9) { WX[E] = AX / AL; WZ[E] = AZ / AL; }
				}
			}
			const float Worn = Edge[i] ? 1.f : 0.f;
			const float Hollow = Pts[i].bDark ? 1.f : 0.f;
			const size_t Ends[2] = { i, J };
			int Ring[2][4];
			for (int E = 0; E < 2; ++E)
			{
				const size_t Kn = Ends[E];
				const FV Wall = Vec(WX[E], 0.0, WZ[E]);
				const double HO = HalfAt(Pts[Kn].R), HI = HalfAt(Inset[Kn].R);
				const double In = std::fmin(B, HO * 0.6);
				// out on the side at +y, down the rounded edge, the wall, the rounded edge, the side at -y
				Ring[E][0] = Vert(Inset[Kn].X, HI, Inset[Kn].R, Vec(0.0, 1.0, -Slope), 1.f, Hollow);
				Ring[E][1] = Vert(Pts[Kn].X, HO - In, Pts[Kn].R, Wall, 1.f, Hollow);
				Ring[E][2] = Vert(Pts[Kn].X, -(HO - In), Pts[Kn].R, Wall, 1.f, Hollow);
				Ring[E][3] = Vert(Inset[Kn].X, -HI, Inset[Kn].R, Vec(0.0, -1.0, -Slope), 1.f, Hollow);
			}
			// (the wall itself is worn only on the outline's own rounded corners)
			const int W0 = Vert(Pts[i].X, V[size_t(Ring[0][1])].P.Y, Pts[i].R, Vec(WX[0], 0.0, WZ[0]), Worn, Hollow);
			const int W1 = Vert(Pts[J].X, V[size_t(Ring[1][1])].P.Y, Pts[J].R, Vec(WX[1], 0.0, WZ[1]), Worn, Hollow);
			const int W2 = Vert(Pts[J].X, V[size_t(Ring[1][2])].P.Y, Pts[J].R, Vec(WX[1], 0.0, WZ[1]), Worn, Hollow);
			const int W3 = Vert(Pts[i].X, V[size_t(Ring[0][2])].P.Y, Pts[i].R, Vec(WX[0], 0.0, WZ[0]), Worn, Hollow);
			Build::Quad(T, Ring[0][0], Ring[1][0], Ring[1][1], Ring[0][1]);
			Build::Quad(T, W0, W1, W2, W3);
			Build::Quad(T, Ring[0][2], Ring[1][2], Ring[1][3], Ring[0][3]);
		}
		Build::Add(M, Label, Coat, bRound, Place, V, T);
	}

	// A plain block (a box with rounded edges), from X0 to X1 and Z0 to Z1, Thick across.
	inline void Block(FModel& M, const char* Label, int Coat, const FPlace& Place, double X0, double Z0, double X1, double Z1, double Thick, double Bevel = 0.1)
	{
		Slab(M, Label, Coat, Place, { Pt(X0, Z0), Pt(X1, Z0), Pt(X1, Z1), Pt(X0, Z1) }, Thick, Bevel);
	}

	// A grip's outline: from the top of it (Top, its middle) down Length at Lean degrees back from straight down, Depth front to back.
	inline std::vector<FP> GripOutline(double TopX, double TopZ, double Length, double Lean, double Depth, double Swell = 0.0)
	{
		const double A = Lean * 3.14159265358979 / 180.0;
		const double DX = -std::sin(A), DZ = -std::cos(A);          // (down the grip)
		const double FX = std::cos(A), FZ = -std::sin(A);           // (to its front)
		const double H = Depth * 0.5;
		auto P = [&](double Down, double Fwd) { return Pt(TopX + DX * Down + FX * Fwd, TopZ + DZ * Down + FZ * Fwd); };
		return { P(0.0, H), P(Length * 0.5, H + Swell), P(Length, H * 0.92), P(Length, -H), P(Length * 0.5, -H - Swell * 0.5), P(0.0, -H) };
	}
	inline void GripPoint(double TopX, double TopZ, double Lean, double Down, double Fwd, double& X, double& Z)
	{
		const double A = Lean * 3.14159265358979 / 180.0;
		X = TopX - std::sin(A) * Down + std::cos(A) * Fwd;
		Z = TopZ - std::cos(A) * Down - std::sin(A) * Fwd;
	}

	// A U-shaped trigger guard: Outer from its front top round to its back, Inner back the other way.
	inline std::vector<FP> Loop(const std::vector<FP>& Outer, const std::vector<FP>& Inner)
	{
		std::vector<FP> All = Outer;
		for (size_t i = Inner.size(); i-- > 0;) All.push_back(Inner[i]);
		return All;
	}

	// a ball (Radius) as a lathe
	inline std::vector<FP> BallProfile(double X, double Radius, int Steps = 10)
	{
		std::vector<FP> P;
		for (int i = 0; i <= Steps; ++i)
		{
			const double A = 3.14159265358979 * double(i) / double(Steps);
			P.push_back(Pt(X - Radius * std::cos(A), Radius * std::sin(A)));
		}
		return P;
	}

	// ------------------------------------------------------------------------------------------------------------------------ the weapons

	namespace Designs
	{
		static const FPaint PistolPaints[] = {
			{ "gold", { 1.00f, 0.78f, 0.36f }, { 1.00f, 0.78f, 0.36f }, { 1.00f, 0.78f, 0.36f }, 0.f, 1.f, 1.f, 1.f, 0.26f, { 0.62f, 0.62f, 0.64f }, 1.f, 0.6f },
			{ "walnut", { 0.20f, 0.085f, 0.035f }, { 0.085f, 0.033f, 0.013f }, { 0.20f, 0.085f, 0.035f }, 1.1f, 6.f, 1.2f, 0.f, 0.45f, { 0.30f, 0.15f, 0.07f }, 0.f, 0.f },
			{ "blued steel", { 0.045f, 0.047f, 0.055f }, { 0.045f, 0.047f, 0.055f }, { 0.045f, 0.047f, 0.055f }, 0.f, 1.f, 1.f, 1.f, 0.34f, { 0.50f, 0.50f, 0.52f }, 1.f, 0.5f },
			{ "black", { 0.02f, 0.02f, 0.021f }, { 0.02f, 0.02f, 0.021f }, { 0.02f, 0.02f, 0.021f }, 0.f, 1.f, 1.f, 0.f, 0.5f, { 0.10f, 0.10f, 0.10f }, 0.f, 0.2f },
		};
		static const FPaint SmgPaints[] = {
			{ "arctic camouflage", { 0.80f, 0.82f, 0.84f }, { 0.44f, 0.47f, 0.51f }, { 0.17f, 0.19f, 0.22f }, 3.5f, 1.f, 3.5f, 0.f, 0.62f, { 0.06f, 0.06f, 0.065f }, 0.2f, 0.7f },
			{ "black polymer", { 0.03f, 0.03f, 0.032f }, { 0.03f, 0.03f, 0.032f }, { 0.03f, 0.03f, 0.032f }, 0.f, 1.f, 1.f, 0.f, 0.58f, { 0.09f, 0.09f, 0.09f }, 0.f, 0.4f },
			{ "dark steel", { 0.05f, 0.052f, 0.056f }, { 0.05f, 0.052f, 0.056f }, { 0.05f, 0.052f, 0.056f }, 0.f, 1.f, 1.f, 1.f, 0.38f, { 0.45f, 0.45f, 0.47f }, 1.f, 0.4f },
		};
		static const FPaint ShotgunPaints[] = {
			{ "desert camouflage", { 0.60f, 0.50f, 0.34f }, { 0.38f, 0.28f, 0.17f }, { 0.74f, 0.67f, 0.52f }, 6.f, 1.f, 3.5f, 0.f, 0.68f, { 0.05f, 0.05f, 0.055f }, 0.6f, 0.6f },
			{ "black rubber", { 0.025f, 0.025f, 0.025f }, { 0.025f, 0.025f, 0.025f }, { 0.025f, 0.025f, 0.025f }, 0.f, 1.f, 1.f, 0.f, 0.75f, { 0.06f, 0.06f, 0.06f }, 0.f, 0.f },
			{ "dark steel", { 0.045f, 0.047f, 0.05f }, { 0.045f, 0.047f, 0.05f }, { 0.045f, 0.047f, 0.05f }, 0.f, 1.f, 1.f, 1.f, 0.4f, { 0.50f, 0.50f, 0.52f }, 1.f, 0.4f },
		};
		static const FPaint LauncherPaints[] = {
			{ "woodland camouflage", { 0.25f, 0.28f, 0.15f }, { 0.30f, 0.22f, 0.12f }, { 0.05f, 0.06f, 0.04f }, 7.f, 1.f, 3.5f, 0.1f, 0.62f, { 0.30f, 0.30f, 0.31f }, 1.f, 0.7f },
			{ "wood", { 0.36f, 0.18f, 0.08f }, { 0.20f, 0.09f, 0.035f }, { 0.36f, 0.18f, 0.08f }, 1.0f, 8.f, 1.f, 0.f, 0.5f, { 0.45f, 0.28f, 0.15f }, 0.f, 0.5f },
			{ "sand", { 0.52f, 0.46f, 0.30f }, { 0.52f, 0.46f, 0.30f }, { 0.52f, 0.46f, 0.30f }, 0.f, 1.f, 1.f, 0.1f, 0.5f, { 0.40f, 0.40f, 0.42f }, 1.f, 0.4f },
			{ "black", { 0.03f, 0.03f, 0.03f }, { 0.03f, 0.03f, 0.03f }, { 0.03f, 0.03f, 0.03f }, 0.f, 1.f, 1.f, 0.f, 0.55f, { 0.10f, 0.10f, 0.10f }, 0.f, 0.3f },
			{ "dark steel", { 0.05f, 0.05f, 0.055f }, { 0.05f, 0.05f, 0.055f }, { 0.05f, 0.05f, 0.055f }, 0.f, 1.f, 1.f, 1.f, 0.42f, { 0.45f, 0.45f, 0.47f }, 1.f, 0.5f },
			{ "red", { 0.45f, 0.05f, 0.04f }, { 0.45f, 0.05f, 0.04f }, { 0.45f, 0.05f, 0.04f }, 0.f, 1.f, 1.f, 0.f, 0.45f, { 0.40f, 0.40f, 0.42f }, 1.f, 0.3f },
		};
		static const FPaint KnifePaints[] = {
			{ "patterned steel", { 0.70f, 0.71f, 0.73f }, { 0.36f, 0.37f, 0.40f }, { 0.70f, 0.71f, 0.73f }, 0.9f, 5.f, 1.4f, 1.f, 0.2f, { 0.70f, 0.71f, 0.73f }, 1.f, 0.f },
			{ "black rubber", { 0.03f, 0.03f, 0.03f }, { 0.03f, 0.03f, 0.03f }, { 0.03f, 0.03f, 0.03f }, 0.f, 1.f, 1.f, 0.f, 0.7f, { 0.06f, 0.06f, 0.06f }, 0.f, 0.f },
			{ "steel", { 0.30f, 0.30f, 0.32f }, { 0.30f, 0.30f, 0.32f }, { 0.30f, 0.30f, 0.32f }, 0.f, 1.f, 1.f, 1.f, 0.3f, { 0.60f, 0.60f, 0.62f }, 1.f, 0.3f },
		};

		template <typename T, int N> constexpr int Count(const T (&)[N]) { return N; }

		// 1: a pistol, gold with walnut grips
		inline void Pistol(FModel& M)
		{
			M.Skin = "Gold"; M.Paints = PistolPaints; M.NumPaints = Count(PistolPaints);
			M.bGun = true; M.Muzzle = Vec(16.25, 0.0, 6.2);
			const FPlace O = At(0.0, 0.0, 0.0);
			Slab(M, "slide", 0, O, { Pt(-4.6, 4.45), Pt(16.0, 4.45), Pt(16.0, 6.95), Pt(15.5, 7.45), Pt(-4.0, 7.45), Pt(-4.6, 6.9) }, 2.65, 0.18);
			for (int k = 0; k < 9; ++k)
			{
				const double X = -4.2 + 0.42 * double(k);
				Block(M, "slide serration", 0, O, X, 4.9, X + 0.2, 7.0, 2.76, 0.05);
			}
			Block(M, "ejection port", 2, At(0.0, 1.35, 0.0), 4.0, 5.7, 8.2, 7.0, 0.06, 0.02);
			Lathe(M, "barrel", 2, At(0.0, 0.0, 6.2), { Pt(15.4, 0.0), Pt(15.4, 0.62), Pt(16.25, 0.62), Pt(16.25, 0.42, true), Pt(15.0, 0.42, true), Pt(15.0, 0.0) }, 24, 0.06);
			// the frame: the dust cover, and the grip's frame down to the magazine well
			double FT0X, FT0Z, FB0X, FB0Z, BB0X, BB0Z, BT0X, BT0Z;
			GripPoint(-1.0, 2.0, 16.0, 0.0, 2.3, FT0X, FT0Z);
			GripPoint(-1.0, 2.0, 16.0, 10.8, 2.3, FB0X, FB0Z);
			GripPoint(-1.0, 2.0, 16.0, 10.8, -2.3, BB0X, BB0Z);
			GripPoint(-1.0, 2.0, 16.0, 0.0, -2.3, BT0X, BT0Z);
			Slab(M, "frame", 0, O, { Pt(-4.2, 4.45), Pt(14.6, 4.45), Pt(14.6, 3.3), Pt(13.8, 2.6), Pt(1.5, 2.6), Pt(FT0X, FT0Z), Pt(FB0X, FB0Z), Pt(BB0X, BB0Z),
				Pt(BT0X, BT0Z), Pt(-3.7, 3.5), Pt(-5.3, 3.95), Pt(-5.1, 4.35) }, 2.6, 0.18);
			Slab(M, "trigger guard", 0, O, Loop({ Pt(7.0, 2.7), Pt(7.1, 1.6), Pt(6.6, 0.45), Pt(5.6, -0.05), Pt(2.6, -0.05), Pt(1.0, 0.9) },
				{ Pt(6.35, 2.7), Pt(6.45, 1.7), Pt(6.1, 0.95), Pt(5.4, 0.6), Pt(2.8, 0.6), Pt(1.75, 1.1) }), 1.0, 0.15);
			Slab(M, "trigger", 2, O, { Pt(3.15, 2.6), Pt(3.55, 2.6), Pt(3.75, 1.7), Pt(3.55, 0.95), Pt(3.15, 0.85), Pt(3.35, 1.7) }, 0.55, 0.08);
			// the walnut grips, a screw at each end, the magazine's base
			for (int Side = -1; Side <= 1; Side += 2)
			{
				std::vector<FP> Panel;
				const double Corners[4][2] = { { 0.9, 1.75 }, { 10.0, 1.75 }, { 10.0, -1.95 }, { 0.9, -1.95 } };
				for (const auto& C : Corners) { double X, Z; GripPoint(-1.0, 2.0, 16.0, C[0], C[1], X, Z); Panel.push_back(Pt(X, Z)); }
				Slab(M, "grip panel", 1, At(0.0, 1.48 * double(Side), 0.0), Panel, 0.36, 0.13);
				for (double Down : { 2.0, 8.8 })
				{
					double X, Z;
					GripPoint(-1.0, 2.0, 16.0, Down, -0.1, X, Z);
					Lathe(M, "grip screw", 2, Across(X, 1.6 * double(Side), Z, double(Side)), { Pt(0.0, 0.0), Pt(0.0, 0.42), Pt(0.14, 0.42), Pt(0.22, 0.28), Pt(0.22, 0.0) }, 14, 0.03);
				}
			}
			{
				std::vector<FP> Base;
				const double Corners[4][2] = { { 10.75, 2.45 }, { 11.35, 2.45 }, { 11.35, -2.45 }, { 10.75, -2.45 } };
				for (const auto& C : Corners) { double X, Z; GripPoint(-1.0, 2.0, 16.0, C[0], C[1], X, Z); Base.push_back(Pt(X, Z)); }
				Slab(M, "magazine base", 2, O, Base, 2.5, 0.1);
			}
			Slab(M, "hammer", 2, O, { Pt(-4.4, 6.2), Pt(-4.6, 7.1), Pt(-5.4, 7.6), Pt(-5.9, 7.3), Pt(-5.3, 6.7), Pt(-4.9, 5.9) }, 0.9, 0.1);
			Slab(M, "front sight", 3, O, { Pt(14.2, 7.4), Pt(15.0, 7.4), Pt(14.9, 7.95), Pt(14.4, 7.95) }, 0.45, 0.05);
			Slab(M, "rear sight", 3, O, { Pt(-3.7, 7.4), Pt(-2.5, 7.4), Pt(-2.6, 8.05), Pt(-3.5, 8.05) }, 2.2, 0.08);
			Slab(M, "safety", 2, At(0.0, -1.42, 0.0), { Pt(-3.6, 4.5), Pt(-1.4, 4.6), Pt(-1.2, 5.0), Pt(-3.4, 5.1) }, 0.25, 0.06);
			Slab(M, "slide stop", 2, At(0.0, -1.4, 0.0), { Pt(2.0, 3.9), Pt(5.8, 3.9), Pt(5.8, 4.35), Pt(2.4, 4.5) }, 0.25, 0.06);
		}

		// 2: a submachine gun, arctic camouflage
		inline void Smg(FModel& M)
		{
			M.Skin = "Arctic"; M.Paints = SmgPaints; M.NumPaints = Count(SmgPaints);
			M.bGun = true; M.Muzzle = Vec(33.2, 0.0, 7.2);
			const FPlace O = At(0.0, 0.0, 0.0);
			Slab(M, "upper receiver", 0, O, { Pt(-7.0, 4.2), Pt(18.5, 4.2), Pt(19.0, 4.8), Pt(19.0, 9.0), Pt(18.4, 9.6), Pt(-6.4, 9.6), Pt(-7.0, 9.0) }, 3.4, 0.25);
			const double GX = -0.9, GZ = 2.2, Lean = 14.0;
			double FTX, FTZ, FBX, FBZ, BBX, BBZ, BTX, BTZ;
			GripPoint(GX, GZ, Lean, 0.0, 1.8, FTX, FTZ);
			GripPoint(GX, GZ, Lean, 9.5, 1.8, FBX, FBZ);
			GripPoint(GX, GZ, Lean, 9.5, -1.8, BBX, BBZ);
			GripPoint(GX, GZ, Lean, 0.0, -1.8, BTX, BTZ);
			Slab(M, "lower receiver", 0, O, { Pt(-5.0, 4.3), Pt(13.0, 4.3), Pt(13.0, 1.0), Pt(12.6, 0.4), Pt(7.6, 0.4), Pt(7.3, 2.0), Pt(1.4, 2.0), Pt(FTX, FTZ),
				Pt(FBX, FBZ), Pt(BBX, BBZ), Pt(BTX, BTZ), Pt(-4.0, 3.4), Pt(-5.0, 3.5) }, 3.0, 0.25);
			for (int Side = -1; Side <= 1; Side += 2)
			{
				std::vector<FP> Panel;
				const double Corners[4][2] = { { 1.2, 1.5 }, { 9.0, 1.5 }, { 9.0, -1.55 }, { 1.2, -1.55 } };
				for (const auto& C : Corners) { double X, Z; GripPoint(GX, GZ, Lean, C[0], C[1], X, Z); Panel.push_back(Pt(X, Z)); }
				Slab(M, "grip panel", 1, At(0.0, 1.58 * double(Side), 0.0), Panel, 0.3, 0.12);
			}
			Slab(M, "trigger guard", 1, O, Loop({ Pt(7.3, 2.1), Pt(7.2, 0.9), Pt(6.4, 0.2), Pt(2.4, 0.2), Pt(1.2, 0.9) },
				{ Pt(6.7, 2.1), Pt(6.6, 1.2), Pt(6.1, 0.8), Pt(2.7, 0.8), Pt(1.9, 1.05) }), 0.9, 0.12);
			Slab(M, "trigger", 2, O, { Pt(4.2, 2.0), Pt(4.6, 2.0), Pt(4.75, 1.3), Pt(4.5, 0.75), Pt(4.15, 0.7), Pt(4.35, 1.3) }, 0.5, 0.07);
			Slab(M, "magazine", 1, O, { Pt(7.9, 0.8), Pt(12.2, 0.8), Pt(12.6, -4.0), Pt(13.6, -9.0), Pt(14.0, -12.6), Pt(10.6, -13.0), Pt(10.2, -9.0), Pt(9.0, -4.0) }, 2.4, 0.2);
			Slab(M, "magazine base", 1, O, { Pt(10.3, -12.9), Pt(14.3, -12.5), Pt(14.35, -13.4), Pt(10.3, -13.8) }, 2.7, 0.12);
			const FPlace Bore = At(0.0, 0.0, 7.2);
			Lathe(M, "barrel", 2, Bore, { Pt(18.0, 0.0), Pt(18.0, 0.85), Pt(29.0, 0.85), Pt(29.0, 1.15), Pt(30.0, 1.15), Pt(30.0, 1.0), Pt(30.4, 1.0), Pt(30.4, 1.15),
				Pt(31.4, 1.15), Pt(31.4, 1.0), Pt(31.8, 1.0), Pt(31.8, 1.15), Pt(33.2, 1.15), Pt(33.2, 0.55, true), Pt(31.0, 0.55, true), Pt(31.0, 0.0) }, 24, 0.05);
			Slab(M, "hand guard", 0, O, { Pt(19.0, 4.6), Pt(27.0, 4.6), Pt(27.4, 5.2), Pt(27.4, 9.0), Pt(27.0, 9.4), Pt(19.0, 9.4) }, 3.6, 0.45);
			for (int Side = -1; Side <= 1; Side += 2)
				for (double X : { 20.6, 22.6, 24.6 })
					Lathe(M, "vent", 1, Across(X, 1.62 * double(Side), 7.0, double(Side)), { Pt(0.0, 0.0), Pt(0.0, 0.5, true), Pt(0.2, 0.5, true), Pt(0.2, 0.0) }, 14, 0.0);
			Block(M, "rail", 1, O, -5.5, 9.5, 17.5, 10.2, 2.1, 0.1);
			for (int k = 0; k < 23; ++k) Block(M, "rail tooth", 1, O, -5.0 + double(k), 10.2, -4.45 + double(k), 10.65, 2.1, 0.06);
			Slab(M, "rear sight", 1, O, { Pt(-5.2, 10.6), Pt(-3.0, 10.6), Pt(-3.2, 12.1), Pt(-4.9, 12.1) }, 1.9, 0.15);
			Slab(M, "front sight", 1, O, { Pt(15.0, 10.6), Pt(17.2, 10.6), Pt(17.0, 12.3), Pt(16.6, 12.6), Pt(15.6, 12.6), Pt(15.2, 12.2) }, 1.6, 0.12);
			Lathe(M, "charging handle", 1, Across(12.0, -1.6, 8.3, -1.0), { Pt(0.0, 0.0), Pt(0.0, 0.35), Pt(1.0, 0.4), Pt(1.3, 0.5), Pt(1.5, 0.3), Pt(1.5, 0.0) }, 14, 0.05);
			Block(M, "ejection port", 2, At(0.0, 1.73, 0.0), 6.0, 6.0, 11.0, 8.4, 0.05, 0.02);
			Lathe(M, "selector", 2, Across(-1.5, -1.5, 3.4, -1.0), { Pt(0.0, 0.0), Pt(0.0, 0.5), Pt(0.2, 0.5), Pt(0.2, 0.0) }, 14, 0.04);
			Slab(M, "selector lever", 2, At(0.0, -1.62, 0.0), { Pt(-1.5, 3.25), Pt(0.0, 3.0), Pt(0.05, 3.6), Pt(-1.5, 3.55) }, 0.2, 0.05);
			// a folding stock: two rods, a lower rod, the hinge and the butt
			Block(M, "stock hinge", 2, O, -8.0, 5.0, -6.8, 9.0, 2.8, 0.2);
			for (int Side = -1; Side <= 1; Side += 2) Lathe(M, "stock rod", 2, At(0.0, 1.15 * double(Side), 7.8), { Pt(-24.4, 0.0), Pt(-24.4, 0.42), Pt(-7.6, 0.42), Pt(-7.6, 0.0) }, 14, 0.05);
			Lathe(M, "stock rod", 2, At(0.0, 0.0, 4.9), { Pt(-24.4, 0.0), Pt(-24.4, 0.42), Pt(-7.6, 0.42), Pt(-7.6, 0.0) }, 14, 0.05);
			Slab(M, "butt plate", 1, O, { Pt(-26.0, 2.2), Pt(-24.2, 2.4), Pt(-24.2, 9.6), Pt(-26.0, 9.9) }, 3.6, 0.4);
		}

		// 3: a pump shotgun, desert camouflage
		inline void Shotgun(FModel& M)
		{
			M.Skin = "Desert"; M.Paints = ShotgunPaints; M.NumPaints = Count(ShotgunPaints);
			M.bGun = true; M.Muzzle = Vec(70.0, 0.0, 8.6);
			const FPlace O = At(0.0, 0.0, 0.0);
			Slab(M, "receiver", 0, O, { Pt(-1.5, 3.0), Pt(17.0, 3.0), Pt(17.5, 3.6), Pt(17.5, 8.9), Pt(16.5, 10.2), Pt(-0.5, 10.2), Pt(-1.5, 9.4) }, 3.7, 0.3);
			Block(M, "ejection port", 2, At(0.0, 1.88, 0.0), 6.0, 6.2, 12.5, 9.0, 0.05, 0.02);
			Block(M, "loading port", 2, O, 4.0, 2.95, 14.0, 3.05, 2.4, 0.02);
			Lathe(M, "barrel", 2, At(0.0, 0.0, 8.6), { Pt(16.5, 0.0), Pt(16.5, 1.3), Pt(17.6, 1.3), Pt(17.6, 1.22), Pt(69.5, 1.18), Pt(70.0, 1.18), Pt(70.0, 0.95, true),
				Pt(66.0, 0.95, true), Pt(66.0, 0.0) }, 28, 0.06);
			Block(M, "rib", 2, O, 17.5, 9.75, 69.0, 10.2, 0.7, 0.08);
			Lathe(M, "bead", 2, At(0.0, 0.0, 10.45), BallProfile(69.3, 0.22, 8), 12, 0.0);
			Lathe(M, "magazine tube", 2, At(0.0, 0.0, 5.4), { Pt(17.0, 0.0), Pt(17.0, 1.15), Pt(55.0, 1.15), Pt(55.0, 1.25), Pt(56.6, 1.25), Pt(57.0, 1.0), Pt(57.2, 0.4), Pt(57.2, 0.0) }, 24, 0.06);
			Block(M, "barrel clamp", 2, O, 53.4, 4.0, 54.8, 10.0, 2.7, 0.3);
			{
				std::vector<FP> Pump = { Pt(27.0, 0.0), Pt(27.0, 1.7), Pt(27.6, 2.2) };
				for (int i = 0; i < 8; ++i)
				{
					const double X = 29.0 + 2.0 * double(i);
					Pump.push_back(Pt(X, 2.2)); Pump.push_back(Pt(X + 0.15, 1.95)); Pump.push_back(Pt(X + 0.55, 1.95)); Pump.push_back(Pt(X + 0.7, 2.2));
				}
				Pump.push_back(Pt(46.4, 2.2)); Pump.push_back(Pt(47.0, 1.7)); Pump.push_back(Pt(47.0, 0.0));
				Lathe(M, "pump", 0, Scaled(At(0.0, 0.0, 5.4), 1.0, 1.05), Pump, 28, 0.08);
			}
			Slab(M, "stock", 0, O, { Pt(-1.6, 9.6), Pt(-6.5, 8.9), Pt(-20.0, 7.7), Pt(-36.5, 6.6), Pt(-37.3, 6.1), Pt(-37.3, -4.2), Pt(-36.2, -4.6), Pt(-22.0, -1.9),
				Pt(-12.0, 0.2), Pt(-6.6, 0.0), Pt(-5.6, -1.6), Pt(-5.0, -6.2), Pt(-4.4, -7.0), Pt(-1.6, -7.0), Pt(-0.6, -6.3), Pt(0.6, -1.2), Pt(1.4, 1.6), Pt(1.6, 3.0) }, 3.9, 0.85);
			Slab(M, "butt pad", 1, O, { Pt(-38.8, 6.4), Pt(-37.2, 6.3), Pt(-37.2, -4.3), Pt(-38.8, -4.5) }, 4.1, 0.4);
			Slab(M, "trigger guard", 1, O, Loop({ Pt(9.0, 3.1), Pt(8.8, 1.6), Pt(7.8, 0.7), Pt(3.6, 0.7), Pt(2.2, 1.6), Pt(1.9, 3.1) },
				{ Pt(8.2, 3.1), Pt(8.1, 2.0), Pt(7.4, 1.35), Pt(4.0, 1.35), Pt(3.0, 2.0), Pt(2.8, 3.1) }), 1.2, 0.15);
			Slab(M, "trigger", 2, O, { Pt(4.7, 3.0), Pt(5.15, 3.0), Pt(5.35, 2.1), Pt(5.1, 1.5), Pt(4.7, 1.4), Pt(4.9, 2.1) }, 0.55, 0.07);
			Lathe(M, "safety", 2, Across(0.6, 0.0, 3.0, 1.0), { Pt(-1.95, 0.0), Pt(-1.95, 0.32), Pt(1.95, 0.32), Pt(1.95, 0.0) }, 12, 0.05);
		}

		// a wooden heat guard round a launcher's tube from X0 to X1: grooved, a steel band at each end
		inline void HeatGuard(FModel& M, const FPlace& Axis, double X0, double X1)
		{
			std::vector<FP> Wood = { Pt(X0, 0.0), Pt(X0, 2.5), Pt(X0 + 0.5, 3.0) };
			for (double G = X0 + 4.0; G < X1 - 3.0; G += 4.5)
			{
				Wood.push_back(Pt(G, 3.0)); Wood.push_back(Pt(G + 0.1, 2.8)); Wood.push_back(Pt(G + 0.4, 2.8)); Wood.push_back(Pt(G + 0.5, 3.0));
			}
			Wood.push_back(Pt(X1 - 0.5, 3.0)); Wood.push_back(Pt(X1, 2.5)); Wood.push_back(Pt(X1, 0.0));
			Lathe(M, "heat guard", 1, Axis, Wood, 36, 0.1);
			for (double C : { X0, X1 }) Lathe(M, "band", 4, Axis, { Pt(C - 0.4, 0.0), Pt(C - 0.4, 3.2), Pt(C + 0.4, 3.2), Pt(C + 0.4, 0.0) }, 36, 0.1);
		}

		// 4: a rocket launcher, woodland camouflage, wooden heat guards and a sand-coloured rocket
		inline void Launcher(FModel& M)
		{
			M.Skin = "Woodland"; M.Paints = LauncherPaints; M.NumPaints = Count(LauncherPaints);
			M.bGun = true; M.Muzzle = Vec(50.0, 0.0, 11.0);
			const FPlace O = At(0.0, 0.0, 0.0);
			const FPlace Axis = At(0.0, 0.0, 11.0);
			Lathe(M, "tube", 0, Axis, { Pt(-44.0, 0.0), Pt(-44.0, 2.25), Pt(46.5, 2.25), Pt(46.5, 2.55), Pt(49.8, 2.55), Pt(50.0, 2.4), Pt(50.0, 2.05, true),
				Pt(44.0, 2.05, true), Pt(44.0, 0.0) }, 36, 0.08);
			Lathe(M, "blast cone", 4, Axis, { Pt(-50.0, 0.0, true), Pt(-50.0, 2.3, true), Pt(-56.0, 3.2, true), Pt(-62.4, 4.2), Pt(-62.4, 4.6), Pt(-62.0, 4.6), Pt(-61.0, 4.4),
				Pt(-56.0, 3.6), Pt(-49.0, 2.9), Pt(-47.0, 2.4), Pt(-44.5, 2.4), Pt(-44.5, 0.0) }, 36, 0.1);
			Lathe(M, "rear ring", 4, Axis, { Pt(-45.0, 0.0), Pt(-45.0, 2.65), Pt(-43.5, 2.65), Pt(-43.5, 0.0) }, 36, 0.12);
			// the wooden heat guards, grooved, with a steel band at each end
			HeatGuard(M, Axis, 3.0, 20.0);
			HeatGuard(M, Axis, -26.0, -8.0);
			// the trigger grip, its housing and guard, and the rear grip
			Slab(M, "trigger housing", 3, O, { Pt(-3.4, 5.0), Pt(5.6, 5.0), Pt(6.4, 6.0), Pt(6.4, 8.9), Pt(-4.2, 8.9), Pt(-4.2, 6.0) }, 2.4, 0.25);
			Slab(M, "grip", 3, O, GripOutline(-0.4, 4.6, 10.0, 12.0, 3.4, 0.25), 2.9, 0.35);
			Slab(M, "trigger guard", 3, O, Loop({ Pt(5.6, 5.1), Pt(5.5, 3.4), Pt(4.6, 2.5), Pt(2.4, 2.4), Pt(1.3, 3.0) },
				{ Pt(4.95, 5.1), Pt(4.9, 3.6), Pt(4.3, 3.1), Pt(2.6, 3.05), Pt(1.6, 3.6) }), 0.9, 0.12);
			Slab(M, "trigger", 4, O, { Pt(2.9, 5.0), Pt(3.35, 5.0), Pt(3.5, 4.1), Pt(3.25, 3.5), Pt(2.9, 3.45), Pt(3.05, 4.1) }, 0.5, 0.07);
			Block(M, "rear grip mount", 3, O, -21.0, 6.6, -16.4, 8.9, 2.2, 0.2);
			Slab(M, "rear grip", 3, O, GripOutline(-18.6, 7.0, 8.0, 12.0, 3.2, 0.2), 2.8, 0.35);
			// iron sights and an optic on the left
			Lathe(M, "sight ring", 4, Axis, { Pt(33.2, 0.0), Pt(33.2, 2.45), Pt(34.8, 2.45), Pt(34.8, 0.0) }, 36, 0.1);
			Slab(M, "front sight", 3, O, { Pt(33.4, 13.2), Pt(34.6, 13.2), Pt(34.3, 16.2), Pt(33.7, 16.2) }, 0.5, 0.08);
			Slab(M, "rear sight", 3, O, { Pt(3.0, 13.6), Pt(6.0, 13.6), Pt(5.6, 15.4), Pt(3.4, 15.4) }, 1.6, 0.12);
			Block(M, "optic mount", 3, At(0.0, -3.4, 0.0), -6.0, 9.0, 6.0, 13.5, 0.6, 0.1);
			Block(M, "optic arm", 3, At(0.0, -4.5, 0.0), -3.0, 11.6, 3.0, 13.4, 1.8, 0.15);
			Lathe(M, "optic", 3, At(0.0, -5.6, 14.2), { Pt(-6.5, 0.0), Pt(-6.5, 1.3), Pt(-6.0, 1.6), Pt(-2.5, 1.6), Pt(-2.0, 1.35), Pt(4.5, 1.35), Pt(5.0, 1.7), Pt(8.0, 1.7),
				Pt(8.0, 1.4, true), Pt(7.6, 1.4, true), Pt(7.6, 0.0) }, 24, 0.08);
			Lathe(M, "eye cup", 3, At(0.0, -5.6, 14.2), { Pt(-9.0, 0.0), Pt(-9.0, 1.45, true), Pt(-8.6, 1.45), Pt(-6.5, 1.3), Pt(-6.5, 0.0) }, 24, 0.1);
			// the rocket (gone once fired, back when reloaded): its motor in the tube, the warhead and its fuse
			Lathe(M, "rocket motor", 4, Axis, { Pt(44.0, 0.0), Pt(44.0, 1.95), Pt(56.0, 1.95), Pt(56.0, 0.0) }, 24, 0.05, true);
			Lathe(M, "warhead", 2, Axis, { Pt(55.5, 0.0), Pt(55.5, 2.0), Pt(57.5, 2.4), Pt(60.0, 3.9), Pt(61.0, 4.25), Pt(66.5, 4.25), Pt(67.0, 4.1), Pt(82.0, 1.3),
				Pt(84.0, 0.9), Pt(84.0, 0.0) }, 36, 0.1, true);
			Lathe(M, "fuse", 5, Axis, { Pt(83.8, 0.0), Pt(83.8, 0.65), Pt(86.8, 0.5), Pt(87.6, 0.35), Pt(87.8, 0.0) }, 16, 0.05, true);
		}

		// 5: a knife, patterned steel with a black handle
		inline void Knife(FModel& M)
		{
			M.Skin = "Damascus"; M.Paints = KnifePaints; M.NumPaints = Count(KnifePaints);
			M.bGun = false;
			const FPlace O = At(0.0, 0.0, 0.0);
			Slab(M, "blade", 0, O, { Pt(6.9, 1.4), Pt(16.5, 1.4), Pt(23.6, 0.25), Pt(23.9, 0.15), Pt(22.6, -0.6), Pt(20.0, -1.15), Pt(16.0, -1.3), Pt(6.9, -1.3) }, 0.5, 0.04, 0.12);
			Block(M, "guard", 2, O, 6.2, -2.4, 7.0, 2.6, 1.6, 0.2);
			std::vector<FP> Handle = { Pt(-4.6, 0.0), Pt(-4.6, 1.0), Pt(-4.2, 1.15) };
			for (int i = 0; i < 7; ++i)
			{
				const double X = -3.6 + 1.2 * double(i);
				Handle.push_back(Pt(X, 1.15)); Handle.push_back(Pt(X + 0.3, 1.32)); Handle.push_back(Pt(X + 0.6, 1.15));
			}
			Handle.push_back(Pt(5.6, 1.2)); Handle.push_back(Pt(6.2, 1.25)); Handle.push_back(Pt(6.2, 0.0));
			Lathe(M, "handle", 1, Scaled(At(0.0, 0.0, 0.05), 0.78, 1.12), Handle, 28, 0.06);
			Lathe(M, "pommel", 2, Scaled(At(0.0, 0.0, 0.05), 0.8, 1.1), { Pt(-5.9, 0.0), Pt(-5.9, 0.9), Pt(-5.6, 1.25), Pt(-4.6, 1.25), Pt(-4.6, 0.0) }, 24, 0.08);
		}
	}

	// The skin of a weapon (its model's first paint), without building the model: for Lyra's models. None for fists.
	inline const FPaint* SkinOf(int Weapon)
	{
		switch (Weapon)
		{
		case 1: return &Designs::PistolPaints[0];
		case 2: return &Designs::SmgPaints[0];
		case 3: return &Designs::ShotgunPaints[0];
		case 4: return &Designs::LauncherPaints[0];
		case 5: return &Designs::KnifePaints[0];
		default: return nullptr;
		}
	}

	// The model of a weapon (1 pistol, 2 submachine gun, 3 shotgun, 4 rocket launcher, 5 knife); empty for any other (0: fists).
	inline FModel ModelOf(int Weapon)
	{
		FModel M;
		switch (Weapon)
		{
		case 1: Designs::Pistol(M); break;
		case 2: Designs::Smg(M); break;
		case 3: Designs::Shotgun(M); break;
		case 4: Designs::Launcher(M); break;
		case 5: Designs::Knife(M); break;
		default: break;
		}
		return M;
	}
}
