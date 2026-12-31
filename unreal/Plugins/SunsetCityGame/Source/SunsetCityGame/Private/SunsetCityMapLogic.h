// The map: the city's streets, as its own traffic knows them, painted as one picture, and the way from one place to another along them. Plain
// C++, so that it can be tried without the engine (unreal/Tests/cpp/map_test.cpp); SunsetCityMap.cpp gives it the streets and shows the picture.
//
//   A zone is a stretch of road between two junctions, or a junction: its outline, and the lanes in it. A stretch's outline goes along its left
//   edge and back along its right one.
//   On the map the world's X goes to the right and its Y down (the way a map is read from above: nothing is mirrored).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

namespace SunsetMap
{
	struct FXy { float X = 0.f, Y = 0.f; };
	inline FXy operator+(FXy A, FXy B) { return { A.X + B.X, A.Y + B.Y }; }
	inline FXy operator-(FXy A, FXy B) { return { A.X - B.X, A.Y - B.Y }; }
	inline FXy operator*(FXy A, float S) { return { A.X * S, A.Y * S }; }
	inline float Dot(FXy A, FXy B) { return A.X * B.X + A.Y * B.Y; }
	inline float Cross(FXy A, FXy B) { return A.X * B.Y - A.Y * B.X; }
	inline float Long(FXy A) { return std::sqrt(Dot(A, A)); }
	inline float Apart(FXy A, FXy B) { return Long(A - B); }
	inline FXy Unit(FXy A) { const float L = Long(A); return L > 1.0e-4f ? A * (1.f / L) : FXy{ 1.f, 0.f }; }
	// How far P is from the line A to B, and how far along it (0 to 1) the nearest point is.
	inline float ToLine(FXy P, FXy A, FXy B, float* Share = nullptr)
	{
		const FXy D = B - A;
		const float LL = Dot(D, D), T = LL > 1.0e-4f ? std::min(1.f, std::max(0.f, Dot(P - A, D) / LL)) : 0.f;
		if (Share) *Share = T;
		return Apart(P, A + D * T);
	}

	enum EKind : int { Street, Junction, Motorway };

	struct FZone { int Kind = Street; float Z = 0.f; std::vector<FXy> Edge; int Lane = 0, Lanes = 0; };          // (its lanes: Lane, Lane + 1...)
	struct FLane { int Zone = 0; FXy From, To; std::vector<int> Next; };                                          // (Next: the lanes it leads into)

	struct FRoad { int Zone = 0; bool bMotorway = false; bool bGoes[2] = { false, false }; float Z = 0.f, Half = 0.f, Length = 0.f; std::vector<FXy> Mid; };
	struct FArc { int To = 0; float Cost = 0.f; };          // (To: a road's number twice over, plus 1 when it is gone along backwards)

	struct FCity
	{
		std::vector<FZone> Zones;
		std::vector<FLane> Lanes;
		// made by Link():
		std::vector<FRoad> Roads;
		std::vector<std::vector<FArc>> Drive, Walk;          // (what each way along each road leads into, for cars, and on foot)
		FXy Min, Max;
		bool bAny = false;
	};

	namespace Detail
	{
		inline int Root(std::vector<int>& Of, int i) { while (Of[size_t(i)] != i) { Of[size_t(i)] = Of[size_t(Of[size_t(i)])]; i = Of[size_t(i)]; } return i; }
	}

