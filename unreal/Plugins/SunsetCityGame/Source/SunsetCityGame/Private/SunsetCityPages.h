// The game's pages: the pause menu, the map, the settings, the controls, and the lists (the shop, the phone, PEOPLE); and the round map in the
// corner while you play. What is on them, what the keys, the mouse and the controller do there, and what they look like: plain C++, drawn with
// whatever pen it is given (SunsetCityMenu.cpp: Slate, on the screen; unreal/Tests/cpp/pages_test.cpp: none at all; tools/preview_pages.cpp: a
// picture of each page, to look at without the engine).
//
// Everything here is measured on a screen 1080 high, whatever the real one is; the pen makes it larger or smaller.
#pragma once

#include "SunsetCityMapLogic.h"

#include <cstdlib>
#include <string>

namespace SunsetPages
{
	using SunsetMap::FXy;

	struct FInk { float R = 1.f, G = 1.f, B = 1.f, A = 1.f; };          // (0 to 1, as a screen shows them)
	inline FInk Fade(FInk I, float A) { I.A *= A; return I; }
	const FInk White = { 0.96f, 0.97f, 0.98f, 1.f }, Soft = { 0.74f, 0.78f, 0.83f, 1.f }, Dull = { 0.52f, 0.57f, 0.63f, 1.f }, Gold = { 1.f, 0.79f, 0.29f, 1.f },
		Night = { 0.045f, 0.060f, 0.085f, 1.f }, Ink = { 0.07f, 0.08f, 0.10f, 1.f }, Clear = { 1.f, 1.f, 1.f, 0.f };

	enum EIcon : int { NoIcon, IconBank, IconJewels, IconShop, IconBottle, IconDiner, IconGym, IconOffice, IconGarage, IconFlat, IconHouse, IconTaxi, IconCar, IconTarget,
		IconPin, IconMap, IconGear, IconPad, IconPhone, IconPerson, IconQuit, IconPlay, IconNoWay, IconYou, NumIcons };

	// Each drawn with a few lines on a square 24 wide: M go there, L a line there, Z back to where it began, O a circle (its middle and how wide it reaches).
	inline const char* IconLines(int Which)
	{
		static const char* const I[NumIcons] = {
			"",
			"M3 9.5 L12 4 L21 9.5 Z M5.5 9.5 L5.5 17.5 M9.8 9.5 L9.8 17.5 M14.2 9.5 L14.2 17.5 M18.5 9.5 L18.5 17.5 M4 17.5 L20 17.5 M3 20.5 L21 20.5",
			"M7 5 L17 5 L21 10 L12 20 L3 10 Z M3 10 L21 10 M9 10 L12 20 L15 10 M7 5 L9 10 L12 5 L15 10 L17 5",
			"M2.5 5 L5.5 5 L8.3 15.5 L18 15.5 L20.5 8 L6.4 8 O10 19.2 1.4 O16.6 19.2 1.4",
			"M10 3 L14 3 L14 8 L16.5 11.5 L16.5 21 L7.5 21 L7.5 11.5 L10 8 Z M7.5 14 L16.5 14 M7.5 18 L16.5 18",
			"M5 3 L5 8 L7.5 10 L10 8 L10 3 M7.5 3 L7.5 21 M16.5 21 L16.5 3 L14 8 L14 13 L16.5 13",
			"M2.5 10 L2.5 14 M5 7.5 L5 16.5 M8 6 L8 18 M8 12 L16 12 M16 6 L16 18 M19 7.5 L19 16.5 M21.5 10 L21.5 14",
			"M3.5 8 L20.5 8 L20.5 19 L3.5 19 Z M9 8 L9 5 L15 5 L15 8 M3.5 13 L20.5 13 M12 12 L12 14.5",
			"M3 21 L3 9 L12 4 L21 9 L21 21 M6.5 21 L6.5 12 L17.5 12 L17.5 21 M6.5 15 L17.5 15 M6.5 18 L17.5 18",
			"M6 21 L6 3.5 L18 3.5 L18 21 M3 21 L21 21 M9 7.5 L11 7.5 M13 7.5 L15 7.5 M9 11.5 L11 11.5 M13 11.5 L15 11.5 M9 15.5 L11 15.5 M13 15.5 L15 15.5",
			"M3 12 L12 4 L21 12 M5.5 10 L5.5 20 L18.5 20 L18.5 10 M10 20 L10 14 L14 14 L14 20",
			"M3 16.5 L3 12.5 L6 11.5 L8.5 7.5 L15.5 7.5 L18.5 11.5 L21 12.5 L21 16.5 Z O7.5 17 1.9 O16.5 17 1.9 M9.5 7.5 L9.5 4.5 L14.5 4.5 L14.5 7.5",
			"M3 16.5 L3 12.5 L6 11.5 L8.5 7.5 L15.5 7.5 L18.5 11.5 L21 12.5 L21 16.5 Z O7.5 17 1.9 O16.5 17 1.9 M6 11.5 L18.5 11.5",
			"O12 12 7.5 O12 12 2.5 M12 1.5 L12 6 M12 18 L12 22.5 M1.5 12 L6 12 M18 12 L22.5 12",
			"O12 9 5.5 M7.3 12 L12 21.5 L16.7 12 O12 9 1.7",
			"M3.5 6 L9 4 L15 6 L20.5 4 L20.5 18 L15 20 L9 18 L3.5 20 Z M9 4 L9 18 M15 6 L15 20",
			"O12 12 3 O12 12 6.6 M12 2.5 L12 5.4 M12 18.6 L12 21.5 M2.5 12 L5.4 12 M18.6 12 L21.5 12 M5.3 5.3 L7.3 7.3 M16.7 16.7 L18.7 18.7 M5.3 18.7 L7.3 16.7 M16.7 7.3 L18.7 5.3",
			"M7 7 L17 7 L19.5 9 L21.5 16.5 L19.5 18.5 L17.5 18 L14.5 14.5 L9.5 14.5 L6.5 18 L4.5 18.5 L2.5 16.5 L4.5 9 Z M8 9 L8 12.4 M6.3 10.7 L9.7 10.7 O16 10.7 1.2",
			"M7.5 2.5 L16.5 2.5 L16.5 21.5 L7.5 21.5 Z M7.5 5.5 L16.5 5.5 M7.5 18 L16.5 18 M11.3 19.8 L12.7 19.8",
			"O12 7.5 4 M4.5 21 L6 15.8 L9.5 14 L14.5 14 L18 15.8 L19.5 21",
			"M13 4 L5 4 L5 20 L13 20 M10 12 L21 12 M17 8 L21 12 L17 16",
			"M7 4.5 L19 12 L7 19.5 Z",
			"M5 5 L19 19 M19 5 L5 19",
			"M12 3 L19 20 L12 16 L5 20 Z",
		};
		return Which >= 0 && Which < NumIcons ? I[Which] : "";
	}

	// What part of the map is where on the screen: World is in its middle, Right and Down are how far (in the world) a step of one to the right and one
	// down the screen goes. Round: the corners (half of it: a circle).
	struct FView
	{
		float X = 0.f, Y = 0.f, Wide = 0.f, High = 0.f, Round = 0.f;
		FXy World, Right = { 100.f, 0.f }, Down = { 0.f, 100.f };
		FXy ToScreen(FXy W) const
		{
			const FXy D = W - World;
			return { X + Wide * 0.5f + SunsetMap::Dot(D, Right) / SunsetMap::Dot(Right, Right), Y + High * 0.5f + SunsetMap::Dot(D, Down) / SunsetMap::Dot(Down, Down) };
		}
		FXy ToWorld(FXy S) const { return World + Right * (S.X - X - Wide * 0.5f) + Down * (S.Y - Y - High * 0.5f); }
	};

	class IPen
	{
	public:
		virtual ~IPen() = default;
		float W = 1920.f;          // (how wide the screen is; it is 1080 high)
		virtual void Box(float X, float Y, float Wide, float High, float Round, FInk C) = 0;
		virtual void Rim(float X, float Y, float Wide, float High, float Round, float Thick, FInk C) = 0;
		virtual void Line(const std::vector<FXy>& P, float Thick, FInk C) = 0;
		virtual void Text(const std::string& T, float X, float Y, float Size, bool bBold, FInk C, float Align) = 0;          // (Y: the middle of the line; Align 0 from X on, 0.5 round it, 1 up to it)
		virtual float Long(const std::string& T, float Size, bool bBold) = 0;
		virtual void Map(const FView& V, float Bright) = 0;          // (nothing when there is no picture)
		virtual void Over() = 0;          // (what comes after this goes on top of what came before)
	};

	// ------------------------------------------------------------------------------------------------------------------------ small things

