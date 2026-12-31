// The game's pages as pictures, without the engine: the same code that draws them in the game (SunsetCityPages.h) with a pen that writes SVG.
//
//   g++ -std=c++17 -O1 unreal/tools/preview_pages.cpp -o preview_pages
//   ./preview_pages <folder for the pages> [the city's streets] [a photograph of it] [a picture to put behind]
//
// The streets are the file City Sample's own are packed in on the machine that has it (they are Epic's, so they are not here); without them the
// map is of a made-up town. Each page is an .svg; open it in a browser that has Roboto, which is what the game writes with.
#include "../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityPages.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

using namespace SunsetPages;

static const int Narrow[95] = { 248, 258, 320, 616, 562, 732, 622, 175, 342, 348, 431, 567, 197, 276, 264, 413, 562, 562, 562, 562, 562, 562, 562, 562, 562, 562, 242, 211, 508, 549, 523, 473, 898, 652, 623, 651, 656, 568, 553, 681, 713, 272, 552, 627, 539, 873, 713, 688, 631, 688, 616, 594, 597, 648, 637, 887, 627, 601, 599, 265, 411, 265, 418, 451, 309, 544, 562, 523, 564, 530, 348, 562, 551, 243, 239, 507, 243, 877, 552, 570, 562, 568, 339, 516, 327, 551, 484, 751, 496, 473, 496, 338, 244, 338, 680 };
static const int Fat[95] = { 249, 271, 318, 592, 574, 739, 658, 161, 350, 351, 454, 545, 246, 394, 290, 371, 574, 574, 574, 574, 574, 574, 574, 574, 574, 574, 282, 263, 510, 574, 516, 498, 896, 672, 638, 654, 650, 562, 549, 682, 706, 292, 559, 636, 541, 875, 706, 689, 645, 689, 641, 616, 620, 659, 653, 875, 635, 619, 607, 277, 421, 277, 438, 445, 330, 535, 562, 521, 563, 540, 358, 571, 560, 265, 260, 534, 265, 866, 561, 564, 562, 564, 366, 514, 338, 560, 506, 734, 509, 503, 509, 330, 252, 330, 648 };

static std::string Colour(FInk C)
{
	char B[80];
	auto V = [](float X) { return int(std::min(1.f, std::max(0.f, X)) * 255.f + 0.5f); };
	std::snprintf(B, sizeof(B), "rgba(%d,%d,%d,%.3f)", V(C.R), V(C.G), V(C.B), double(C.A));
	return B;
}

class FSvg : public IPen
{
public:
	std::ostringstream S;
	const SunsetMap::FPicture* Pic = nullptr;
	std::string PicFile;
	int Clips = 0;

	void Box(float X, float Y, float Wide, float High, float Round, FInk C) override
	{
		S << "<rect x='" << X << "' y='" << Y << "' width='" << Wide << "' height='" << High << "' rx='" << std::min(Round, std::min(Wide, High) * 0.5f) << "' fill='" << Colour(C) << "'/>\n";
	}
	void Rim(float X, float Y, float Wide, float High, float Round, float Thick, FInk C) override
	{
		S << "<rect x='" << X + Thick * 0.5f << "' y='" << Y + Thick * 0.5f << "' width='" << Wide - Thick << "' height='" << High - Thick << "' rx='" << std::min(Round, std::min(Wide, High) * 0.5f) << "' fill='none' stroke='" << Colour(C) << "' stroke-width='" << Thick << "'/>\n";
	}
	void Line(const std::vector<FXy>& P, float Thick, FInk C) override
	{
		if (P.size() < 2) return;
		S << "<polyline points='";
		for (const FXy& Q : P) S << Q.X << ',' << Q.Y << ' ';
		S << "' fill='none' stroke='" << Colour(C) << "' stroke-width='" << Thick << "' stroke-linejoin='round' stroke-linecap='butt'/>\n";
	}
	void Text(const std::string& T, float X, float Y, float Size, bool bBold, FInk C, float Align) override
	{
		S << "<text x='" << X - Align * Long(T, Size, bBold) << "' y='" << Y + 0.342f * Size << "' font-size='" << Size << "' font-weight='" << (bBold ? 700 : 400) << "' fill='" << Colour(C) << "' xml:space='preserve'>";
		for (const char c : T) if (c == '&') S << "&amp;"; else if (c == '<') S << "&lt;"; else S << c;
		S << "</text>\n";
	}
	float Long(const std::string& T, float Size, bool bBold) override
	{
		float L = 0.f;
		for (const char c : T) L += float(c >= 32 && c < 127 ? (bBold ? Fat : Narrow)[c - 32] : 560);
		return L * Size / 1000.f;
	}
	void Map(const FView& V, float Bright) override
	{
		if (!Pic || Pic->W < 1) return;
		const float Rr = SunsetMap::Dot(V.Right, V.Right), Dd = SunsetMap::Dot(V.Down, V.Down), Cx = V.X + V.Wide * 0.5f, Cy = V.Y + V.High * 0.5f;
		const FXy O = { Pic->X0 - V.World.X, Pic->Y0 - V.World.Y };
		S << "<clipPath id='c" << ++Clips << "'><rect x='" << V.X << "' y='" << V.Y << "' width='" << V.Wide << "' height='" << V.High << "' rx='" << V.Round << "'/></clipPath>";
		S << "<g clip-path='url(#c" << Clips << ")'><rect x='" << V.X << "' y='" << V.Y << "' width='" << V.Wide << "' height='" << V.High << "' fill='rgb(20,37,53)'/><image href='" << PicFile << "' width='" << Pic->W << "' height='" << Pic->H << "' opacity='" << Bright << "' transform='matrix("
			<< Pic->Per * V.Right.X / Rr << ' ' << Pic->Per * V.Down.X / Dd << ' ' << Pic->Per * V.Right.Y / Rr << ' ' << Pic->Per * V.Down.Y / Dd << ' ' << Cx + SunsetMap::Dot(O, V.Right) / Rr << ' ' << Cy + SunsetMap::Dot(O, V.Down) / Dd << ")'/></g>\n";
	}
	void Over() override {}