	// The roads and what leads into what, from the zones and their lanes.
	inline void Link(FCity& C)
	{
		C.Roads.clear();
		C.bAny = false;
		std::vector<int> RoadOf(C.Zones.size(), -1), WayOf(C.Lanes.size(), 0);
		for (size_t z = 0; z < C.Zones.size(); ++z)
		{
			const FZone& Z = C.Zones[z];
			for (const FXy& P : Z.Edge)
			{
				if (!C.bAny) { C.Min = C.Max = P; C.bAny = true; }
				C.Min = { std::min(C.Min.X, P.X), std::min(C.Min.Y, P.Y) };
				C.Max = { std::max(C.Max.X, P.X), std::max(C.Max.Y, P.Y) };
			}
			const size_t n = Z.Edge.size();
			if (Z.Kind == Junction || n < 4 || n % 2 != 0 || Z.Lanes < 1) continue;
			// (a stretch of road: every lane goes from one end of the outline to the other)
			const FXy S0 = Z.Edge[0], S1 = Z.Edge[n - 1], E0 = Z.Edge[n / 2 - 1], E1 = Z.Edge[n / 2];
			FRoad R;
			bool bRoad = true;
			for (int l = Z.Lane; l < Z.Lane + Z.Lanes && bRoad; ++l)
			{
				const FLane& L = C.Lanes[size_t(l)];
				const bool bAlong = ToLine(L.From, S0, S1) < 80.f && ToLine(L.To, E0, E1) < 80.f, bBack = ToLine(L.From, E0, E1) < 80.f && ToLine(L.To, S0, S1) < 80.f;
				if (!bAlong && !bBack) { bRoad = false; break; }
				WayOf[size_t(l)] = bAlong ? 0 : 1;
				R.bGoes[bAlong ? 0 : 1] = true;
			}
			if (!bRoad) continue;
			R.Zone = int(z);
			R.bMotorway = Z.Kind == Motorway;
			R.Z = Z.Z;
			R.Half = Apart(S0, S1) * 0.5f;
			for (size_t i = 0; i < n / 2; ++i) R.Mid.push_back((Z.Edge[i] + Z.Edge[n - 1 - i]) * 0.5f);
			for (size_t i = 1; i < R.Mid.size(); ++i) R.Length += Apart(R.Mid[i - 1], R.Mid[i]);
			RoadOf[z] = int(C.Roads.size());
			C.Roads.push_back(R);
		}

		const size_t N = C.Roads.size() * 2;
		C.Drive.assign(N, {});
		C.Walk.assign(N, {});
		auto Add = [](std::vector<FArc>& To, int Which, float Cost)
		{
			for (FArc& A : To) if (A.To == Which) { A.Cost = std::min(A.Cost, Cost); return; }
			To.push_back({ Which, Cost });
		};
		// (a road's end: its number twice over, plus 1 for the far one. Going along it you leave by the far end, going back by the near one)
		auto EndAt = [&C](int End) { const FRoad& R = C.Roads[size_t(End / 2)]; return End % 2 ? R.Mid.back() : R.Mid.front(); };
		std::vector<int> Meets(N);
		for (size_t i = 0; i < N; ++i) Meets[i] = int(i);
		for (size_t z = 0; z < C.Zones.size(); ++z)
		{
			const int A = RoadOf[z];
			if (A < 0) continue;
			for (int l = C.Zones[z].Lane; l < C.Zones[z].Lane + C.Zones[z].Lanes; ++l)
			{
				const int Leaves = A * 2 + WayOf[size_t(l)], Out = A * 2 + 1 - WayOf[size_t(l)];
				std::vector<std::pair<int, int>> Look;          // (a lane, and how many lanes across the junction)
				for (int M : C.Lanes[size_t(l)].Next) Look.push_back({ M, 0 });
				for (size_t i = 0; i < Look.size() && i < 400; ++i)
				{
					const int M = Look[i].first, Zone = C.Lanes[size_t(M)].Zone, B = RoadOf[size_t(Zone)];
					if (B >= 0)
					{
						if (B == A) continue;
						const int Enters = B * 2 + WayOf[size_t(M)], In = B * 2 + WayOf[size_t(M)];          // (in at the near end when going along it)
						Add(C.Drive[size_t(Leaves)], Enters, Apart(EndAt(Out), EndAt(In)));
						if (!C.Roads[size_t(A)].bMotorway && !C.Roads[size_t(B)].bMotorway) Meets[size_t(Detail::Root(Meets, Out))] = Detail::Root(Meets, In);
					}
					else if (Look[i].second < 6) for (int Far : C.Lanes[size_t(M)].Next) Look.push_back({ Far, Look[i].second + 1 });
				}
			}
		}
		// on foot: out of one road and into any other that meets it there, whichever way its cars go
		std::vector<std::vector<int>> At(N);
		for (size_t i = 0; i < N; ++i) At[size_t(Detail::Root(Meets, int(i)))].push_back(int(i));
		for (const std::vector<int>& Ends : At)
			for (int Out : Ends)
				for (int In : Ends)
					if (Out / 2 != In / 2) Add(C.Walk[size_t((Out / 2) * 2 + (Out % 2 ? 0 : 1))], In, Apart(EndAt(Out), EndAt(In)));
	}

	// ------------------------------------------------------------------------------------------------------------------------ the way

	struct FSpot { int Road = -1; float At = 0.f, Away = 0.f; FXy Point; };          // (At: how far along the road)

	// The nearest road. Height counts too when it is known (Z over -1e8): a motorway over a street is another road.
	inline FSpot NearRoad(const FCity& C, FXy P, float Z, bool bMotorways)
	{
		FSpot Best;
		Best.Away = 1.0e12f;
		for (size_t r = 0; r < C.Roads.size(); ++r)
		{
			const FRoad& R = C.Roads[r];
			if (R.bMotorway && !bMotorways) continue;
			const float Up = Z > -1.0e8f ? std::max(0.f, std::fabs(R.Z - Z) - 300.f) * 3.f : 0.f;
			float At = 0.f;
			for (size_t i = 1; i < R.Mid.size(); ++i)
			{
				float T = 0.f;
				const float D = std::max(0.f, ToLine(P, R.Mid[i - 1], R.Mid[i], &T) - R.Half) + Up, L = Apart(R.Mid[i - 1], R.Mid[i]);
				if (D < Best.Away) { Best.Away = D; Best.Road = int(r); Best.At = At + L * T; Best.Point = R.Mid[i - 1] + (R.Mid[i] - R.Mid[i - 1]) * T; }
				At += L;
			}
		}
		return Best;
	}