	inline void Icon(IPen& P, int Which, float X, float Y, float Size, FInk C, float Thick = 0.f)
	{
		const char* S = IconLines(Which);
		const float K = Size / 24.f, T = Thick > 0.f ? Thick : std::max(1.5f, Size / 13.f);
		std::vector<FXy> L;
		auto Num = [&S]() { char* E = nullptr; const float V = float(std::strtod(S, &E)); S = E; return V; };
		auto At = [&](float U, float V) { return FXy{ X + (U - 12.f) * K, Y + (V - 12.f) * K }; };
		auto Done = [&]() { if (L.size() > 1) P.Line(L, T, C); L.clear(); };
		while (*S)
		{
			const char Do = *S++;
			if (Do == 'M') { Done(); const float U = Num(), V = Num(); L.push_back(At(U, V)); }
			else if (Do == 'L') { const float U = Num(), V = Num(); L.push_back(At(U, V)); }
			else if (Do == 'Z') { if (!L.empty()) L.push_back(L[0]); }
			else if (Do == 'O')
			{
				Done();
				const float U = Num(), V = Num(), R = Num();
				const int N = R * K > 8.f ? 28 : 16;
				for (int i = 0; i <= N; ++i) { const float A = 6.2831853f * float(i) / float(N); L.push_back(At(U + R * std::cos(A), V + R * std::sin(A))); }
				Done();
			}
		}
		Done();
	}

	// A key or a button as it looks: a cap with its name, or one of the controller's four signs. Returns how wide it is (bDraw false: only that).
	inline float Cap(IPen& P, const std::string& Name, float X, float Y, float Size, bool bDark, bool bDraw = true)
	{
		const FInk Rim = bDark ? FInk{ 0.f, 0.f, 0.f, 0.55f } : FInk{ 1.f, 1.f, 1.f, 0.42f }, Words = bDark ? Ink : White;
		const int Sign = Name == "Cross" ? 1 : Name == "Circle" ? 2 : Name == "Square" ? 3 : Name == "Triangle" ? 4 : Name == "A" ? 5 : Name == "B" ? 6 : Name == "X" ? 7 : Name == "Y" ? 8 : 0;
		const bool bButton = Sign > 0 && Sign < 5;
		const float High = Size * 1.62f;
		if (bButton)
		{
			if (!bDraw) return High;
			static const FInk Colours[5] = { White, { 0.55f, 0.70f, 0.98f, 1.f }, { 0.98f, 0.50f, 0.52f, 1.f }, { 0.93f, 0.62f, 0.86f, 1.f }, { 0.45f, 0.86f, 0.72f, 1.f } };
			P.Box(X, Y - High * 0.5f, High, High, High * 0.5f, { 0.10f, 0.12f, 0.16f, 1.f });
			P.Rim(X, Y - High * 0.5f, High, High, High * 0.5f, 1.5f, Rim);
			P.Over();
			const float Cx = X + High * 0.5f, R = High * 0.23f, T = std::max(1.8f, High * 0.07f);
			const FInk C = Colours[Sign];
			if (Sign == 1) { P.Line({ { Cx - R, Y - R }, { Cx + R, Y + R } }, T, C); P.Line({ { Cx + R, Y - R }, { Cx - R, Y + R } }, T, C); }
			if (Sign == 2) { std::vector<FXy> L; for (int i = 0; i <= 20; ++i) { const float A = 6.2831853f * float(i) / 20.f; L.push_back({ Cx + R * 1.1f * std::cos(A), Y + R * 1.1f * std::sin(A) }); } P.Line(L, T, C); }
			if (Sign == 3) P.Line({ { Cx - R, Y - R }, { Cx + R, Y - R }, { Cx + R, Y + R }, { Cx - R, Y + R }, { Cx - R, Y - R } }, T, C);
			if (Sign == 4) P.Line({ { Cx, Y - R * 1.15f }, { Cx + R * 1.15f, Y + R * 0.8f }, { Cx - R * 1.15f, Y + R * 0.8f }, { Cx, Y - R * 1.15f } }, T, C);
			return High;
		}
		const float Wide = std::max(High, P.Long(Name, Size, true) + Size * 1.1f);
		if (!bDraw) return Wide;
		P.Box(X, Y - High * 0.5f, Wide, High, 6.f, bDark ? FInk{ 0.f, 0.f, 0.f, 0.12f } : FInk{ 1.f, 1.f, 1.f, 0.10f });
		P.Rim(X, Y - High * 0.5f, Wide, High, 6.f, 1.5f, Rim);
		P.Text(Name, X + Wide * 0.5f, Y, Size, true, Words, 0.5f);
		return Wide;
	}

	// Several keys for one thing: "W A S D", or "Left Shift / Right Shift" (names with " / " between them). An empty name draws nothing.
	inline float Caps(IPen& P, const std::string& Names, float X, float Y, float Size, bool bDark, bool bDraw = true)
	{
		float At = X;
		for (size_t i = 0; i < Names.size();)
		{
			size_t E = Names.find(" / ", i);
			if (E == std::string::npos) E = Names.size();
			if (i > 0) At += Size * 0.45f;
			At += Cap(P, Names.substr(i, E - i), At, Y, Size, bDark, bDraw);
			i = E + 3;
		}
		return At - X;
	}

	struct FHint { std::string Key, Words; };

	inline void Hints(IPen& P, const std::vector<FHint>& H, float X, float Y, float Size = 17.f)
	{
		for (const FHint& One : H)
		{
			if (One.Key.empty()) continue;
			X += Caps(P, One.Key, X, Y, Size * 0.86f, false) + 9.f;
			P.Text(One.Words, X, Y, Size, false, Soft, 0.f);
			X += P.Long(One.Words, Size, false) + 26.f;
		}
	}

	// Words over several lines, none longer than Wide. Returns how high they are together.
	inline float Lines(IPen& P, const std::string& T, float X, float Y, float Wide, float Size, FInk C, bool bDraw = true)
	{
		std::string Row;
		float At = Y;
		const float Step = Size * 1.4f;
		auto Put = [&]() { if (!Row.empty()) { if (bDraw) P.Text(Row, X, At + Step * 0.5f, Size, false, C, 0.f); At += Step; Row.clear(); } };
		for (size_t i = 0; i < T.size();)
		{
			size_t E = T.find(' ', i);
			if (E == std::string::npos) E = T.size();
			const std::string Word = T.substr(i, E - i), Try = Row.empty() ? Word : Row + " " + Word;
			if (!Row.empty() && P.Long(Try, Size, false) > Wide) { Put(); Row = Word; } else Row = Try;
			i = E + 1;
		}
		Put();
		return At - Y;
	}

	// ------------------------------------------------------------------------------------------------------------------------ what is on the pages

	struct FPlace
	{
		std::string Name, Own, Far;          // ("Bank", "UNION TRUST", "120 m"; for a taxi, what it costs)
		int Icon = NoIcon;
		FInk C = White;
		FXy At;
		bool bOnMap = false;          // (false: somewhere else altogether, a taxi ride away)
		int Id = 0;
	};
	struct FSetting { std::string Name, Value, About; int Steps = 0, At = 0; };          // (Steps: a bar this long, filled up to At; 0: words)
	struct FKeyLine { std::string What, Key, Pad; };
	struct FTableLine { std::string What, Key, Pad; bool bHead = false; bool bPick = true; };
	struct FListLine { std::string Name, More, Price; bool bDim = false; };

	struct FModel
	{
		// the map
		const SunsetMap::FCity* City = nullptr;
		FXy Min, Max;          // (what of the world the map shows)
		FXy You;
		float YouZ = 0.f, YouYaw = 0.f;          // (YouYaw: degrees, 0 along X, that is to the right)
		bool bDriving = false, bCity = true;
		std::string Where;          // ("SUNSET CITY", or the town's name)
		std::vector<FPlace> Places;
		bool bWay = false;
		FXy WayTo;
		// the other pages
		std::vector<FSetting> Settings;
		std::vector<FKeyLine> OnFoot, InCar, Always;
		std::vector<FTableLine> Table;
		std::string TableTitle, TableNote;
		int TableRow = 0;
		bool bWaiting = false;          // (for the key or button to be)
		// a list
		std::string Title, Foot, Message;
		std::vector<FListLine> List;
		int ListRow = 0;
		// what they are played with
		bool bPad = false, bPs = true;          // (a controller was used last; its buttons' names)
		float EdgeL = 48.f, EdgeT = 40.f, EdgeR = 48.f, EdgeB = 40.f;
		bool bJobs = true;
	};