	void Save(const std::string& Path, const std::string& Behind)
	{
		std::ofstream F(Path);
		F << "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 " << W << " 1080' font-family='Roboto, sans-serif'>\n<rect width='" << W << "' height='1080' fill='#3a4048'/>\n";
		if (!Behind.empty()) F << "<image href='" << Behind << "' width='" << W << "' height='1080' preserveAspectRatio='xMidYMid slice'/>\n";
		F << S.str() << "</svg>\n";
		S.str(std::string());
	}
};

static std::vector<uint8_t> File(const char* Path)
{
	std::ifstream F(Path, std::ios::binary);
	return std::vector<uint8_t>((std::istreambuf_iterator<char>(F)), std::istreambuf_iterator<char>());
}

// A made-up town: a grid of streets, all two-way.
static void MadeUp(SunsetMap::FCity& C)
{
	const int Nx = 7, Ny = 5;
	const float Step = 12000.f, Half = 700.f;
	auto At = [&](int x, int y) { return FXy{ float(x) * Step - 40000.f, float(y) * Step - 25000.f }; };
	std::vector<std::vector<int>> In(size_t(Nx * Ny)), Out(size_t(Nx * Ny));
	auto Road = [&](int xa, int ya, int xb, int yb)
	{
		const FXy A = At(xa, ya), B = At(xb, yb), D = SunsetMap::Unit(B - A), N = { -D.Y, D.X };
		SunsetMap::FZone Z;
		const FXy P = A + D * Half, Q = B - D * Half;
		Z.Edge = { P - N * Half, Q - N * Half, Q + N * Half, P + N * Half };
		Z.Lane = int(C.Lanes.size()); Z.Lanes = 2;
		SunsetMap::FLane L;
		L.Zone = int(C.Zones.size());
		L.From = P + N * (Half * 0.5f); L.To = Q + N * (Half * 0.5f);
		In[size_t(yb * Nx + xb)].push_back(int(C.Lanes.size())); Out[size_t(ya * Nx + xa)].push_back(int(C.Lanes.size()));
		C.Lanes.push_back(L);
		L.From = Q - N * (Half * 0.5f); L.To = P - N * (Half * 0.5f);
		In[size_t(ya * Nx + xa)].push_back(int(C.Lanes.size())); Out[size_t(yb * Nx + xb)].push_back(int(C.Lanes.size()));
		C.Lanes.push_back(L);
		C.Zones.push_back(Z);
	};
	for (int y = 0; y < Ny; ++y) for (int x = 0; x < Nx; ++x) { if (x + 1 < Nx) Road(x, y, x + 1, y); if (y + 1 < Ny) Road(x, y, x, y + 1); }
	for (int y = 0; y < Ny; ++y) for (int x = 0; x < Nx; ++x)
	{
		SunsetMap::FZone Z;
		Z.Kind = SunsetMap::Junction;
		const FXy O = At(x, y);
		Z.Edge = { O + FXy{ -Half, -Half }, O + FXy{ Half, -Half }, O + FXy{ Half, Half }, O + FXy{ -Half, Half } };
		Z.Lane = int(C.Lanes.size());
		for (const int i : In[size_t(y * Nx + x)]) for (const int o : Out[size_t(y * Nx + x)])
		{
			if (C.Lanes[size_t(i)].Zone == C.Lanes[size_t(o)].Zone) continue;
			SunsetMap::FLane L;
			L.Zone = int(C.Zones.size());
			L.From = C.Lanes[size_t(i)].To; L.To = C.Lanes[size_t(o)].From;
			L.Next.push_back(o);
			C.Lanes[size_t(i)].Next.push_back(int(C.Lanes.size()));
			C.Lanes.push_back(L);
			++Z.Lanes;
		}
		C.Zones.push_back(Z);
	}
}