	// The part of a road's middle between two distances along it (backwards when To is less than From).
	inline void Part(const FRoad& R, float From, float To, std::vector<FXy>& Out)
	{
		const bool bBack = To < From;
		const float A = std::min(From, To), B = std::max(From, To);
		std::vector<FXy> P;
		float At = 0.f;
		for (size_t i = 1; i < R.Mid.size(); ++i)
		{
			const float L = Apart(R.Mid[i - 1], R.Mid[i]);
			if (L < 1.0e-3f) continue;
			const float S = std::max(A, At), E = std::min(B, At + L);
			if (S <= E)
			{
				if (P.empty()) P.push_back(R.Mid[i - 1] + (R.Mid[i] - R.Mid[i - 1]) * ((S - At) / L));
				P.push_back(R.Mid[i - 1] + (R.Mid[i] - R.Mid[i - 1]) * ((E - At) / L));
			}
			At += L;
		}
		if (bBack) std::reverse(P.begin(), P.end());
		Out = std::move(P);
	}

	struct FWay { std::vector<FXy> Line; float Length = 0.f; };          // (from where you are, along the streets, to the place itself)

	inline void Join(std::vector<FXy>& Line, const std::vector<FXy>& More)
	{
		if (More.empty()) return;
		if (Line.size() > 1 && More.size() > 1)
		{
			// round the corner: a curve that leaves one road straight on and comes into the other the same way
			const FXy P = Line.back(), Q = More.front(), U = Unit(P - Line[Line.size() - 2]), V = Unit(More[1] - Q);
			const float D = Apart(P, Q), X = Cross(U, V);
			if (D > 100.f && std::fabs(X) > 0.15f)
			{
				const float A = Cross(Q - P, V) / X, B = Cross(Q - P, U) / X;          // (P + U A = Q + V B)
				if (A > 0.f && B < 0.f && A < 3.f * D && B > -3.f * D)
				{
					const FXy I = P + U * A;
					for (int k = 1; k < 7; ++k) { const float T = float(k) / 7.f, S = 1.f - T; Line.push_back(P * (S * S) + I * (2.f * S * T) + Q * (T * T)); }
				}
			}
		}
		for (const FXy& P : More) if (Line.empty() || Apart(Line.back(), P) > 20.f) Line.push_back(P);
	}

