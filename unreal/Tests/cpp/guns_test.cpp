// The weapons' meshes and skins (SunsetCityGunMesh.h), checked without Unreal: every part is closed and faces outwards (Unreal draws only a
// triangle's front), each weapon is held by its grip and shoots from the end of its barrel, every weapon has a skin of its own, and the rocket
// launcher is a tube with a rocket in it. With --dump FILE the meshes are written out as JSON (for a picture of them).
#include "../../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityGunMesh.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

using namespace SunsetGunMesh;

static int Failed = 0;
static void Check(bool bOk, const std::string& What)
{
	std::printf("  %s %s\n", bOk ? "ok  " : "FAIL", What.c_str());
	if (!bOk) ++Failed;
}

// how many of a part's triangles a ray from From along Dir goes through (odd: From is inside the part)
static int Crossings(const FModel& M, const FPart& P, const FV& From, const FV& Dir)
{
	const FSection& S = M.Sections[size_t(P.Section)];
	int Hits = 0;
	for (size_t t = P.FirstTri; t < P.FirstTri + P.NumTris; ++t)
	{
		const FV& A = S.Verts[size_t(S.Tris[t * 3])].P;
		const FV& B = S.Verts[size_t(S.Tris[t * 3 + 1])].P;
		const FV& C = S.Verts[size_t(S.Tris[t * 3 + 2])].P;
		const FV E1 = B - A, E2 = C - A, Pv = Cross(Dir, E2);
		const double Det = Dot(E1, Pv);
		if (std::fabs(Det) < 1e-14) continue;
		const double Inv = 1.0 / Det;
		const FV Tv = From - A;
		const double U = Dot(Tv, Pv) * Inv;
		if (U < 0.0 || U > 1.0) continue;
		const FV Qv = Cross(Tv, E1);
		const double V = Dot(Dir, Qv) * Inv;
		if (V < 0.0 || U + V > 1.0) continue;
		if (Dot(E2, Qv) * Inv > 1e-9) ++Hits;
	}
	return Hits;
}
static bool Inside(const FModel& M, const FPart& P, const FV& At)
{
	// (two slightly skewed rays, so that neither runs along an edge; both must agree)
	const int A = Crossings(M, P, At, Unit(Vec(0.0123, 1.0, 0.0371)));
	const int B = Crossings(M, P, At, Unit(Vec(-0.0217, 0.0311, 1.0)));
	return (A % 2 == 1) && (B % 2 == 1);
}

static void Dump(const char* File)
{
	FILE* F = std::fopen(File, "w");
	if (!F) return;
	std::fprintf(F, "{");
	for (int W = 1; W <= 5; ++W)
	{
		const FModel M = ModelOf(W);
		std::fprintf(F, "%s\"%d\":{\"skin\":\"%s\",\"muzzle\":[%.3f,%.3f,%.3f],\"paints\":[", W > 1 ? "," : "", W, M.Skin, M.Muzzle.X, M.Muzzle.Y, M.Muzzle.Z);
		for (int i = 0; i < M.NumPaints; ++i)
		{
			const FPaint& P = M.Paints[i];
			std::fprintf(F, "%s{\"base\":[%g,%g,%g],\"second\":[%g,%g,%g],\"third\":[%g,%g,%g],\"blotch\":%g,\"grain\":%g,\"edge\":%g,\"metal\":%g,\"rough\":%g,\"bare\":[%g,%g,%g],\"bareMetal\":%g,\"wear\":%g}",
				i ? "," : "", double(P.Base.R), double(P.Base.G), double(P.Base.B), double(P.Second.R), double(P.Second.G), double(P.Second.B), double(P.Third.R), double(P.Third.G), double(P.Third.B),
				double(P.Blotch), double(P.Grain), double(P.Edge), double(P.Metal), double(P.Rough), double(P.Bare.R), double(P.Bare.G), double(P.Bare.B), double(P.BareMetal), double(P.Wear));
		}
		std::fprintf(F, "],\"sections\":[");
		for (size_t s = 0; s < M.Sections.size(); ++s)
		{
			const FSection& S = M.Sections[s];
			std::fprintf(F, "%s{\"paint\":%d,\"round\":%s,\"p\":[", s ? "," : "", S.Paint, S.bRound ? "true" : "false");
			for (size_t i = 0; i < S.Verts.size(); ++i) std::fprintf(F, "%s%.3f,%.3f,%.3f", i ? "," : "", S.Verts[i].P.X, S.Verts[i].P.Y, S.Verts[i].P.Z);
			std::fprintf(F, "],\"n\":[");
			for (size_t i = 0; i < S.Verts.size(); ++i) std::fprintf(F, "%s%.3f,%.3f,%.3f", i ? "," : "", S.Verts[i].N.X, S.Verts[i].N.Y, S.Verts[i].N.Z);
			std::fprintf(F, "],\"c\":[");
			for (size_t i = 0; i < S.Verts.size(); ++i) std::fprintf(F, "%s%.2f,%.2f", i ? "," : "", double(S.Verts[i].Worn), double(S.Verts[i].Hollow));
			std::fprintf(F, "],\"t\":[");
			for (size_t i = 0; i < S.Tris.size(); ++i) std::fprintf(F, "%s%d", i ? "," : "", S.Tris[i]);
			std::fprintf(F, "]}");
		}
		std::fprintf(F, "]}");
	}
	std::fprintf(F, "}\n");
	std::fclose(F);
}