static bool Streets(const char* Path, SunsetMap::FCity& C)
{
	const std::vector<uint8_t> B = File(Path);
	size_t At = 0;
	auto U16 = [&]() { uint16_t V = 0; if (At + 2 <= B.size()) std::memcpy(&V, &B[At], 2); At += 2; return int(V); };
	auto U32 = [&]() { uint32_t V = 0; if (At + 4 <= B.size()) std::memcpy(&V, &B[At], 4); At += 4; return V; };
	if (B.size() < 12) return false;
	const size_t Nz = U32(), Nl = U32();
	U32();
	struct FRaw { uint32_t Tags = 0; SunsetMap::FZone Z; };
	std::vector<FRaw> Zs(Nz);
	for (FRaw& R : Zs)
	{
		R.Tags = U32();
		const int N = U16();
		R.Z.Lanes = U16();
		R.Z.Lane = int(U32());
		for (int i = 0; i < N; ++i) { const float X = float(U16()) * 5.f - 100000.f, Y = float(U16()) * 5.f - 100000.f; R.Z.Z += (float(U16()) * 5.f - 1000.f) / float(N); R.Z.Edge.push_back({ X, Y }); }
	}
	std::vector<SunsetMap::FLane> Ls(Nl);
	for (SunsetMap::FLane& L : Ls)
	{
		U32(); U16();
		const int N = U16(), K = U16();
		for (int i = 0; i < N; ++i) { const FXy P = { float(U16()) * 5.f - 100000.f, float(U16()) * 5.f - 100000.f }; U16(); if (i == 0) L.From = P; L.To = P; }
		for (int i = 0; i < K; ++i) { const int D = U16(); if (At < B.size() && B[At] == 1) L.Next.push_back(D); ++At; }
	}
	std::vector<int> New(Nl, -1);
	for (const FRaw& R : Zs)
	{
		if (!(R.Tags >> 1 & 1)) continue;
		SunsetMap::FZone Z = R.Z;
		Z.Kind = (R.Tags >> 5 & 1) || (R.Tags >> 23 & 3) ? SunsetMap::Motorway : (R.Tags >> 4 & 1) ? SunsetMap::Junction : SunsetMap::Street;
		Z.Lane = int(C.Lanes.size());
		for (int i = 0; i < R.Z.Lanes; ++i) { New[size_t(R.Z.Lane + i)] = int(C.Lanes.size()); SunsetMap::FLane L = Ls[size_t(R.Z.Lane + i)]; L.Zone = int(C.Zones.size()); C.Lanes.push_back(L); }
		C.Zones.push_back(Z);
	}
	for (SunsetMap::FLane& L : C.Lanes) { std::vector<int> N; for (const int D : L.Next) if (New[size_t(D)] >= 0) N.push_back(New[size_t(D)]); L.Next = N; }
	return !C.Zones.empty();
}