	// The keys' names for the hints, whichever was used last.
	inline std::string OkKey(const FModel& M) { return M.bPad ? (M.bPs ? "Cross" : "A") : "Enter"; }
	inline std::string BackKey(const FModel& M) { return M.bPad ? (M.bPs ? "Circle" : "B") : "Esc"; }

	enum EPage : int { Closed, Pause, Map, Settings, Controls, Keys, List };
	enum EDo : int { DoClose, DoWay, DoNoWay, DoPin, DoRide, DoSet, DoPhone, DoPeople, DoQuit, DoKeys, DoKeyRow, DoNames, DoList, DoTown };
	struct FDo
	{
		int What = DoClose, Index = 0, Step = 0;
		FXy At;
		FDo(int InWhat, int InIndex = 0, int InStep = 0, FXy InAt = FXy()) : What(InWhat), Index(InIndex), Step(InStep), At(InAt) {}
	};

	// What was pressed since the last time.
	struct FPress
	{
		bool bUp = false, bDown = false, bLeft = false, bRight = false, bOk = false, bBack = false, bMenu = false, bMap = false, bRide = false, bNoWay = false, bPin = false, bMe = false;
		bool bClick = false, bHeld = false, bMouseMoved = false;
		int Wheel = 0;          // (up: more than 0)
		FXy Mouse = { -1.f, -1.f };
		FXy Pan;          // (a stick or the arrow keys, -1 to 1)
		float Zoom = 0.f;          // (the triggers, -1 to 1: in is more than 0)
	};

	enum EHit : int { HitRow, HitLess, HitMore, HitSign, HitIn, HitOut, HitMe, HitPanel, HitBack };
	struct FHit { float X, Y, W, H; int What, Index; };

	class FPages
	{
	public:
		int Page = Closed;
		int Row = 0;
		int From = Closed;          // (the page to go back to)
		std::vector<FHit> Hits;          // (what can be pressed with the mouse, as it was last drawn)

		bool IsOpen() const { return Page != Closed; }

		void Open(int Which, const FModel& M, int Back = Closed)
		{
			Page = Which;
			From = Back;
			Row = 0;
			Sure = 0.f;
			Hits.clear();
			Hover = 0.f;
			Note.clear();
			bDrag = false;
			if (Which == Map)
			{
				if (M.bWay && !M.Places.empty()) Row = 0;
				Whole(M);
				World = AimWorld; Per = AimPer;
				Shown = -1;
				bPinned = false;
				LookFor = 0.f;
				Look = SunsetMap::FWay();
			}
		}
		void Close() { Page = Closed; Hits.clear(); }

		int NumRows(const FModel& M) const
		{
			switch (Page)
			{
			case Pause: return NumPause;
			case Map: return int(M.Places.size()) + (M.bWay ? 1 : 0);
			case Settings: return int(M.Settings.size()) + 1;
			case Controls: return 4;
			case List: return int(M.List.size());
			default: return 0;
			}
		}
		// (the map's rows: with a way shown, the first takes it away)
		int PlaceOf(const FModel& M, int R) const { return R - (M.bWay ? 1 : 0); }
		const FPlace* Picked(const FModel& M) const
		{
			const int i = Page == Map ? PlaceOf(M, Row) : -1;
			return i >= 0 && i < int(M.Places.size()) ? &M.Places[size_t(i)] : nullptr;
		}

		void Tick(const FPress& In, const FModel& M, float Dt, std::vector<FDo>& Do)
		{
			if (Page == Closed) return;
			Time += Dt;
			Sure = std::max(0.f, Sure - Dt);
			NoteFor = std::max(0.f, NoteFor - Dt);
			const FHit* Under = At(In.Mouse);
			if (Page == Keys) { KeysTick(In, M, Under, Do); return; }
			const int N = NumRows(M);
			Row = std::min(std::max(0, Row), std::max(0, N - 1));
			if (N > 0 && In.bUp) { Row = (Row + N - 1) % N; Hover = 1.f; }
			if (N > 0 && In.bDown) { Row = (Row + 1) % N; Hover = 1.f; }
			if (Page != Map && N > 0 && In.Wheel != 0) Row = std::min(N - 1, std::max(0, Row + (In.Wheel > 0 ? -1 : 1)));
			const bool bRowUnder = Under && (Under->What == HitRow || Under->What == HitLess || Under->What == HitMore);
			if (In.bMouseMoved && bRowUnder && Under->Index != Row) { Row = Under->Index; Hover = 0.f; }
			Hover += Dt;
			bool bOk = In.bOk || (In.bClick && Under && Under->What == HitRow);
			if (In.bClick && bRowUnder) Row = Under->Index;
			if (In.bBack || (In.bClick && Under && Under->What == HitBack)) { Leave(M, Do); return; }
			if (In.bMenu || (In.bMap && Page == Map)) { Close(); Do.push_back(FDo(DoClose)); return; }
			if (In.bMap) { Open(Map, M, Page == Pause ? Pause : From); return; }
			switch (Page)
			{
			case Pause: if (bOk) PauseOk(M, Do); break;
			case Map: MapTick(In, M, Dt, Under, bOk, Do); break;
			case Settings: SettingsTick(In, M, Under, bOk, Do); break;
			case Controls: if (bOk) ControlsOk(M, Do); break;
			case List: if (bOk) Do.push_back(FDo(DoList, Row)); break;
			default: break;
			}
		}

		void Draw(IPen& P, const FModel& M)
		{
			Hits.clear();
			switch (Page)
			{
			case Pause: DrawPause(P, M); break;
			case Map: DrawMap(P, M); break;
			case Settings: DrawSettings(P, M); break;
			case Controls: DrawControls(P, M); break;
			case Keys: DrawKeys(P, M); break;
			case List: DrawList(P, M); break;
			default: break;
			}
		}

		void Say(const std::string& T) { Note = T; NoteFor = 4.f; }

		// (for the tests, and the game's own photo tour)
		FXy World; float Per = 100.f;          // (what is in the middle of the map, and how much of the world a step on the screen is)
		SunsetMap::FWay Look;          // (the way to the place picked)

	private:
		static const int NumPause = 7;
		struct FPauseRow { const char* Name; const char* About; int Icon; };
		static const FPauseRow& PauseRow(int i)
		{
			static const FPauseRow R[NumPause] = {
				{ "Back to the game", "", IconPlay },
				{ "Map", "Pick where you want to go, and a gold line shows you the way.", IconMap },
				{ "Settings", "The picture, the sound, and how you look around.", IconGear },
				{ "Controls", "What the keys and buttons do.", IconPad },
				{ "Jobs and taxi", "Earn some money, or go to another town.", IconPhone },
				{ "Change character", "Be anyone you have seen in the street.", IconPerson },
				{ "Quit", "Your game is saved by itself.", IconQuit },
			};
			return R[i];
		}

		float Time = 0.f, Sure = 0.f, NoteFor = 0.f, Hover = 0.f, LookFor = 0.f;
		std::string Note;
		FXy AimWorld; float AimPer = 100.f;
		int Shown = -1;          // (the place the map has turned to)
		bool bDrag = false, bPinned = false, bMoved = false;
		FXy DragAt, DragFrom, PinAt;
		int Top = 0;          // (a long table: the first line on the screen)

		const FHit* At(FXy P) const
		{
			for (size_t i = Hits.size(); i-- > 0;) { const FHit& H = Hits[i]; if (P.X >= H.X && P.Y >= H.Y && P.X < H.X + H.W && P.Y < H.Y + H.H) return &H; }
			return nullptr;
		}

		void Leave(const FModel& M, std::vector<FDo>& Do)
		{
			if (Page == Keys) { Open(Controls, M, From == Controls ? Pause : From); return; }
			if (From != Closed && From != Page) { const int Was = Page; Open(From, M); Row = Was == Map ? 1 : Was == Settings ? 2 : Was == Controls ? 3 : 0; return; }
			Close();
			Do.push_back(FDo(DoClose));
		}

		void PauseOk(const FModel& M, std::vector<FDo>& Do)
		{
			switch (Row)
			{
			case 1: Open(Map, M, Pause); break;
			case 2: Open(Settings, M, Pause); break;
			case 3: Open(Controls, M, Pause); break;
			case 4: Do.push_back(FDo(DoPhone)); break;
			case 5: Do.push_back(FDo(DoPeople)); break;
			case 6: if (Sure > 0.f) Do.push_back(FDo(DoQuit)); else Sure = 4.f; break;
			default: Close(); Do.push_back(FDo(DoClose)); break;
			}
		}