int main(int Argc, char** Argv)
{
	if (Argc > 2 && std::strcmp(Argv[1], "--dump") == 0) { Dump(Argv[2]); return 0; }

	const char* Names[] = { "", "pistol", "submachine gun", "shotgun", "rocket launcher", "knife" };
	Check(ModelOf(0).Sections.empty() && ModelOf(6).Sections.empty(), "fists have no model, and there is no weapon 6");
	{
		bool bSame = SkinOf(0) == nullptr && SkinOf(6) == nullptr;
		for (int W = 1; W <= 5; ++W) bSame = bSame && SkinOf(W) == ModelOf(W).Paints;
		Check(bSame, "a Lyra model is given the skin of the weapon's own model (its first paint)");
	}
	for (int W = 1; W <= 5; ++W)
	{
		const FModel M = ModelOf(W);
		const std::string N = Names[W];
		size_t Verts = 0, Tris = 0;
		bool bIndices = true, bNormals = true, bMarks = true, bFacing = true;
		double MinX = 1e9, MaxX = -1e9, MaxSize = 0.0;
		for (const FSection& S : M.Sections)
		{
			Verts += S.Verts.size();
			Tris += S.Tris.size() / 3;
			if (S.Paint < 0 || S.Paint >= M.NumPaints || S.Tris.size() % 3 != 0) bIndices = false;
			for (int I : S.Tris) if (I < 0 || size_t(I) >= S.Verts.size()) bIndices = false;
			for (const FVert& V : S.Verts)
			{
				if (std::fabs(Len(V.N) - 1.0) > 1e-6 || !std::isfinite(V.P.X + V.P.Y + V.P.Z)) bNormals = false;
				if (V.Worn < 0.f || V.Worn > 1.f || V.Hollow < 0.f || V.Hollow > 1.f) bMarks = false;
				if (!S.bRound) { MinX = std::fmin(MinX, V.P.X); MaxX = std::fmax(MaxX, V.P.X); }
				MaxSize = std::fmax(MaxSize, std::fmax(std::fabs(V.P.X), std::fmax(std::fabs(V.P.Y), std::fabs(V.P.Z))));
			}
			// every triangle goes counter-clockwise round the side its corners' normals face
			for (size_t t = 0; t + 2 < S.Tris.size(); t += 3)
			{
				const FVert &A = S.Verts[size_t(S.Tris[t])], &B = S.Verts[size_t(S.Tris[t + 1])], &C = S.Verts[size_t(S.Tris[t + 2])];
				if (Dot(Cross(B.P - A.P, C.P - A.P), A.N + B.N + C.N) < 0.0) bFacing = false;
			}
		}
		Check(M.Parts.size() >= 4 && M.NumPaints >= 2, N + " is built of " + std::to_string(M.Parts.size()) + " parts in " + std::to_string(M.NumPaints) + " paints");
		Check(bIndices && bNormals && bMarks, N + ": its triangles, normals and edge marks are all in order");
		Check(bFacing, N + ": every triangle faces the way its normals do");
		Check(Verts < 60000 && Tris < 60000 && MaxSize < 100.0, N + ": " + std::to_string(Verts) + " corners, " + std::to_string(Tris) + " triangles, within a metre of the hand");

		// each part closed and facing out: just off the middle of its triangles is outside it, just behind is inside
		int Bad = 0;
		std::string BadNames;
		for (const FPart& P : M.Parts)
		{
			const FSection& S = M.Sections[size_t(P.Section)];
			int Wrong = 0, Tried = 0;
			for (size_t t = P.FirstTri; t < P.FirstTri + P.NumTris; t += 1 + P.NumTris / 12)
			{
				const FVert &A = S.Verts[size_t(S.Tris[t * 3])], &B = S.Verts[size_t(S.Tris[t * 3 + 1])], &C = S.Verts[size_t(S.Tris[t * 3 + 2])];
				const FV Face = Cross(B.P - A.P, C.P - A.P);
				if (Len(Face) < 1e-6) continue;
				const FV Mid = (A.P + B.P + C.P) * (1.0 / 3.0), Out = Unit(Face);
				++Tried;
				if (Inside(M, P, Mid + Out * 0.004) || !Inside(M, P, Mid - Out * 0.004)) ++Wrong;
			}
			if (Tried == 0 || Wrong * 4 > Tried) { ++Bad; if (BadNames.size() < 120) BadNames += std::string(" ") + P.Name; }
		}
		Check(Bad == 0, N + ": every part is closed and faces outwards" + (Bad ? " (not:" + BadNames + ")" : std::string()));

		bool bHeld = false;
		for (const FPart& P : M.Parts) if (!M.Sections[size_t(P.Section)].bRound && Inside(M, P, Vec(0.0, 0.0, 0.0))) bHeld = true;
		Check(bHeld, N + ": the hand holds it (a part goes through the middle of the palm)");

		if (M.bGun)
		{
			Check(std::fabs(MaxX - M.Muzzle.X) < 1.0, N + ": a shot leaves from the front of it (" + std::to_string(M.Muzzle.X) + " cm; its front " + std::to_string(MaxX) + ")");
			// just behind the muzzle, in line with it, is the barrel's bore: from there a ray back hits the gun, and the muzzle is open
			bool bBore = false;
			for (const FPart& P : M.Parts)
			{
				if (M.Sections[size_t(P.Section)].bRound) continue;
				if (Crossings(M, P, M.Muzzle + Vec(-0.3, 0.0, 0.0), Unit(Vec(-1.0, 0.0013, 0.0021))) > 0 && !Inside(M, P, M.Muzzle + Vec(-0.3, 0.0, 0.0))) bBore = true;
			}
			Check(bBore, N + ": from the open end of a barrel");
		}
		std::printf("       %s: %s skin, %.0f cm long\n", N.c_str(), M.Skin, MaxX - MinX);
	}

	// every weapon in its own skin: the main paints far enough apart to tell at a glance
	for (int A = 1; A <= 5; ++A)
		for (int B = A + 1; B <= 5; ++B)
		{
			const FModel MA = ModelOf(A), MB = ModelOf(B);
			const FPaint& X = MA.Paints[0];
			const FPaint& Y = MB.Paints[0];
			const double D = std::fabs(double(X.Base.R - Y.Base.R)) + std::fabs(double(X.Base.G - Y.Base.G)) + std::fabs(double(X.Base.B - Y.Base.B))
				+ std::fabs(double(X.Metal - Y.Metal)) + std::fabs(double(X.Blotch > 0.f) - double(Y.Blotch > 0.f)) * 0.3;
			Check(D > 0.25 && std::string(MA.Skin) != MB.Skin, std::string(Names[A]) + " and " + Names[B] + " have different skins");
		}

	// the rocket launcher: a long tube, a rocket in it (shown while loaded) and no other weapon with a part that comes and goes
	const FModel L = ModelOf(4);
	double Tube = 0.0;
	int Rounds = 0;
	for (const FSection& S : L.Sections)
	{
		if (S.bRound) { ++Rounds; continue; }
		double Lo = 1e9, Hi = -1e9;
		for (const FVert& V : S.Verts) { Lo = std::fmin(Lo, V.P.X); Hi = std::fmax(Hi, V.P.X); }
		Tube = std::fmax(Tube, Hi - Lo);
	}
	Check(Tube >= 90.0, "the rocket launcher is a long tube (" + std::to_string(int(Tube)) + " cm)");
	Check(Rounds >= 2, "it has a rocket in its front, shown only while it is loaded");
	for (int W : { 1, 2, 3, 5 })
	{
		bool bRound = false;
		for (const FSection& S : ModelOf(W).Sections) bRound = bRound || S.bRound;
		Check(!bRound, std::string(Names[W]) + " has no part that comes and goes");
	}

	std::printf(Failed ? "  %d FAILED\n" : "  all passed\n", Failed);
	return Failed ? 1 : 0;
}