int main(int argc, char** argv)
{
	const std::string Dir = argc > 1 ? argv[1] : ".";
	SunsetMap::FCity City;
	if (argc < 3 || !Streets(argv[2], City)) MadeUp(City);
	SunsetMap::Link(City);
	SunsetMap::FPhoto Photo;
	if (argc > 3) { Photo.Rgb = File(argv[3]); Photo.W = Photo.H = 2048; Photo.X0 = Photo.Y0 = -102400.f; Photo.Per = 100.f; }
	SunsetMap::FPicture Pic;
	SunsetMap::Paint(City, Photo, 60.f, 19000.f, Pic);
	const std::string Behind = argc > 4 ? argv[4] : "";
	{
		std::ofstream F(Dir + "/map.ppm", std::ios::binary);
		F << "P6\n" << Pic.W << ' ' << Pic.H << "\n255\n";
		for (size_t i = 0; i + 3 < Pic.Bgra.size(); i += 4) F.put(char(Pic.Bgra[i + 2])).put(char(Pic.Bgra[i + 1])).put(char(Pic.Bgra[i]));
	}

	FModel M;
	M.City = &City;
	M.Min = City.Min - FXy{ 14000.f, 14000.f };
	M.Max = City.Max + FXy{ 14000.f, 14000.f };
	M.You = { -29899.f, -101.f };
	M.YouZ = 165.f;
	M.YouYaw = 46.f;
	M.Where = "SUNSET CITY";
	const FInk Money = { 1.f, 0.79f, 0.29f, 1.f }, Blue = { 0.50f, 0.78f, 1.f, 1.f }, Green = { 0.55f, 0.86f, 0.55f, 1.f }, Red = { 1.f, 0.60f, 0.48f, 1.f }, Pale = { 0.86f, 0.88f, 0.91f, 1.f };
	auto Place = [&](const char* Name, int Icon, FInk C, FXy At)
	{
		FPlace P;
		P.Name = Name; P.Icon = Icon; P.C = C; P.At = At; P.bOnMap = true; P.Id = int(M.Places.size());
		SunsetMap::FWay W;
		SunsetMap::FindWay(City, M.You, M.YouZ, At, false, {}, W);
		const float L = (W.Length > 0.f ? W.Length : SunsetMap::Apart(M.You, At)) / 100.f;
		char B[32];
		if (L < 995.f) std::snprintf(B, sizeof(B), "%d m", int(L / 10.f + 0.5f) * 10); else std::snprintf(B, sizeof(B), "%.1f km", double(L) / 1000.0);
		P.Far = B;
		M.Places.push_back(P);
	};
	Place("Bank", IconBank, Money, { -31377.f, 3659.f });
	Place("Jeweller's", IconJewels, Blue, { 10200.f, -8000.f });
	Place("Shop", IconShop, Green, { -22000.f, -14500.f });
	Place("Liquor store", IconBottle, Green, { -28455.f, 2794.f });
	Place("Diner", IconDiner, Red, { -29058.f, -1898.f });
	Place("Boxing gym", IconGym, Red, { -52000.f, 21000.f });
	Place("Office", IconOffice, Pale, { -29296.f, 637.f });
	Place("Garage", IconGarage, Pale, { 21000.f, 18000.f });
	Place("My apartment", IconFlat, Money, { -33087.f, 2820.f });
	Place("Someone's house", IconHouse, Pale, { -27073.f, -1898.f });
	for (const char* T : { "Beach town", "Desert town" }) { FPlace P; P.Name = T; P.Icon = IconTaxi; P.C = Money; P.Far = "$150"; P.Id = 100; M.Places.push_back(P); }
	M.Settings = {
		{ "Picture", "Smooth (like a PS5)", "Looks great and stays at 30 pictures a second or more.", 0, 0 },
		{ "Sound", "", "How loud everything is.", 10, 8 },
		{ "Music in cars", "On", "The radio when you drive.", 0, 0 },
		{ "Look speed", "", "How fast you look around.", 10, 5 },
		{ "Looking up and down", "Normal", "Turned round: push up to look down.", 0, 0 },
		{ "Controller shake", "On", "The controller shakes when you shoot, crash or get hurt.", 0, 0 },
		{ "Put everything back", "", "All of these as they came.", 0, 0 },
	};
	M.OnFoot = { { "Walk", "W A S D", "Left stick" }, { "Look", "Mouse", "Right stick" }, { "Run", "L Shift", "R1" }, { "Jump or climb", "Space", "Cross" }, { "Get in a car", "C", "Cross" },
		{ "Go in, talk, buy", "E", "D-pad up" }, { "Hit or shoot", "Left click", "R2" }, { "Aim", "Right click", "L2" }, { "Reload", "R", "Square" }, { "Weapons", "1 to 5 / Wheel", "D-pad left, right" },
		{ "Grenade", "G", "L1" }, { "Kick", "Q", "Circle" }, { "Duck", "L Ctrl", "R3" }, { "Take a hostage", "T", "D-pad down" } };
	M.InCar = { { "Go", "W", "R2" }, { "Brake, go back", "S", "L2" }, { "Steer", "A D", "Left stick" }, { "Handbrake", "Space", "Circle" }, { "Get out", "C", "Cross" }, { "Radio", "N", "" } };
	M.Always = { { "Map", "M", "Create" }, { "Menu", "Esc", "Options" }, { "Jobs and taxi", "J", "" }, { "Change character", "P", "" } };
	M.TableTitle = "CHANGE THE KEYS";
	M.Table = { { "ON FOOT", "", "", true, false }, { "Hit or shoot", "Left click", "R2" }, { "Aim", "Right click", "L2" }, { "Reload", "R", "Square" }, { "Kick", "Q", "Circle" }, { "Throw a grenade", "G", "L1" },
		{ "Take a hostage, or let go", "T", "D-pad down" }, { "Go in, talk, buy, rob", "E", "D-pad up" }, { "Next weapon", "Wheel up", "D-pad right" }, { "Previous weapon", "Wheel down", "D-pad left" }, { "Duck", "L Ctrl", "R3" },
		{ "Jump or climb", "Space", "Cross" }, { "ANY TIME", "", "", true, false }, { "Jobs and taxi", "J", "" }, { "Next radio station", "N", "" }, { "Change character", "P", "" }, { "Mark what you look at", "B", "" },
		{ "Show the controls", "F1 / H", "" }, { "Change the picture", "F10 / 9", "" }, { "", "", "", true, false }, { "Put all the keys back as they came", "", "" } };
	M.TableRow = 5;
	M.Title = "JOBS AND TAXI";
	M.Foot = "You have $12,450";
	M.List = { { "Two hold-ups", "Hold up two places and get away", "$3,000" }, { "Shake them off", "Get the police after you, then lose them", "$4,000" }, { "The mark", "Someone has to go: find them", "$5,000" },
		{ "Fast delivery", "Take a parcel across town before the time is up", "$2,500" }, { "Taxi to Palmera Key", "The beach, the pier and the boardwalk", "$150" }, { "Taxi to Coyote Wells", "A desert town with a motel and a gas station", "not set up yet", true }, { "Close", "", "" } };
	M.Message = "";

	FSvg P;
	P.Pic = &Pic;
	P.PicFile = "map.png";
	std::vector<FDo> Do;
	FPress None;
	for (int Wide = 0; Wide < 2; ++Wide)
	{
		P.W = Wide ? 2580.f : 1920.f;
		const std::string E = Wide ? "_wide.svg" : ".svg";
		FPages G;
		G.Open(Pause, M);
		G.Row = 1;
		G.Draw(P, M); P.Save(Dir + "/pause" + E, Behind);
		G.Open(Settings, M, Pause);
		G.Draw(P, M); P.Save(Dir + "/settings" + E, Behind);
		G.Open(Controls, M, Pause);
		G.Draw(P, M); P.Save(Dir + "/controls" + E, Behind);
		G.Page = Keys;
		G.Draw(P, M); P.Save(Dir + "/keys" + E, Behind);
		G.Open(List, M);
		G.Row = 1;
		G.Draw(P, M); P.Save(Dir + "/list" + E, Behind);
		// the map: a place near by, one far away, and with a way under way
		auto Run = [&](int Row, const char* Name)
		{
			G.Open(Map, M, Pause);
			G.Draw(P, M); P.S.str(std::string());
			G.Row = Row;
			FPress Go;
			for (int i = 0; i < 90; ++i) G.Tick(Go, M, 0.05f, Do);
			G.Draw(P, M); P.Save(Dir + "/" + Name + E, Behind);
		};
		Run(0, "map_bank");
		Run(5, "map_gym");
		Run(10, "map_all");
		M.bWay = true;
		M.WayTo = { 21000.f, 18000.f };
		M.bPad = true;
		Run(0, "map_way");
		M.bWay = false;
		M.bPad = false;
	}
	// the round map, on foot and in a car
	for (int i = 0; i < 2; ++i)
	{
		P.W = 1920.f;
		SunsetMap::FWay Way;
		const FXy To = i ? FXy{ 21000.f, 18000.f } : FXy{ -31377.f, 3659.f };
		SunsetMap::FindWay(City, M.You, 165.f, To, i == 1, {}, Way);
		FRound R;
		R.X = 48.f + 128.f; R.Y = 1080.f - 40.f - 128.f; R.R = 124.f;
		R.You = M.You; R.Up = i ? 0.f : 30.f; R.YouYaw = i ? 0.f : 46.f; R.Range = i ? 24000.f : 11000.f;
		R.bWay = true; R.WayTo = To; R.Way = &Way;
		auto Mark = [&](FXy At, int Icon, FInk C, float S, bool bKeep) { FMark K; K.At = At; K.Icon = Icon; K.C = C; K.R = S; K.bKeep = bKeep; R.Marks.push_back(K); };
		for (const FPlace& L : M.Places) if (L.bOnMap) Mark(L.At, L.Icon, L.C, 10.f, L.Icon == IconBank);
		Mark({ -24000.f, 1500.f }, NoIcon, { 0.35f, 0.55f, 1.f, 1.f }, 6.f, true);
		DrawRound(P, R);
		P.Save(Dir + (i ? "/round_car.svg" : "/round.svg"), Behind);
	}
	return 0;
}