		void SettingsTick(const FPress& In, const FModel& M, const FHit* Under, bool bOk, std::vector<FDo>& Do)
		{
			const int N = int(M.Settings.size());
			if (Row >= N) { if (bOk) Leave(M, Do); return; }
			const FSetting& S = M.Settings[size_t(Row)];
			int Step = (In.bRight ? 1 : 0) - (In.bLeft ? 1 : 0);
			if (In.bClick && Under && Under->What == HitLess) { Step = -1; bOk = false; }
			if (In.bClick && Under && Under->What == HitMore) { Step = 1; bOk = false; }
			if (bOk && Step == 0) Step = S.Steps > 0 ? (S.At >= S.Steps ? -S.Steps : 1) : 1;
			if (Step != 0) Do.push_back(FDo(DoSet, Row, Step));
		}

		void ControlsOk(const FModel& M, std::vector<FDo>& Do)
		{
			if (Row == 3) { Leave(M, Do); return; }
			if (Row == 2) { Do.push_back(FDo(DoNames)); return; }
			Do.push_back(FDo(DoKeys, Row));          // (the game's own keys, or City Sample's)
			Page = Keys;
			Top = 0;
		}

		void KeysTick(const FPress& In, const FModel& M, const FHit* Under, std::vector<FDo>& Do)
		{
			if (M.bWaiting) return;
			const int N = int(M.Table.size());
			auto Next = [&](int R, int Way) { for (int i = 0; i < N; ++i) { R = (R + Way + N) % N; if (M.Table[size_t(R)].bPick) return R; } return R; };
			int R = M.TableRow;
			if (N > 0 && (In.bUp || In.Wheel > 0)) R = Next(R, -1);
			if (N > 0 && (In.bDown || In.Wheel < 0)) R = Next(R, 1);
			if (In.bMouseMoved && Under && Under->What == HitRow) R = Under->Index;
			if (In.bClick && Under && Under->What == HitRow) R = Under->Index;
			if (R != M.TableRow) Do.push_back(FDo(DoKeyRow, R, 0));
			if (In.bOk || (In.bClick && Under && Under->What == HitRow)) Do.push_back(FDo(DoKeyRow, R, 1));
			if (In.bBack || (In.bClick && Under && Under->What == HitBack)) Leave(M, Do);
			else if (In.bMenu) { Close(); Do.push_back(FDo(DoClose)); }
		}

		// -------------------------------------------------------------------------------------------------------------- the map

		static constexpr float PanelW = 520.f;
		float MapLeft(const FModel& M) const { return M.EdgeL + PanelW; }

		// The view that shows two places, clear of the panel at the left.
		void Fit(const FModel& M, FXy A, FXy B, float Least)
		{
			const float Left = MapLeft(M), Wide = std::max(300.f, ScreenW - Left - 240.f), High = 1080.f - 330.f;
			AimPer = std::max(Least / Wide, std::max(std::fabs(A.X - B.X) / Wide, std::fabs(A.Y - B.Y) / High));
			AimPer = std::min(AimPer, PerMost(M));
			AimWorld = (A + B) * 0.5f - FXy{ Left * 0.5f * AimPer, 0.f };          // (its middle is in the middle of what the panel leaves free)
		}
		float PerMost(const FModel& M) const { return std::max(60.f, std::max((M.Max.X - M.Min.X) / std::max(300.f, ScreenW - MapLeft(M) - 40.f), (M.Max.Y - M.Min.Y) / 1040.f)); }
		void Whole(const FModel& M) { AimPer = PerMost(M); AimWorld = (M.Min + M.Max) * 0.5f - FXy{ MapLeft(M) * 0.5f * AimPer, 0.f }; }
		void Keep(const FModel& M)
		{
			AimPer = std::min(PerMost(M), std::max(18.f, AimPer));
			AimWorld.X = std::min(M.Max.X, std::max(M.Min.X - MapLeft(M) * AimPer, AimWorld.X));
			AimWorld.Y = std::min(M.Max.Y, std::max(M.Min.Y, AimWorld.Y));
		}
		void ZoomAt(const FModel& M, FXy On, float By)
		{
			const FView V = ViewNow();
			const FXy Was = V.ToWorld(On);
			const float Old = AimPer;
			AimPer = std::min(PerMost(M), std::max(18.f, AimPer * By));
			if (AimPer == Old) return;
			AimWorld = Was - FXy{ (On.X - ScreenW * 0.5f) * AimPer, (On.Y - 540.f) * AimPer };
			Keep(M);
		}
		FView ViewNow() const
		{
			FView V;
			V.Wide = ScreenW; V.High = 1080.f; V.World = World; V.Right = { Per, 0.f }; V.Down = { 0.f, Per };
			return V;
		}
		float ScreenW = 1920.f;

		void FindLook(const FModel& M, FXy To)
		{
			Look = SunsetMap::FWay();
			if (!M.City || !M.bCity) return;
			const float A = M.YouYaw * 0.0174532925f;
			SunsetMap::FindWay(*M.City, M.You, M.YouZ, To, M.bDriving, { std::cos(A), std::sin(A) }, Look);
		}

		void MapTick(const FPress& In, const FModel& M, float Dt, const FHit* Under, bool bOk, std::vector<FDo>& Do)
		{
			const bool bPanel = Under && (Under->What == HitPanel || Under->What == HitRow);
			// the mouse: drag to move, the wheel for closer or further, a click on the map for a pin there
			if (In.bClick && !bPanel)
			{
				if (Under && Under->What == HitIn) ZoomAt(M, Middle(M), 0.6f);
				else if (Under && Under->What == HitOut) ZoomAt(M, Middle(M), 1.6f);
				else if (Under && Under->What == HitMe) Fit(M, M.You, M.You, 46000.f);
				else if (Under && Under->What == HitSign) { Row = Under->Index + (M.bWay ? 1 : 0); bOk = true; }
				else { bDrag = true; bMoved = false; DragAt = In.Mouse; DragFrom = AimWorld; }
			}
			if (bDrag)
			{
				const FXy D = In.Mouse - DragAt;
				if (SunsetMap::Long(D) > 6.f) bMoved = true;
				if (bMoved) { AimWorld = DragFrom - FXy{ D.X * Per, D.Y * Per }; Keep(M); World = AimWorld; }
				if (!In.bHeld)
				{
					bDrag = false;
					if (!bMoved && M.bCity) { Pin(M, ViewNow().ToWorld(DragAt), Do); }
				}
			}
			if (In.Wheel != 0)
			{
				if (bPanel) Row = std::min(std::max(0, NumRows(M) - 1), std::max(0, Row + (In.Wheel > 0 ? -1 : 1)));
				else ZoomAt(M, In.Mouse.X >= 0.f ? In.Mouse : Middle(M), In.Wheel > 0 ? 0.78f : 1.28f);
			}
			if (SunsetMap::Long(In.Pan) > 0.05f) { AimWorld = AimWorld + In.Pan * (900.f * Per * Dt); Keep(M); }
			if (std::fabs(In.Zoom) > 0.05f) ZoomAt(M, Middle(M), std::pow(0.25f, In.Zoom * Dt));
			if (In.bMe) Fit(M, M.You, M.You, 46000.f);
			if (In.bPin && M.bCity) Pin(M, ViewNow().ToWorld(Middle(M)), Do);

			// the place picked: the map turns to it (at once with the keys; with the mouse when it has rested there a moment)
			const FPlace* Now = Picked(M);
			const int Which = Now ? PlaceOf(M, Row) : -1;
			if (Which != Shown && (Hover > 0.18f || Shown < 0))
			{
				const bool bFirst = Shown < 0 && Which >= 0;
				Shown = Which;
				LookFor = 0.f;
				if (Now && Now->bOnMap && !bPinned) { Fit(M, M.You, Now->At, 46000.f); if (bFirst) { World = AimWorld; Per = AimPer; } }
				else if (!Now || !Now->bOnMap) Whole(M);
				bPinned = false;
			}
			LookFor -= Dt;
			if (LookFor <= 0.f)
			{
				LookFor = 0.7f;
				if (Now && Now->bOnMap) FindLook(M, Now->At);
				else if (!Now && M.bWay) FindLook(M, M.WayTo);
				else Look = SunsetMap::FWay();
			}
			if (In.bNoWay && M.bWay) { Do.push_back(FDo(DoNoWay)); Say("The gold line is gone."); }
			else if (bOk && M.bWay && Row == 0) { Do.push_back(FDo(DoNoWay)); Say("The gold line is gone."); }
			else if (bOk && Now && !Now->bOnMap) Do.push_back(FDo(DoTown, Now->Id));
			else if (bOk && Now) { Do.push_back(FDo(DoWay, Now->Id, 0, Now->At)); Close(); return; }
			else if (In.bRide && Now && Now->bOnMap) { Do.push_back(FDo(DoRide, Now->Id, 0, Now->At)); }

			const float S = 1.f - std::exp(-Dt * 11.f);
			World = World + (AimWorld - World) * S;
			Per += (AimPer - Per) * S;
		}
		FXy Middle(const FModel& M) const { return { (MapLeft(M) + ScreenW) * 0.5f, 540.f }; }
		void Pin(const FModel&, FXy Spot, std::vector<FDo>& Do)
		{
			Do.push_back(FDo(DoPin, 0, 0, Spot));
			Row = 0;          // (the way there is the first line now)
			bPinned = true;
			PinAt = Spot;
			Shown = -1;
			LookFor = 0.f;
			Say("The gold line shows the way. Close the map and follow it.");
		}