	// The shortest way by road. bDrive: the way the lanes go; on foot, any way, and straight across to what is close by. Heading: which way you face
	// (nothing: 0, 0), for not being sent back the way you came when it hardly matters. False when there is no way, or no road near.
	inline bool FindWay(const FCity& C, FXy From, float FromZ, FXy To, bool bDrive, FXy Heading, FWay& Out)
	{
		Out = FWay();
		const float Straight = Apart(From, To);
		auto Across = [&]() { Out.Line = { From, To }; Out.Length = Straight; return true; };
		if (!bDrive && Straight < 6000.f) return Across();
		const FSpot A = NearRoad(C, From, FromZ, bDrive), B = NearRoad(C, To, -1.0e9f, false);
		if (A.Road < 0 || B.Road < 0 || A.Away > 60000.f || B.Away > 60000.f) return false;
		if (!bDrive && A.Road == B.Road && Straight < 15000.f) return Across();
		const FRoad& Ra = C.Roads[size_t(A.Road)];
		const FRoad& Rb = C.Roads[size_t(B.Road)];
		const std::vector<std::vector<FArc>>& Arcs = bDrive ? C.Drive : C.Walk;
		const float Far = 1.0e12f;
		std::vector<float> Cost(C.Roads.size() * 2, Far);
		std::vector<int> Came(C.Roads.size() * 2, -1);
		typedef std::pair<float, int> FNext;
		std::priority_queue<FNext, std::vector<FNext>, std::greater<FNext>> Open;
		auto Back = [&](int Way) -> float          // (setting off against the way you face)
		{
			if (Long(Heading) < 0.1f) return 0.f;
			std::vector<FXy> P;
			Part(Ra, A.At, std::min(Ra.Length, std::max(0.f, A.At + (Way ? -500.f : 500.f))), P);
			if (P.size() < 2) return 0.f;
			return Dot(Unit(P.back() - P.front()), Unit(Heading)) < -0.2f ? (bDrive ? 8000.f : 600.f) : 0.f;
		};
		float Best = Far;
		int Last = -1;          // (the way along the last road, or -2 - way: the start's own road all the way)
		for (int w = 0; w < 2; ++w)
		{
			if (bDrive && !Ra.bGoes[w]) continue;
			const int i = A.Road * 2 + w;
			const float Turn = Back(w);
			if (A.Road == B.Road && (w ? B.At <= A.At : B.At >= A.At) && std::fabs(B.At - A.At) + Turn < Best) { Best = std::fabs(B.At - A.At) + Turn; Last = -2 - w; }
			Cost[size_t(i)] = (w ? A.At : Ra.Length - A.At) + Turn;
			Open.push({ Cost[size_t(i)], i });
		}
		int LastFrom = -1;
		while (!Open.empty())
		{
			const FNext Now = Open.top();
			Open.pop();
			if (Now.first >= Best) break;
			if (Now.first > Cost[size_t(Now.second)]) continue;
			for (const FArc& Arc : Arcs[size_t(Now.second)])
			{
				const int Road = Arc.To / 2, w = Arc.To % 2;
				const float Here = Now.first + Arc.Cost;
				if (Road == B.Road)
				{
					const float All = Here + (w ? Rb.Length - B.At : B.At);
					if (All < Best) { Best = All; Last = Arc.To; LastFrom = Now.second; }
				}
				const float On = Here + C.Roads[size_t(Road)].Length;
				if (On < Cost[size_t(Arc.To)]) { Cost[size_t(Arc.To)] = On; Came[size_t(Arc.To)] = Now.second; Open.push({ On, Arc.To }); }
			}
		}
		if (Best >= Far) return false;
		std::vector<FXy> P;
		if (Last <= -2) { Part(Ra, A.At, B.At, P); Join(Out.Line, P); }
		else
		{
			std::vector<int> Through;
			for (int i = LastFrom; i >= 0; i = Came[size_t(i)]) { Through.push_back(i); if (Through.size() > C.Roads.size() * 2) return false; }
			std::reverse(Through.begin(), Through.end());
			for (size_t k = 0; k < Through.size(); ++k)
			{
				const FRoad& R = C.Roads[size_t(Through[k] / 2)];
				const bool bBack = Through[k] % 2 == 1;
				Part(R, k == 0 ? A.At : bBack ? R.Length : 0.f, bBack ? 0.f : R.Length, P);
				Join(Out.Line, P);
			}
			Part(Rb, Last % 2 ? Rb.Length : 0.f, B.At, P);
			Join(Out.Line, P);
		}
		if (Out.Line.empty()) return false;
		if (Apart(From, Out.Line.front()) > 50.f) Out.Line.insert(Out.Line.begin(), From);
		if (Apart(To, Out.Line.back()) > 50.f) Out.Line.push_back(To);
		for (size_t i = 1; i < Out.Line.size(); ++i) Out.Length += Apart(Out.Line[i - 1], Out.Line[i]);
		if (!bDrive && Straight < 15000.f && Out.Length > 2.2f * Straight) return Across();          // (round three corners to a door across the square)
		return true;
	}

	// How far you are from the way (its nearest point: Index, the line's piece, and Point), and how much of it is left from there.
	inline float OnWay(const FWay& W, FXy P, size_t& Index, FXy& Point, float& Left)
	{
		float Best = 1.0e12f;
		Index = 0;
		Point = W.Line.empty() ? P : W.Line.front();
		Left = 0.f;
		if (W.Line.size() == 1) return Apart(P, W.Line[0]);
		for (size_t i = 1; i < W.Line.size(); ++i)
		{
			float T = 0.f;
			const float D = ToLine(P, W.Line[i - 1], W.Line[i], &T);
			if (D < Best) { Best = D; Index = i; Point = W.Line[i - 1] + (W.Line[i] - W.Line[i - 1]) * T; }
		}
		if (Index > 0) Left = Apart(Point, W.Line[Index]);
		for (size_t i = Index + 1; i < W.Line.size(); ++i) Left += Apart(W.Line[i - 1], W.Line[i]);
		return Best;
	}

	// ------------------------------------------------------------------------------------------------------------------------ the picture

	// The city photographed from above, when there is one: red, green, blue for each spot, the first at (X0, Y0), Per centimetres each. White: nothing.
	struct FPhoto { int W = 0, H = 0; float X0 = 0.f, Y0 = 0.f, Per = 100.f; std::vector<uint8_t> Rgb; bool IsSet() const { return W > 1 && H > 1 && Rgb.size() == size_t(W) * size_t(H) * 3; } };