		// -------------------------------------------------------------------------------------------------------------- drawing

		void Hit(float X, float Y, float W, float H, int What, int Index = 0) { Hits.push_back({ X, Y, W, H, What, Index }); }

		// (the panel at the left that every page but the map and the lists is on)
		void Side(IPen& P, float Wide, float Shade)
		{
			P.Box(0.f, 0.f, P.W, 1080.f, 0.f, { 0.02f, 0.03f, 0.05f, Shade });
			P.Over();
			P.Box(0.f, 0.f, Wide, 1080.f, 0.f, Fade(Night, 0.93f));
			P.Box(Wide, 0.f, 2.f, 1080.f, 0.f, { 1.f, 1.f, 1.f, 0.07f });
			P.Over();
		}
		void Head(IPen& P, const std::string& T, float X, float Y)
		{
			P.Text(T, X, Y, 52.f, true, White, 0.f);
			P.Box(X + 2.f, Y + 40.f, 64.f, 5.f, 2.5f, Gold);
		}
		void RowBox(IPen& P, float X, float Y, float W, float H, bool bOn)
		{
			if (bOn) P.Box(X, Y, W, H, 10.f, Gold);
			P.Over();
		}

		void DrawPause(IPen& P, const FModel& M)
		{
			const float X = M.EdgeL + 30.f, W = 560.f, H = 74.f;
			Side(P, X + W + 40.f, 0.45f);
			Head(P, "PAUSED", X + 20.f, 130.f);
			float Y = 236.f;
			for (int i = 0; i < NumPause; ++i)
			{
				const bool bOn = i == Row;
				if (i == 6) Y += 26.f;
				RowBox(P, X, Y, W, H - 6.f, bOn);
				const bool bSure = i == 6 && Sure > 0.f;
				Icon(P, PauseRow(i).Icon, X + 46.f, Y + (H - 6.f) * 0.5f, 34.f, bOn ? Ink : Soft);
				P.Text(bSure ? "Press again to quit" : PauseRow(i).Name, X + 88.f, Y + (H - 6.f) * 0.5f, 31.f, bOn, bOn ? Ink : White, 0.f);
				Hit(X, Y, W, H - 6.f, HitRow, i);
				Y += H;
			}
			Lines(P, PauseRow(Row).About, X + 20.f, Y + 26.f, W - 40.f, 21.f, Soft);
			Hints(P, { { OkKey(M), "Choose" }, { BackKey(M), "Back to the game" } }, X + 20.f, 1080.f - M.EdgeB - 26.f);
		}

		void DrawSettings(IPen& P, const FModel& M)
		{
			const float X = M.EdgeL + 30.f, W = 860.f, H = 72.f;
			Side(P, X + W + 40.f, 0.45f);
			Head(P, "SETTINGS", X + 20.f, 130.f);
			float Y = 236.f;
			const int N = int(M.Settings.size());
			for (int i = 0; i <= N; ++i)
			{
				const bool bOn = i == Row;
				if (i == N) Y += 22.f;
				RowBox(P, X, Y, W, H - 6.f, bOn);
				const float Mid = Y + (H - 6.f) * 0.5f;
				const FInk C = bOn ? Ink : White;
				Hit(X, Y, W, H - 6.f, HitRow, i);
				if (i == N) { P.Text("Back", X + 24.f, Mid, 27.f, bOn, C, 0.f); break; }
				const FSetting& S = M.Settings[size_t(i)];
				P.Text(S.Name, X + 24.f, Mid, 27.f, bOn, C, 0.f);
				if (S.Steps == 0 && S.Value.empty()) { Y += H; continue; }          // (only something to do)
				const float R = X + W - 22.f, L = X + 400.f;          // (what it is set to, between two arrows)
				P.Line({ { L + 12.f, Mid - 9.f }, { L + 3.f, Mid }, { L + 12.f, Mid + 9.f } }, 3.f, Fade(C, 0.75f));
				P.Line({ { R - 12.f, Mid - 9.f }, { R - 3.f, Mid }, { R - 12.f, Mid + 9.f } }, 3.f, Fade(C, 0.75f));
				Hit(L - 14.f, Y, 70.f, H - 6.f, HitLess, i);
				Hit(R - 56.f, Y, 78.f, H - 6.f, HitMore, i);
				if (S.Steps > 0)
				{
					const float Bl = L + 44.f, Br = R - 44.f, Gap = 6.f, Cell = (Br - Bl + Gap) / float(S.Steps) - Gap;
					for (int k = 0; k < S.Steps; ++k) P.Box(Bl + float(k) * (Cell + Gap), Mid - 12.f, Cell, 24.f, 4.f, k < S.At ? (bOn ? Ink : Gold) : Fade(C, 0.20f));
				}
				else P.Text(S.Value, (L + R) * 0.5f, Mid, 25.f, true, bOn ? Ink : Gold, 0.5f);
				Y += H;
			}
			if (Row < N) Lines(P, M.Settings[size_t(Row)].About, X + 24.f, Y + H + 14.f, W - 48.f, 21.f, Soft);
			const std::string Sides = M.bPad ? "D-pad" : "Left / Right";
			Hints(P, { { Sides, "Change" }, { BackKey(M), "Back" } }, X + 24.f, 1080.f - M.EdgeB - 26.f);
		}

		void DrawControls(IPen& P, const FModel& M)
		{
			const float X = M.EdgeL + 30.f, W = std::min(P.W - M.EdgeL - M.EdgeR - 60.f, 1560.f);
			P.Box(0.f, 0.f, P.W, 1080.f, 0.f, Fade(Night, 0.93f));
			P.Over();
			Head(P, "CONTROLS", X + 20.f, 104.f);
			const float ColW = (W - 60.f) * 0.5f, H = 47.f;
			auto Column = [&](const std::vector<FKeyLine>& L, const std::string& Name, float Cx, float Y)
			{
				P.Text(Name, Cx, Y, 21.f, true, Gold, 0.f);
				P.Text("KEYS", Cx + ColW * 0.44f, Y, 15.f, true, Dull, 0.f);
				P.Text("CONTROLLER", Cx + ColW * 0.74f, Y, 15.f, true, Dull, 0.f);
				Y += 34.f;
				for (const FKeyLine& K : L)
				{
					P.Box(Cx - 12.f, Y - H * 0.5f + 2.f, ColW, H - 5.f, 7.f, { 1.f, 1.f, 1.f, 0.035f });
					P.Over();
					P.Text(K.What, Cx, Y, 21.f, false, White, 0.f);
					Caps(P, K.Key, Cx + ColW * 0.44f, Y, 16.f, false);
					Caps(P, K.Pad, Cx + ColW * 0.74f, Y, 16.f, false);
					Y += H;
				}
				return Y;
			};
			const float Y0 = 196.f;
			Column(M.OnFoot, "ON FOOT", X + 20.f, Y0);
			const float Y1 = Column(M.InCar, "IN A CAR", X + 20.f + ColW + 60.f, Y0);
			Column(M.Always, "ANY TIME", X + 20.f + ColW + 60.f, Y1 + 24.f);
			// what can be done here, along the bottom
			const char* Names[4] = { "Change the keys", "More keys", M.bPs ? "Buttons: PlayStation" : "Buttons: Xbox", "Back" };
			float Bx = X + 8.f;
			const float By = 1080.f - M.EdgeB - 112.f;
			for (int i = 0; i < 4; ++i)
			{
				const float Bw = P.Long(Names[i], 24.f, true) + 56.f;
				if (i == Row) P.Box(Bx, By, Bw, 58.f, 10.f, Gold); else { P.Box(Bx, By, Bw, 58.f, 10.f, { 1.f, 1.f, 1.f, 0.07f }); }
				P.Over();
				P.Text(Names[i], Bx + Bw * 0.5f, By + 29.f, 24.f, true, i == Row ? Ink : White, 0.5f);
				Hit(Bx, By, Bw, 58.f, HitRow, i);
				Bx += Bw + 14.f;
			}
			Hints(P, { { OkKey(M), "Choose" }, { BackKey(M), "Back" } }, X + 20.f, 1080.f - M.EdgeB - 20.f);
		}

		void DrawKeys(IPen& P, const FModel& M)
		{
			const float X = M.EdgeL + 30.f, W = 1180.f, H = 46.f;
			Side(P, X + W + 40.f, 0.45f);
			Head(P, M.TableTitle, X + 20.f, 104.f);
			P.Text("KEY", X + W * 0.62f, 190.f, 16.f, true, Dull, 0.5f);
			P.Text("CONTROLLER", X + W * 0.86f, 190.f, 16.f, true, Dull, 0.5f);
			const float Y0 = 212.f, Bottom = 1080.f - M.EdgeB - 100.f;
			const int Shows = std::max(4, int((Bottom - Y0) / H)), N = int(M.Table.size());
			if (M.TableRow < Top + 1) Top = M.TableRow - 1;
			if (M.TableRow > Top + Shows - 2) Top = M.TableRow - Shows + 2;
			Top = std::max(0, std::min(Top, N - Shows));
			float Y = Y0;
			for (int i = Top; i < N && i < Top + Shows; ++i, Y += H)
			{
				const FTableLine& L = M.Table[size_t(i)];
				const float Mid = Y + H * 0.5f;
				if (L.bHead) { P.Text(L.What, X + 20.f, Mid + 4.f, 19.f, true, Gold, 0.f); continue; }
				const bool bOn = i == M.TableRow && L.bPick;
				RowBox(P, X, Y + 1.f, W, H - 3.f, bOn);
				if (L.bPick) Hit(X, Y, W, H, HitRow, i);
				P.Text(L.What, X + 20.f, Mid, 21.f, bOn, bOn ? Ink : White, 0.f);
				if (bOn && M.bWaiting) { P.Text("press the new key or button", X + W * 0.74f, Mid, 21.f, true, Ink, 0.5f); continue; }
				const float Kw = Caps(P, L.Key, 0.f, 0.f, 15.f, bOn, false), Bw = Caps(P, L.Pad, 0.f, 0.f, 15.f, bOn, false);
				Caps(P, L.Key, X + W * 0.62f - Kw * 0.5f, Mid, 15.f, bOn);
				Caps(P, L.Pad, X + W * 0.86f - Bw * 0.5f, Mid, 15.f, bOn);
			}
			if (N > Shows)
			{
				const float Track = float(Shows) * H, Bar = Track * float(Shows) / float(N);
				P.Box(X + W + 14.f, Y0, 6.f, Track, 3.f, { 1.f, 1.f, 1.f, 0.08f });
				P.Box(X + W + 14.f, Y0 + (Track - Bar) * float(Top) / float(std::max(1, N - Shows)), 6.f, Bar, 3.f, { 1.f, 1.f, 1.f, 0.4f });
			}
			if (!M.TableNote.empty()) P.Text(M.TableNote, X + 20.f, 1080.f - M.EdgeB - 66.f, 20.f, false, Gold, 0.f);
			if (M.bWaiting) P.Text("Wait a few seconds to leave it as it is.", X + 20.f, 1080.f - M.EdgeB - 26.f, 18.f, false, Soft, 0.f);
			else Hints(P, { { OkKey(M), "Change it" }, { BackKey(M), "Back" } }, X + 20.f, 1080.f - M.EdgeB - 26.f);
		}

		void DrawList(IPen& P, const FModel& M)
		{
			const float W = std::min(P.W - M.EdgeL - M.EdgeR, 1100.f), X = (P.W - W) * 0.5f, H = 68.f;
			const int N = int(M.List.size());
			const int Fits = std::max(4, int((1080.f - M.EdgeT - M.EdgeB - 300.f) / H)), Shows = std::min(N, Fits);
			const int R = std::min(std::max(0, Row), std::max(0, N - 1));
			if (R < Top + 1) Top = R - 1;
			if (R > Top + Shows - 2) Top = R - Shows + 2;
			Top = std::max(0, std::min(Top, N - Shows));
			const float High = 212.f + H * float(Shows), Y0 = (1080.f - High) * 0.5f;
			P.Box(0.f, 0.f, P.W, 1080.f, 0.f, { 0.02f, 0.03f, 0.05f, 0.55f });
			P.Over();
			P.Box(X, Y0, W, High, 18.f, Fade(Night, 0.96f));
			P.Rim(X, Y0, W, High, 18.f, 1.5f, { 1.f, 1.f, 1.f, 0.08f });
			P.Over();
			Head(P, M.Title, X + 36.f, Y0 + 56.f);
			P.Text(M.Foot, X + W - 36.f, Y0 + 60.f, 21.f, false, Gold, 1.f);
			float Y = Y0 + 124.f;
			for (int i = Top; i < Top + Shows; ++i, Y += H)
			{
				const FListLine& L = M.List[size_t(i)];
				const bool bOn = i == R;
				RowBox(P, X + 20.f, Y, W - 40.f, H - 6.f, bOn);
				Hit(X + 20.f, Y, W - 40.f, H - 6.f, HitRow, i);
				const float Mid = Y + (H - 6.f) * 0.5f, A = L.bDim ? 0.45f : 1.f;
				const float Pw = L.Price.empty() ? 0.f : P.Long(L.Price, 24.f, true) + 24.f;
				P.Text(L.Name, X + 40.f, L.More.empty() ? Mid : Mid - 12.f, 24.f, true, Fade(bOn ? Ink : White, A), 0.f);
				if (!L.More.empty()) P.Text(Short(P, L.More, 17.f, W - 80.f - Pw), X + 40.f, Mid + 16.f, 17.f, false, Fade(bOn ? Ink : Soft, L.bDim ? 0.5f : 0.9f), 0.f);
				if (!L.Price.empty()) P.Text(L.Price, X + W - 40.f, Mid, 24.f, true, Fade(bOn ? Ink : Gold, A), 1.f);
			}
			if (Top > 0) P.Text("more above", X + W - 40.f, Y0 + 104.f, 15.f, false, Dull, 1.f);
			if (Top + Shows < N) P.Text("more below", X + W - 40.f, Y + 6.f, 15.f, false, Dull, 1.f);
			if (!M.Message.empty()) P.Text(M.Message, X + 40.f, Y + 20.f, 20.f, false, Gold, 0.f);
			Hints(P, { { OkKey(M), "Choose" }, { BackKey(M), "Leave" } }, X + 40.f, Y0 + High - 32.f);
		}
		static std::string Short(IPen& P, const std::string& T, float Size, float Wide)
		{
			if (P.Long(T, Size, false) <= Wide) return T;
			std::string S = T;
			while (S.size() > 4 && P.Long(S + "...", Size, false) > Wide) S.pop_back();
			return S + "...";
		}

		void DrawSign(IPen& P, const FPlace& L, FXy Mid, bool bOn)
		{
			const float R = bOn ? 25.f : 18.f;
			P.Over();
			P.Box(Mid.X - R - 3.f, Mid.Y - R - 3.f, 2.f * R + 6.f, 2.f * R + 6.f, R + 3.f, bOn ? White : FInk{ 0.04f, 0.05f, 0.07f, 0.9f });
			P.Over();
			P.Box(Mid.X - R, Mid.Y - R, 2.f * R, 2.f * R, R, L.C);
			P.Over();
			Icon(P, L.Icon, Mid.X, Mid.Y, R * 1.25f, Ink);
		}