	struct FPicture
	{
		int W = 0, H = 0;
		float X0 = 0.f, Y0 = 0.f, Per = 60.f;          // (where its corner is, and how many centimetres a pixel is)
		std::vector<uint8_t> Bgra;
		FXy Uv(FXy World) const { return { (World.X - X0) / (Per * float(std::max(1, W))), (World.Y - Y0) / (Per * float(std::max(1, H))) }; }
	};

	struct FColour { float R = 0.f, G = 0.f, B = 0.f; };          // (0 to 255, as on the screen)
	const FColour Sea = { 20.f, 37.f, 53.f }, Ground = { 50.f, 55.f, 62.f }, Tar = { 128.f, 136.f, 147.f }, Fast = { 176.f, 160.f, 128.f }, Kerb = { 26.f, 30.f, 36.f };

	// A mask as large as the picture, 0 to 255: shapes and lines are added to it with soft edges, and shapes side by side leave no seam.
	struct FMask
	{
		int W = 0, H = 0;
		std::vector<float> V;
		FMask(int InW, int InH) : W(InW), H(InH), V(size_t(InW) * size_t(InH), 0.f) {}
		// A filled shape (its points in pixels), each pixel by how much of it is covered.
		void Fill(const std::vector<FXy>& P)
		{
			if (P.size() < 3) return;
			float X0 = 1.0e9f, Y0 = 1.0e9f, X1 = -1.0e9f, Y1 = -1.0e9f, Area = 0.f;
			for (size_t i = 0; i < P.size(); ++i)
			{
				X0 = std::min(X0, P[i].X); X1 = std::max(X1, P[i].X); Y0 = std::min(Y0, P[i].Y); Y1 = std::max(Y1, P[i].Y);
				Area += Cross(P[i], P[(i + 1) % P.size()]);
			}
			const int Bx = std::max(0, int(std::floor(X0))), By = std::max(0, int(std::floor(Y0))), Ex = std::min(W, int(std::ceil(X1)) + 1), Ey = std::min(H, int(std::ceil(Y1)) + 1);
			if (Bx >= Ex || By >= Ey || std::fabs(Area) < 1.0e-3f) return;
			const float Sign = Area > 0.f ? 1.f : -1.f;
			const int w = Ex - Bx;
			std::vector<float> Row(size_t(w) + 2);
			for (int y = By; y < Ey; ++y)
			{
				// (each edge adds what it covers to its right: the sum along the row is how much of each pixel is inside)
				std::fill(Row.begin(), Row.end(), 0.f);
				bool bAny = false;
				for (size_t i = 0; i < P.size(); ++i)
				{
					FXy A = P[i], B = P[(i + 1) % P.size()];
					if (A.Y == B.Y) continue;
					const float Dir = (A.Y < B.Y ? -1.f : 1.f) * Sign;
					if (A.Y > B.Y) std::swap(A, B);
					const float Top = std::max(A.Y, float(y)), Bottom = std::min(B.Y, float(y + 1));
					if (Top >= Bottom) continue;
					bAny = true;
					const float Slope = (B.X - A.X) / (B.Y - A.Y);
					float Xa = A.X + (Top - A.Y) * Slope - float(Bx), Xb = A.X + (Bottom - A.Y) * Slope - float(Bx);
					float Ht = (Bottom - Top) * Dir;
					if (Xa > Xb) std::swap(Xa, Xb);
					Xa = std::min(float(w), std::max(0.f, Xa)); Xb = std::min(float(w), std::max(0.f, Xb));
					const int Ia = int(Xa), Ib = std::min(w, int(Xb));
					if (Ia == Ib || Xb - Xa < 1.0e-5f)
					{
						const float Mid = (Xa + Xb) * 0.5f - float(Ia);
						Row[size_t(Ia)] += Ht * (1.f - Mid);
						Row[size_t(Ia) + 1] += Ht * Mid;
					}
					else
					{
						const float Per = Ht / (Xb - Xa);
						for (int x = Ia; x <= Ib; ++x)
						{
							const float L = std::max(Xa, float(x)), R = std::min(Xb, float(x + 1));
							if (R <= L) continue;
							const float Part = Per * (R - L), Mid = (L + R) * 0.5f - float(x);
							Row[size_t(x)] += Part * (1.f - Mid);
							Row[size_t(x) + 1] += Part * Mid;
						}
					}
				}
				if (!bAny) continue;
				float Sum = 0.f;
				float* To = &V[size_t(y) * size_t(W) + size_t(Bx)];
				for (int x = 0; x < w; ++x) { Sum += Row[size_t(x)]; To[x] = std::min(1.f, To[x] + std::max(0.f, std::min(1.f, Sum))); }
			}
		}
		// A thick line with round ends.
		void Line(FXy A, FXy B, float Thick)
		{
			const int Bx = std::max(0, int(std::min(A.X, B.X) - Thick - 1.f)), Ex = std::min(W, int(std::max(A.X, B.X) + Thick + 2.f));
			const int By = std::max(0, int(std::min(A.Y, B.Y) - Thick - 1.f)), Ey = std::min(H, int(std::max(A.Y, B.Y) + Thick + 2.f));
			for (int y = By; y < Ey; ++y)
				for (int x = Bx; x < Ex; ++x)
				{
					const float In = Thick + 0.5f - ToLine({ float(x) + 0.5f, float(y) + 0.5f }, A, B);
					float& To = V[size_t(y) * size_t(W) + size_t(x)];
					if (In > To) To = std::min(1.f, In);
				}
		}
	};