		void DrawMap(IPen& P, const FModel& M)
		{
			ScreenW = P.W;
			P.Box(0.f, 0.f, P.W, 1080.f, 0.f, M.bCity ? FInk{ SunsetMap::Sea.R / 255.f, SunsetMap::Sea.G / 255.f, SunsetMap::Sea.B / 255.f, 1.f } : FInk{ 0.13f, 0.15f, 0.18f, 1.f });
			P.Over();
			const FView V = ViewNow();
			const FXy Me = V.ToScreen(M.You);
			if (M.bCity) P.Map(V, 1.f);
			P.Over();

			// the way to the place picked (or the one under way)
			if (Look.Line.size() > 1 || Shown >= 0 || M.bWay)
			{
				const FPlace* Now = Picked(M);
				const bool bTo = (Now && Now->bOnMap) || (!Now && M.bWay);
				const FXy To = Now ? Now->At : M.WayTo;
				if (bTo)
				{
					std::vector<FXy> L;
					for (const FXy& Q : Look.Line) L.push_back(V.ToScreen(Q));
					if (L.size() < 2) L = { Me, V.ToScreen(To) };
					P.Line(L, 13.f, { 0.05f, 0.05f, 0.06f, 0.8f });
					P.Over();
					P.Line(L, 7.f, Gold);
					P.Over();
				}
			}

			// the places: the one picked last, over the others, and its name whatever else is there
			struct FSpace { float X, Y, W, H; };
			std::vector<FSpace> Taken;
			auto Free = [&](const FSpace& S) { for (const FSpace& T : Taken) if (S.X < T.X + T.W && T.X < S.X + S.W && S.Y < T.Y + T.H && T.Y < S.Y + S.H) return false; return true; };
			const int Chosen = Picked(M) ? PlaceOf(M, Row) : -1;
			std::vector<int> Order;
			if (Chosen >= 0) Order.push_back(Chosen);
			for (int i = 0; i < int(M.Places.size()); ++i) if (i != Chosen) Order.push_back(i);
			struct FSign { int Which; FXy At; bool bDot; FSpace Name; bool bName; };
			std::vector<FSign> Signs;
			Taken.push_back({ Me.X - 16.f, Me.Y - 16.f, 32.f, 32.f });
			for (const int i : Order)
			{
				const FPlace& L = M.Places[size_t(i)];
				if (!L.bOnMap) continue;
				const FXy S = V.ToScreen(L.At);
				if (S.X < 0.f || S.Y < 0.f || S.X > P.W || S.Y > 1080.f) continue;
				const bool bOn = i == Chosen;
				const float R = bOn ? 28.f : 21.f;
				FSign G = { i, S, false, {}, false };
				const FSpace Spot = { S.X - R, S.Y - R, 2.f * R, 2.f * R };
				if (!bOn && !Free(Spot)) { G.bDot = true; Signs.push_back(G); continue; }
				Taken.push_back(Spot);
				const float Size = bOn ? 23.f : 18.f, Wn = P.Long(L.Name, Size, true) + 20.f, Hn = Size * 1.6f;
				const FSpace Try[4] = { { S.X + R + 4.f, S.Y - Hn * 0.5f, Wn, Hn }, { S.X - R - 4.f - Wn, S.Y - Hn * 0.5f, Wn, Hn }, { S.X - Wn * 0.5f, S.Y + R + 4.f, Wn, Hn }, { S.X - Wn * 0.5f, S.Y - R - 4.f - Hn, Wn, Hn } };
				for (const FSpace& T : Try) if (!G.bName && Free(T)) { G.Name = T; G.bName = true; }
				if (!G.bName && bOn) { G.Name = Try[0]; G.bName = true; }
				if (G.bName) Taken.push_back(G.Name);
				Signs.push_back(G);
			}
			for (size_t k = Signs.size(); k-- > 0;)
			{
				const FSign& G = Signs[k];
				const FPlace& L = M.Places[size_t(G.Which)];
				const bool bOn = G.Which == Chosen;
				if (G.bDot) { P.Box(G.At.X - 7.f, G.At.Y - 7.f, 14.f, 14.f, 7.f, { 0.04f, 0.05f, 0.07f, 0.9f }); P.Over(); P.Box(G.At.X - 5.f, G.At.Y - 5.f, 10.f, 10.f, 5.f, L.C); Hit(G.At.X - 10.f, G.At.Y - 10.f, 20.f, 20.f, HitSign, G.Which); continue; }
				DrawSign(P, L, G.At, bOn);
				Hit(G.At.X - 24.f, G.At.Y - 24.f, 48.f, 48.f, HitSign, G.Which);
				if (!G.bName) continue;
				P.Box(G.Name.X, G.Name.Y, G.Name.W, G.Name.H, 7.f, bOn ? White : FInk{ 0.04f, 0.05f, 0.07f, 0.82f });
				P.Over();
				P.Text(L.Name, G.Name.X + G.Name.W * 0.5f, G.Name.Y + G.Name.H * 0.5f, bOn ? 23.f : 18.f, true, bOn ? Ink : White, 0.5f);
				Hit(G.Name.X, G.Name.Y, G.Name.W, G.Name.H, HitSign, G.Which);
			}
			P.Over();
			if (M.bWay)          // (where the way under way ends)
			{
				const FXy S = V.ToScreen(M.WayTo);
				Icon(P, IconPin, S.X, S.Y - 17.f, 46.f, { 0.05f, 0.05f, 0.06f, 0.9f }, 8.f);
				P.Over();
				Icon(P, IconPin, S.X, S.Y - 17.f, 46.f, Gold, 4.f);
			}
			// you
			P.Over();
			const float Pulse = 0.5f + 0.5f * std::sin(Time * 4.f), Pr = 20.f + 7.f * Pulse;
			P.Box(Me.X - Pr, Me.Y - Pr, 2.f * Pr, 2.f * Pr, Pr, { 0.35f, 0.70f, 1.f, 0.40f - 0.18f * Pulse });
			P.Over();
			Arrow(P, Me, M.YouYaw * 0.0174532925f, 15.f);

			// the list at the left
			P.Over();
			const float X = M.EdgeL, W = PanelW - 20.f, Y0 = M.EdgeT, High = 1080.f - M.EdgeT - M.EdgeB;
			P.Box(X, Y0, W, High, 18.f, Fade(Night, 0.95f));
			P.Rim(X, Y0, W, High, 18.f, 1.5f, { 1.f, 1.f, 1.f, 0.08f });
			Hit(X, Y0, W, High, HitPanel);
			P.Over();
			P.Text("Where to?", X + 30.f, Y0 + 52.f, 42.f, true, White, 0.f);
			const int N = NumRows(M);
			const float H = std::min(60.f, (High - 200.f) / float(std::max(1, N)));
			float Y = Y0 + 96.f;
			for (int i = 0; i < N; ++i, Y += H)
			{
				const bool bOn = i == Row;
				const float Mid = Y + (H - 5.f) * 0.5f;
				if (bOn) P.Box(X + 14.f, Y, W - 28.f, H - 5.f, 10.f, Gold);
				P.Over();
				Hit(X + 14.f, Y, W - 28.f, H - 5.f, HitRow, i);
				const int k = PlaceOf(M, i);
				if (k < 0)
				{
					Icon(P, IconNoWay, X + 44.f, Mid, 24.f, bOn ? Ink : Gold);
					P.Text("Take the gold line away", X + 80.f, Mid, 23.f, bOn, bOn ? Ink : White, 0.f);
					continue;
				}
				const FPlace& L = M.Places[size_t(k)];
				Icon(P, L.Icon, X + 44.f, Mid, 28.f, bOn ? Ink : L.C);
				P.Text(L.Name, X + 80.f, Mid, 25.f, bOn, bOn ? Ink : White, 0.f);
				P.Text(L.Far, X + W - 34.f, Mid, 21.f, true, bOn ? Ink : Soft, 1.f);
			}
			if (N == 0) Lines(P, "Nothing to go to here.", X + 30.f, Y, W - 60.f, 20.f, Soft);
			// what the keys do with the place picked
			const FPlace* Now = Picked(M);
			float Fy = Y0 + High - 34.f;
			const std::string Zoom = M.bPad ? (M.bPs ? "L2 / R2" : "LT / RT") : "Wheel", Move = M.bPad ? "Right stick" : "Drag";
			Hints(P, { { Zoom, "Closer" }, { Move, "Move" }, { BackKey(M), "Back" } }, X + 26.f, Fy, 15.f);
			Fy -= 38.f;
			if (Now && Now->bOnMap) Hints(P, { { OkKey(M), "Show me the way" }, { M.bPad ? (M.bPs ? "Square" : "X") : "T", "Taxi there" } }, X + 26.f, Fy, 17.f);
			else if (Now) Hints(P, { { OkKey(M), "Take a taxi" } }, X + 26.f, Fy, 17.f);
			else if (N > 0) Hints(P, { { OkKey(M), "Take it away" } }, X + 26.f, Fy, 17.f);

			// closer, further, and where am I, for the mouse
			const float Bx = P.W - M.EdgeR - 58.f;
			const int What[3] = { HitIn, HitOut, HitMe };
			for (int i = 0; i < 3; ++i)
			{
				const float By = 1080.f - M.EdgeB - 58.f - float(2 - i) * 66.f, Cx = Bx + 29.f, Cy = By + 29.f;
				P.Box(Bx, By, 58.f, 58.f, 14.f, Fade(Night, 0.92f));
				P.Rim(Bx, By, 58.f, 58.f, 14.f, 1.5f, { 1.f, 1.f, 1.f, 0.14f });
				P.Over();
				if (i < 2) P.Line({ { Cx - 11.f, Cy }, { Cx + 11.f, Cy } }, 3.5f, White);
				if (i == 0) P.Line({ { Cx, Cy - 11.f }, { Cx, Cy + 11.f } }, 3.5f, White);
				if (i == 2) Icon(P, IconYou, Cx, Cy, 26.f, White);
				Hit(Bx, By, 58.f, 58.f, What[i]);
			}
			{
				const float Tw = P.Long(M.Where, 26.f, true) + 40.f;
				P.Box(P.W - M.EdgeR - Tw, M.EdgeT, Tw, 50.f, 12.f, Fade(Night, 0.92f));
				P.Over();
				P.Text(M.Where, P.W - M.EdgeR - Tw * 0.5f, M.EdgeT + 25.f, 26.f, true, White, 0.5f);
			}
			if (NoteFor > 0.f && !Note.empty())
			{
				const float Nw = P.Long(Note, 24.f, true) + 56.f, Nx = (MapLeft(M) + P.W - Nw) * 0.5f, A = std::min(1.f, NoteFor);
				P.Over();
				P.Box(Nx, M.EdgeT + 60.f, Nw, 54.f, 12.f, Fade(Night, 0.94f * A));
				P.Over();
				P.Text(Note, Nx + Nw * 0.5f, M.EdgeT + 87.f, 24.f, true, Fade(Gold, A), 0.5f);
			}
		}