	namespace Detail
	{
		// Each spot the average of the square round it, twice over (a soft blur).
		inline void Soften(std::vector<float>& V, int W, int H, int R)
		{
			std::vector<float> T(V.size());
			for (int Pass = 0; Pass < 2; ++Pass)
			{
				for (int y = 0; y < H; ++y)
				{
					float Sum = 0.f;
					const float* From = &V[size_t(y) * size_t(W)];
					float* To = &T[size_t(y) * size_t(W)];
					for (int x = -R; x <= R; ++x) Sum += From[std::min(W - 1, std::max(0, x))];
					for (int x = 0; x < W; ++x) { To[x] = Sum / float(2 * R + 1); Sum += From[std::min(W - 1, x + R + 1)] - From[std::max(0, x - R)]; }
				}
				std::vector<float> Sum(size_t(W), 0.f);
				for (int y = -R; y <= R; ++y) for (int x = 0; x < W; ++x) Sum[size_t(x)] += T[size_t(std::min(H - 1, std::max(0, y))) * size_t(W) + size_t(x)];
				for (int y = 0; y < H; ++y)
				{
					const float* In = &T[size_t(std::min(H - 1, y + R + 1)) * size_t(W)];
					const float* Gone = &T[size_t(std::max(0, y - R)) * size_t(W)];
					float* To = &V[size_t(y) * size_t(W)];
					for (int x = 0; x < W; ++x) { To[x] = Sum[size_t(x)] / float(2 * R + 1); Sum[size_t(x)] += In[x] - Gone[x]; }
				}
			}
		}

		// How far each spot is from the nearest one that is set (in spots; roughly round).
		inline void Distance(std::vector<float>& D, int W, int H)
		{
			auto Go = [&](int x, int y, int Dx, int Dy, float C)
			{
				const int u = x + Dx, v = y + Dy;
				if (u < 0 || v < 0 || u >= W || v >= H) return;
				float& Here = D[size_t(y) * size_t(W) + size_t(x)];
				Here = std::min(Here, D[size_t(v) * size_t(W) + size_t(u)] + C);
			};
			for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { Go(x, y, -1, 0, 1.f); Go(x, y, 0, -1, 1.f); Go(x, y, -1, -1, 1.4142f); Go(x, y, 1, -1, 1.4142f); Go(x, y, -2, -1, 2.236f); Go(x, y, -1, -2, 2.236f); Go(x, y, 1, -2, 2.236f); Go(x, y, 2, -1, 2.236f); }
			for (int y = H - 1; y >= 0; --y) for (int x = W - 1; x >= 0; --x) { Go(x, y, 1, 0, 1.f); Go(x, y, 0, 1, 1.f); Go(x, y, 1, 1, 1.4142f); Go(x, y, -1, 1, 1.4142f); Go(x, y, 2, 1, 2.236f); Go(x, y, 1, 2, 2.236f); Go(x, y, -1, 2, 2.236f); Go(x, y, -2, 1, 2.236f); }
		}

		inline float Sample(const std::vector<float>& V, int W, int H, float X, float Y)
		{
			X = std::min(float(W) - 1.001f, std::max(0.f, X)); Y = std::min(float(H) - 1.001f, std::max(0.f, Y));
			const int x = int(X), y = int(Y);
			const float U = X - float(x), T = Y - float(y);
			const float* A = &V[size_t(y) * size_t(W) + size_t(x)];
			const float* B = A + W;
			return (A[0] * (1.f - U) + A[1] * U) * (1.f - T) + (B[0] * (1.f - U) + B[1] * U) * T;
		}
	}

	// Which spots of the photograph are land (0 to 1): the sea is the dark water reached from its edges.
	inline std::vector<float> LandOf(const FPhoto& P)
	{
		const size_t N = size_t(P.W) * size_t(P.H);
		std::vector<float> Light(N);
		std::vector<uint8_t> None(N, 0);
		for (size_t i = 0; i < N; ++i)
		{
			const uint8_t* C = &P.Rgb[i * 3];
			None[i] = C[0] > 250 && C[1] > 250 && C[2] > 250;
			Light[i] = None[i] ? 0.f : float(C[0]) * 1.6f + float(C[1]) * 0.6f - float(C[2]) * 0.6f;          // (the water is blue, the tar is not)
		}
		std::vector<float> Soft = Light;
		Detail::Soften(Soft, P.W, P.H, 1);
		std::vector<uint8_t> Water(N, 0);
		std::vector<int> Look;
		auto Try = [&](int x, int y)
		{
			if (x < 0 || y < 0 || x >= P.W || y >= P.H) return;
			const size_t i = size_t(y) * size_t(P.W) + size_t(x);
			if (Water[i] || Soft[i] > 52.f) return;
			Water[i] = 1;
			Look.push_back(int(i));
		};
		for (int x = 0; x < P.W; ++x) { Try(x, 0); Try(x, P.H - 1); }
		for (int y = 0; y < P.H; ++y) { Try(0, y); Try(P.W - 1, y); }
		for (size_t k = 0; k < Look.size(); ++k) { const int x = Look[k] % P.W, y = Look[k] / P.W; Try(x + 1, y); Try(x - 1, y); Try(x, y + 1); Try(x, y - 1); }
		std::vector<float> Land(N);
		for (size_t i = 0; i < N; ++i) Land[i] = Water[i] ? 0.f : 1.f;
		Detail::Soften(Land, P.W, P.H, 1);
		return Land;
	}

	// Without a photograph: the land is everywhere within reach of the streets, with a shore a little way out.
	inline std::vector<float> LandRound(const FMask& Streets, int Step, float Per, int& W, int& H)
	{
		W = (Streets.W + Step - 1) / Step; H = (Streets.H + Step - 1) / Step;
		const size_t N = size_t(W) * size_t(H);
		std::vector<float> D(N, 1.0e6f);
		for (int y = 0; y < Streets.H; ++y) for (int x = 0; x < Streets.W; ++x) if (Streets.V[size_t(y) * size_t(Streets.W) + size_t(x)] > 0.5f) D[size_t(y / Step) * size_t(W) + size_t(x / Step)] = 0.f;
		Detail::Distance(D, W, H);
		const float Reach = 11000.f / (Per * float(Step)), Shore = 2500.f / (Per * float(Step));
		std::vector<float> In(N);          // (how deep in the reach of the streets each spot is)
		for (size_t i = 0; i < N; ++i) In[i] = D[i] > Reach ? 0.f : 1.0e6f;
		Detail::Distance(In, W, H);
		std::vector<float> Land(N);
		for (size_t i = 0; i < N; ++i) Land[i] = std::min(1.f, std::max(0.f, In[i] - (Reach - Shore) + 0.5f));
		Detail::Soften(Land, W, H, 1);
		return Land;
	}