	public:
		// You: an arrow the way you face (A: 0 to the right, as on the map).
		static void Arrow(IPen& P, FXy Mid, float A, float R)
		{
			auto Pt = [&](float Ahead, float Across) { return FXy{ Mid.X + std::cos(A) * Ahead - std::sin(A) * Across, Mid.Y + std::sin(A) * Ahead + std::cos(A) * Across }; };
			// (filled by drawing it smaller and smaller)
			for (float S = 1.f; S > 0.15f; S -= 0.2f)
			{
				const std::vector<FXy> L = { Pt(R * S, 0.f), Pt(-R * 0.85f * S, R * 0.72f * S), Pt(-R * 0.42f * S, 0.f), Pt(-R * 0.85f * S, -R * 0.72f * S), Pt(R * S, 0.f) };
				if (S == 1.f) { P.Line(L, 7.f, { 0.03f, 0.05f, 0.08f, 1.f }); P.Over(); }
				P.Line(L, 3.5f, White);
			}
		}
	};

	// ------------------------------------------------------------------------------------------------------------------------ the round map

	struct FMark { FXy At; int Icon = NoIcon; FInk C = White; float R = 6.f; bool bKeep = false; };          // (bKeep: at the rim when it is further off)

	struct FRound
	{
		float X = 0.f, Y = 0.f, R = 104.f;          // (its middle on the screen, and how wide it reaches)
		FXy You;
		float Up = 0.f, YouYaw = 0.f;          // (the way the camera looks, which is up on it, and the way you face: degrees)
		float Range = 12000.f;
		bool bPicture = true;
		const SunsetMap::FWay* Way = nullptr;
		bool bWay = false;
		FXy WayTo;
		std::vector<FMark> Marks;
	};

	// The parts of a line inside a circle.
	inline void Inside(const std::vector<FXy>& L, FXy C, float R, std::vector<std::vector<FXy>>& Out)
	{
		std::vector<FXy> Now;
		for (size_t i = 1; i < L.size(); ++i)
		{
			const FXy A = L[i - 1] - C, D = L[i] - L[i - 1];
			const float a = SunsetMap::Dot(D, D), b = 2.f * SunsetMap::Dot(A, D), c = SunsetMap::Dot(A, A) - R * R, Under = b * b - 4.f * a * c;
			float T0 = 0.f, T1 = 1.f;
			if (a < 1.0e-6f) continue;
			if (Under <= 0.f) { T0 = 1.f; T1 = 0.f; }
			else { const float s = std::sqrt(Under); T0 = std::max(0.f, (-b - s) / (2.f * a)); T1 = std::min(1.f, (-b + s) / (2.f * a)); }
			if (T0 >= T1) { if (Now.size() > 1) Out.push_back(Now); Now.clear(); continue; }
			if (T0 > 0.f && Now.size() > 1) Out.push_back(Now);
			if (T0 > 0.f || Now.empty()) { Now.clear(); Now.push_back(L[i - 1] + D * T0); }
			Now.push_back(L[i - 1] + D * T1);
			if (T1 < 1.f) { Out.push_back(Now); Now.clear(); }
		}
		if (Now.size() > 1) Out.push_back(Now);
	}

	inline void DrawRound(IPen& P, const FRound& M)
	{
		FView V;
		V.X = M.X - M.R; V.Y = M.Y - M.R; V.Wide = V.High = 2.f * M.R; V.Round = M.R;
		const float A = M.Up * 0.0174532925f, S = M.Range / M.R;
		V.World = M.You;
		V.Down = { -std::cos(A) * S, -std::sin(A) * S };          // (up the screen is where the camera looks)
		V.Right = { -std::sin(A) * S, std::cos(A) * S };
		const FXy Mid = { M.X, M.Y };
		P.Box(V.X - 4.f, V.Y - 4.f, V.Wide + 8.f, V.High + 8.f, M.R + 4.f, { 0.03f, 0.04f, 0.06f, 0.85f });
		P.Over();
		if (M.bPicture) P.Map(V, 1.f); else P.Box(V.X, V.Y, V.Wide, V.High, M.R, { 0.16f, 0.18f, 0.21f, 0.95f });
		P.Over();
		if (M.bWay)
		{
			std::vector<FXy> L = { Mid };
			if (M.Way && M.Way->Line.size() > 1)
			{
				size_t i = 0;
				FXy On;
				float Left = 0.f;
				if (SunsetMap::OnWay(*M.Way, M.You, i, On, Left) > 300.f) L.push_back(V.ToScreen(On));
				for (size_t k = i; k < M.Way->Line.size(); ++k) L.push_back(V.ToScreen(M.Way->Line[k]));
			}
			else L.push_back(V.ToScreen(M.WayTo));
			std::vector<std::vector<FXy>> In;
			Inside(L, Mid, M.R - 2.f, In);
			for (const std::vector<FXy>& One : In) P.Line(One, 10.f, { 0.05f, 0.05f, 0.06f, 0.75f });
			P.Over();
			for (const std::vector<FXy>& One : In) P.Line(One, 5.5f, Gold);
			P.Over();
		}
		// (the rim, over the picture's edge)
		std::vector<FXy> Rim;
		for (int i = 0; i <= 64; ++i) { const float B = 6.2831853f * float(i) / 64.f; Rim.push_back({ M.X + (M.R + 1.f) * std::cos(B), M.Y + (M.R + 1.f) * std::sin(B) }); }
		P.Line(Rim, 5.f, { 0.05f, 0.06f, 0.08f, 1.f });
		P.Over();
		auto Put = [&](const FMark& K)
		{
			FXy Sc = V.ToScreen(K.At);
			const FXy D = Sc - Mid;
			const float L = SunsetMap::Long(D), Most = M.R - K.R * 0.5f - 1.f;
			if (L > Most) { if (!K.bKeep) return; Sc = Mid + D * (Most / L); }
			P.Box(Sc.X - K.R - 1.8f, Sc.Y - K.R - 1.8f, 2.f * K.R + 3.6f, 2.f * K.R + 3.6f, K.R + 1.8f, { 0.03f, 0.04f, 0.06f, 0.95f });
			P.Over();
			P.Box(Sc.X - K.R, Sc.Y - K.R, 2.f * K.R, 2.f * K.R, K.R, K.C);
			P.Over();
			if (K.Icon != NoIcon) Icon(P, K.Icon, Sc.X, Sc.Y, K.R * 1.45f, Ink, std::max(1.4f, K.R * 0.14f));
		};
		// (a sign that would cover one before it is only a dot)
		std::vector<FXy> Taken = { Mid };
		for (const FMark& K : M.Marks)
		{
			if (K.Icon == NoIcon) { Put(K); continue; }
			const FXy At = V.ToScreen(K.At);
			bool bFree = true;
			for (const FXy& T : Taken) if (SunsetMap::Apart(T, At) < K.R * 2.1f) bFree = false;
			if (bFree) { Taken.push_back(At); Put(K); continue; }
			FMark Dot = K;
			Dot.Icon = NoIcon; Dot.R = 4.f; Dot.bKeep = false;
			Put(Dot);
		}
		if (M.bWay) { FMark K; K.At = M.WayTo; K.C = Gold; K.R = 7.f; K.bKeep = true; Put(K); }
		P.Over();
		FPages::Arrow(P, Mid, (M.YouYaw - M.Up - 90.f) * 0.0174532925f, 11.f);
	}
}