	// The map: sea, land (the photograph under it, quiet and grey), the streets and the motorway over them. Per: how many centimetres a pixel is.
	inline void Paint(const FCity& C, const FPhoto& Photo, float Per, float Round, FPicture& Out)
	{
		Out = FPicture();
		if (!C.bAny) return;
		Out.Per = Per;
		Out.X0 = C.Min.X - Round; Out.Y0 = C.Min.Y - Round;
		Out.W = int((C.Max.X - C.Min.X + 2.f * Round) / Per); Out.H = int((C.Max.Y - C.Min.Y + 2.f * Round) / Per);
		const int W = Out.W, H = Out.H;
		if (W < 8 || H < 8 || W > 16000 || H > 16000) { Out = FPicture(); return; }

		FMask Edge(W, H), Road(W, H), FastEdge(W, H), FastRoad(W, H);
		for (const FZone& Z : C.Zones)
		{
			std::vector<FXy> P;
			for (const FXy& E : Z.Edge) P.push_back({ (E.X - Out.X0) / Per, (E.Y - Out.Y0) / Per });
			const bool bFast = Z.Kind == Motorway;
			FMask& In = bFast ? FastRoad : Road;
			FMask& Rim = bFast ? FastEdge : Edge;
			In.Fill(P);
			Rim.Fill(P);
			// (the lanes' outline is only where the cars drive: the kerbs are further out)
			const float More = (bFast ? 60.f : 190.f) / Per, Dark = More + 150.f / Per;
			for (size_t i = 0; i < P.size(); ++i) { In.Line(P[i], P[(i + 1) % P.size()], More); Rim.Line(P[i], P[(i + 1) % P.size()], Dark); }
		}

		const bool bPhoto = Photo.IsSet();
		int Lw = Photo.W, Lh = Photo.H;
		const int Step = std::max(1, int(400.f / Per));
		const std::vector<float> Land = bPhoto ? LandOf(Photo) : LandRound(Edge, Step, Per, Lw, Lh);
		Out.Bgra.resize(size_t(W) * size_t(H) * 4);
		auto Mix = [](FColour& A, const FColour& B, float T) { A.R += (B.R - A.R) * T; A.G += (B.G - A.G) * T; A.B += (B.B - A.B) * T; };
		for (int y = 0; y < H; ++y)
			for (int x = 0; x < W; ++x)
			{
				const size_t i = size_t(y) * size_t(W) + size_t(x);
				const float Px = Out.X0 + (float(x) + 0.5f) * Per, Py = Out.Y0 + (float(y) + 0.5f) * Per;
				const float Lx = bPhoto ? (Px - Photo.X0) / Photo.Per - 0.5f : (float(x) + 0.5f) / float(Step) - 0.5f, Ly = bPhoto ? (Py - Photo.Y0) / Photo.Per - 0.5f : (float(y) + 0.5f) / float(Step) - 0.5f;
				const bool bOff = Lx < -1.f || Ly < -1.f || Lx > float(Lw) || Ly > float(Lh);
				const float OnLand = std::max(bOff ? 0.f : Detail::Sample(Land, Lw, Lh, Lx, Ly), 0.f);
				const float Dry = std::min(1.f, std::max(0.f, (OnLand - 0.5f) * 3.f + 0.5f));          // (a crisp shore)
				FColour G = Ground;
				if (bPhoto && !bOff && Dry > 0.f)
				{
					const float X = std::min(float(Lw) - 1.001f, std::max(0.f, Lx)), Y = std::min(float(Lh) - 1.001f, std::max(0.f, Ly));
					const int u = int(X), v = int(Y);
					const float s = X - float(u), t = Y - float(v);
					const uint8_t* A = &Photo.Rgb[(size_t(v) * size_t(Photo.W) + size_t(u)) * 3];
					const uint8_t* B = A + size_t(Photo.W) * 3;
					float Rgb[3];
					for (int k = 0; k < 3; ++k) Rgb[k] = (float(A[k]) * (1.f - s) + float(A[k + 3]) * s) * (1.f - t) + (float(B[k]) * (1.f - s) + float(B[k + 3]) * s) * t;
					const float Grey = Rgb[0] * 0.3f + Rgb[1] * 0.59f + Rgb[2] * 0.11f, Lit = 30.f + 0.52f * std::min(190.f, Grey);
					G = { Lit - 1.f + (Rgb[0] - Grey) * 0.45f, Lit + 3.f + (Rgb[1] - Grey) * 0.55f, Lit + 7.f + (Rgb[2] - Grey) * 0.45f };
				}
				FColour Ink = Sea;
				Mix(Ink, { 74.f, 98.f, 116.f }, std::max(0.f, 1.f - std::fabs(OnLand - 0.35f) * 4.f) * 0.55f);          // (the shore line)
				Mix(Ink, G, Dry);
				Mix(Ink, Kerb, Edge.V[i] * 0.75f);
				Mix(Ink, Tar, Road.V[i]);
				Mix(Ink, Kerb, FastEdge.V[i] * 0.9f);
				Mix(Ink, Fast, FastRoad.V[i]);
				uint8_t* To = &Out.Bgra[i * 4];
				auto Byte = [](float V) { return uint8_t(std::min(255.f, std::max(0.f, V + 0.5f))); };
				To[0] = Byte(Ink.B); To[1] = Byte(Ink.G); To[2] = Byte(Ink.R); To[3] = 255;
			}
	}

	// A picture half as wide and half as high, each pixel the average of the four it stands for (for drawing the map small without it flickering).
	inline void Halve(const std::vector<uint8_t>& From, int W, int H, std::vector<uint8_t>& To, int& w, int& h)
	{
		w = std::max(1, W / 2); h = std::max(1, H / 2);
		To.resize(size_t(w) * size_t(h) * 4);
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x)
			{
				const int X = std::min(W - 1, x * 2), Y = std::min(H - 1, y * 2), Xb = std::min(W - 1, X + 1), Yb = std::min(H - 1, Y + 1);
				for (int k = 0; k < 4; ++k)
				{
					const size_t c = size_t(k), w4 = size_t(W);
					const int Sum = int(From[(size_t(Y) * w4 + size_t(X)) * 4 + c]) + int(From[(size_t(Y) * w4 + size_t(Xb)) * 4 + c]) + int(From[(size_t(Yb) * w4 + size_t(X)) * 4 + c]) + int(From[(size_t(Yb) * w4 + size_t(Xb)) * 4 + c]);
					To[(size_t(y) * size_t(w) + size_t(x)) * 4 + c] = uint8_t((Sum + 2) / 4);
				}
			}
	}
}
