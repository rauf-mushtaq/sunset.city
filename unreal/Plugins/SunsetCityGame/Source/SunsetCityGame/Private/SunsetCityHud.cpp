#include "SunsetCityHud.h"
#include "SunsetCityDirector.h"

#include "Brushes/SlateColorBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

void SSunsetCityHud::Construct(const FArguments& InArgs)
{
	Director = InArgs._Director;
	SetVisibility(EVisibility::HitTestInvisible);
	RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SSunsetCityHud::Redraw));
}

EActiveTimerReturnType SSunsetCityHud::Redraw(double InCurrentTime, float InDeltaTime)
{
	Invalidate(EInvalidateWidgetReason::Paint);
	return EActiveTimerReturnType::Continue;
}

int32 SSunsetCityHud::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& MyCullingRect, FSlateWindowElementList& Out,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const ASunsetCityDirector* D = Director.Get();
	if (!D) return LayerId;
	const FSunsetHudState& S = D->HudState();
	if (S.bHidden) return LayerId;
	const FVector2D Size = G.GetLocalSize();
	const float K = FMath::Max(0.5f, float(Size.Y) / 1080.f);
	const float Now = float(FPlatformTime::Seconds());
	static const FSlateColorBrush White(FLinearColor::White);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Font = [K](const ANSICHAR* Kind, float Pt) { return FCoreStyle::GetDefaultFontStyle(Kind, FMath::Max(8, FMath::RoundToInt(Pt * K))); };
	// On a TV everything is kept inside the part of the picture the screen shows: a console says how much that is (the player sets it on a
	// PS5); a PC says nothing, and the edges are as they always were.
	FDisplayMetrics Metrics;
	FSlateApplication::Get().GetCachedDisplayMetrics(Metrics);
	const FVector4 Safe = Metrics.TitleSafePaddingSize;          // (left, top, right, bottom)
	const float EdgeL = FMath::Max(40.f * K, float(Safe.X)), EdgeT = FMath::Max(26.f * K, float(Safe.Y));
	const float EdgeR = FMath::Max(40.f * K, float(Safe.Z)), EdgeB = FMath::Max(0.f, float(Safe.W));

	auto Box = [&](float X, float Y, float W, float H, const FLinearColor& C, int32 Layer)
	{
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2D(W, H), FSlateLayoutTransform(FVector2D(X, Y))), &White, ESlateDrawEffect::None, C);
	};
	// text with a soft shadow; Align 0 left, 0.5 centred, 1 right of X
	auto Text = [&](const FString& T, float X, float Y, const FSlateFontInfo& F, const FLinearColor& C, float Align, int32 Layer)
	{
		const FVector2D Sz(Measure->Measure(T, F));
		const float X0 = X - float(Sz.X) * Align;
		FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Sz, FSlateLayoutTransform(FVector2D(X0 + 2.f * K, Y + 2.f * K))), T, F, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.7f * C.A));
		FSlateDrawElement::MakeText(Out, Layer + 1, G.ToPaintGeometry(Sz, FSlateLayoutTransform(FVector2D(X0, Y))), T, F, ESlateDrawEffect::None, C);
		return Sz;
	};
	// a five-pointed star, filled by drawing it smaller and smaller
	auto Star = [&](float Cx, float Cy, float R, const FLinearColor& C, bool bFill, int32 Layer)
	{
		for (float Sc = 1.f; Sc > 0.08f; Sc -= (bFill ? 0.12f : 2.f))
		{
			TArray<FVector2f> P;
			for (int32 i = 0; i <= 10; ++i)
			{
				const float A = -PI * 0.5f + float(i) * PI / 5.f;
				const float Rr = (i % 2 == 0 ? R : R * 0.45f) * Sc;
				P.Add(FVector2f(Cx + Rr * FMath::Cos(A), Cy + Rr * FMath::Sin(A)));
			}
			FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), P, ESlateDrawEffect::None, C, true, 2.2f * K);
		}
	};

	const int32 L0 = LayerId + 1, L1 = LayerId + 3, L2 = LayerId + 6;

	// being hit: the screen reddens
	if (S.Hurt > 0.f) Box(0.f, 0.f, float(Size.X), float(Size.Y), FLinearColor(0.6f, 0.f, 0.f, 0.28f * S.Hurt), L0);
	if (S.Health < 30.f) Box(0.f, 0.f, float(Size.X), float(Size.Y), FLinearColor(0.4f, 0.f, 0.f, 0.12f + 0.06f * FMath::Sin(Now * 5.f)), L0);

	// money, and the stars under it
	const float Right = float(Size.X) - EdgeR;
	Text(TEXT("$") + FText::AsNumber(S.Money).ToString(), Right, EdgeT, Font("Bold", 34.f), FLinearColor(0.55f, 0.92f, 0.5f), 1.f, L1);
	if (S.Wanted > 0)
	{
		const float R = 15.f * K, Step = 36.f * K;
		const bool bBlink = !S.bSeen && FMath::Frac(Now * 1.4f) < 0.5f;         // (they cannot see you: the stars blink while they look)
		for (int32 i = 0; i < 5; ++i)
		{
			const float Cx = Right - R - float(4 - i) * Step, Cy = EdgeT + 66.f * K;
			const bool bOn = i < S.Wanted;
			Star(Cx + 2.f * K, Cy + 2.f * K, R, FLinearColor(0.f, 0.f, 0.f, 0.5f), bOn, L1);
			Star(Cx, Cy, R, bOn ? (bBlink ? FLinearColor(0.55f, 0.6f, 0.7f, 0.8f) : FLinearColor(1.f, 1.f, 1.f, 1.f)) : FLinearColor(1.f, 1.f, 1.f, 0.25f), bOn, L1 + 1);
		}
	}

	// health
	const float HX = EdgeL, HY = float(Size.Y) - EdgeB - 56.f * K, HW = 280.f * K, HH = 10.f * K;
	Box(HX - 2.f * K, HY - 2.f * K, HW + 4.f * K, HH + 4.f * K, FLinearColor(0.f, 0.f, 0.f, 0.5f), L1);
	Box(HX, HY, HW * FMath::Clamp(S.Health / 100.f, 0.f, 1.f), HH, S.Health < 30.f ? FLinearColor(0.9f, 0.2f, 0.15f) : FLinearColor(0.4f, 0.85f, 0.4f), L1 + 1);
	if (S.Armour > 0.5f)          // body armour, a thin blue bar over the health
	{
		Box(HX - 2.f * K, HY - 10.f * K, HW + 4.f * K, 7.f * K, FLinearColor(0.f, 0.f, 0.f, 0.5f), L1);
		Box(HX, HY - 8.f * K, HW * FMath::Clamp(S.Armour / 100.f, 0.f, 1.f), 3.f * K, FLinearColor(0.35f, 0.6f, 1.f), L1 + 1);
	}

	// the radar, above the health: up is where the camera looks; the way you came, the police (flashing), officers on foot, armed people,
	// the job's mark, the waypoint and where the game began (those last three stay on the edge when they are further away)
	if (S.bRadar)
	{
		const float RS = 200.f * K, RX = HX, RY = HY - 18.f * K - RS, RC = RS * 0.5f, Scale = RC / FMath::Max(1000.f, S.RadarRange);
		const FVector2D Mid(RX + RC, RY + RC);
		Box(RX, RY, RS, RS, FLinearColor(0.02f, 0.03f, 0.05f, 0.55f), L0);
		const FLinearColor Edge(1.f, 1.f, 1.f, 0.25f);
		Box(RX, RY, RS, 1.5f * K, Edge, L0); Box(RX, RY + RS - 1.5f * K, RS, 1.5f * K, Edge, L0);
		Box(RX, RY, 1.5f * K, RS, Edge, L0); Box(RX + RS - 1.5f * K, RY, 1.5f * K, RS, Edge, L0);
		auto Inside = [&](const FVector2D& P) { return FMath::Abs(P.X) < RC - 3.f * K && FMath::Abs(P.Y) < RC - 3.f * K; };
		// the way you came: a faint line, broken where it leaves the square
		TArray<FVector2f> Strip;
		auto Flush = [&]()
		{
			if (Strip.Num() > 1) FSlateDrawElement::MakeLines(Out, L0 + 1, G.ToPaintGeometry(), Strip, ESlateDrawEffect::None, FLinearColor(1.f, 0.85f, 0.45f, 0.35f), true, 2.f * K);
			Strip.Reset();
		};
		for (const FVector2D& T : S.RadarTrail)
		{
			const FVector2D P = T * Scale;
			if (Inside(P)) Strip.Add(FVector2f(float(Mid.X + P.X), float(Mid.Y + P.Y))); else Flush();
		}
		Flush();
		for (const FSunsetBlip& B : S.Blips)
		{
			FVector2D P = B.At * Scale;
			const bool bKeep = B.Kind == ESunsetBlip::Target || B.Kind == ESunsetBlip::Waypoint || B.Kind == ESunsetBlip::Home || B.Kind == ESunsetBlip::Garage;
			if (!Inside(P))
			{
				if (!bKeep) continue;
				const float M = FMath::Max(FMath::Abs(float(P.X)), FMath::Abs(float(P.Y)));
				P *= (RC - 6.f * K) / FMath::Max(1.f, M);          // (on the edge, the way it is)
			}
			const float Px = float(Mid.X + P.X), Py = float(Mid.Y + P.Y);
			switch (B.Kind)
			{
			case ESunsetBlip::CopRed: Box(Px - 5.f * K, Py - 5.f * K, 10.f * K, 10.f * K, FLinearColor(1.f, 0.15f, 0.1f), L0 + 2); break;
			case ESunsetBlip::CopBlue: Box(Px - 5.f * K, Py - 5.f * K, 10.f * K, 10.f * K, FLinearColor(0.2f, 0.4f, 1.f), L0 + 2); break;
			case ESunsetBlip::CopOff: Box(Px - 4.f * K, Py - 4.f * K, 8.f * K, 8.f * K, FLinearColor(0.6f, 0.6f, 0.65f, 0.7f), L0 + 2); break;
			case ESunsetBlip::Officer: Box(Px - 3.f * K, Py - 3.f * K, 6.f * K, 6.f * K, FLinearColor(0.45f, 0.65f, 1.f), L0 + 2); break;
			case ESunsetBlip::Armed: Box(Px - 3.f * K, Py - 3.f * K, 6.f * K, 6.f * K, FLinearColor(1.f, 0.3f, 0.2f), L0 + 2); break;
			case ESunsetBlip::Target:
				Box(Px - 7.f * K, Py - 7.f * K, 14.f * K, 14.f * K, FLinearColor(0.f, 0.f, 0.f, 0.7f), L0 + 2);
				Box(Px - 5.f * K, Py - 5.f * K, 10.f * K, 10.f * K, FLinearColor(1.f, 0.25f, 0.2f), L0 + 3);
				break;
			case ESunsetBlip::Waypoint:
				Box(Px - 7.f * K, Py - 7.f * K, 14.f * K, 14.f * K, FLinearColor(0.f, 0.f, 0.f, 0.7f), L0 + 2);
				Box(Px - 5.f * K, Py - 5.f * K, 10.f * K, 10.f * K, FLinearColor(1.f, 0.85f, 0.2f), L0 + 3);
				break;
			case ESunsetBlip::Home: Text(TEXT("H"), Px, Py - 9.f * K, Font("Bold", 13.f), FLinearColor(0.5f, 1.f, 0.55f), 0.5f, L0 + 2); break;
			case ESunsetBlip::Garage: Text(TEXT("G"), Px, Py - 9.f * K, Font("Bold", 13.f), FLinearColor(0.55f, 0.8f, 1.f), 0.5f, L0 + 2); break;
			case ESunsetBlip::Place:
			{
				const bool bBank = B.Letter == TEXT('$'), bJewels = B.Letter == TEXT('J');
				const FLinearColor Ink = bBank ? FLinearColor(1.f, 0.8f, 0.3f) : bJewels ? FLinearColor(0.6f, 0.9f, 1.f) : FLinearColor(1.f, 1.f, 1.f, 0.85f);
				Text(FString::Chr(B.Letter), Px, Py - 8.f * K, Font("Bold", bBank || bJewels ? 13.f : 11.f), Ink, 0.5f, L0 + 2);
				break;
			}
			}
		}
		// you: an arrow the way you face
		{
			const float A = FMath::DegreesToRadians(S.RadarHeading), Ln = 9.f * K;
			auto Pt = [&](float Ang, float R) { return FVector2f(float(Mid.X) + R * FMath::Sin(Ang), float(Mid.Y) - R * FMath::Cos(Ang)); };
			TArray<FVector2f> Arrow = { Pt(A, Ln), Pt(A + 2.5f, Ln * 0.8f), Pt(A + PI, Ln * 0.3f), Pt(A - 2.5f, Ln * 0.8f), Pt(A, Ln) };
			FSlateDrawElement::MakeLines(Out, L0 + 4, G.ToPaintGeometry(), Arrow, ESlateDrawEffect::None, FLinearColor::White, true, 2.5f * K);
		}
		if (!S.Waypoint.IsEmpty()) Text(S.Waypoint, RX, RY - 24.f * K, Font("Bold", 14.f), FLinearColor(1.f, 0.85f, 0.2f, 0.95f), 0.f, L1);
	}

	// the job under way, and the radio station when it changes
	if (!S.Job.IsEmpty()) Text(S.Job, EdgeL, EdgeT, Font("Bold", 18.f), FLinearColor(1.f, 0.85f, 0.45f, 0.95f), 0.f, L1);
	if (S.RadioTime > 0.f && !S.Radio.IsEmpty())
		Text(S.Radio, EdgeL, S.Job.IsEmpty() ? EdgeT : EdgeT + 30.f * K, Font("Bold", 22.f), FLinearColor(0.95f, 0.6f, 1.f, FMath::Clamp(S.RadioTime, 0.f, 1.f)), 0.f, L1);

	// on foot: the weapon, its rounds, grenades, and the crosshair
	if (S.bOnFoot)
	{
		const float BY = float(Size.Y) - EdgeB - 72.f * K;
		Text(S.Weapon, Right, BY - 34.f * K, Font("Bold", 16.f), FLinearColor(1.f, 0.85f, 0.45f, 0.95f), 1.f, L1);
		if (S.bShowAmmo)
		{
			const FString A = S.bReloading ? FString(TEXT("RELOADING")) : S.Spare < 0 ? FString::Printf(TEXT("%d"), S.Ammo) : FString::Printf(TEXT("%d / %d"), S.Ammo, S.Spare);
			Text(A, Right, BY, Font("Bold", S.bReloading ? 20.f : 28.f), FLinearColor(1.f, 1.f, 1.f, 0.9f), 1.f, L1);
		}
		Text(FString::Printf(TEXT("GRENADES %d"), S.Grenades), Right, BY + 36.f * K, Font("Regular", 14.f), FLinearColor(1.f, 1.f, 1.f, S.Grenades > 0 ? 0.8f : 0.35f), 1.f, L1);
		if (S.bHostage) Text(TEXT("HOSTAGE: the police hold their fire   T: let go"), float(Size.X) * 0.5f, float(Size.Y) - EdgeB - 120.f * K, Font("Bold", 18.f), FLinearColor(1.f, 0.6f, 0.3f), 0.5f, L1);
		if (S.bDucking) Text(TEXT("DUCKING"), HX + HW + 14.f * K, HY - 6.f * K, Font("Bold", 14.f), FLinearColor(1.f, 1.f, 1.f, 0.8f), 0.f, L1);
		if (S.bCrosshair)
		{
			const float Cx = float(Size.X) * 0.5f, Cy = float(Size.Y) * 0.5f, Gap = (S.bAiming ? 5.f : 13.f) * K, Ln = 8.f * K, Th = 2.f * K;
			const FLinearColor C(1.f, 1.f, 1.f, S.bAiming ? 0.95f : 0.6f);
			Box(Cx - Th * 0.5f, Cy - Gap - Ln, Th, Ln, C, L1);
			Box(Cx - Th * 0.5f, Cy + Gap, Th, Ln, C, L1);
			Box(Cx - Gap - Ln, Cy - Th * 0.5f, Ln, Th, C, L1);
			Box(Cx + Gap, Cy - Th * 0.5f, Ln, Th, C, L1);
		}
	}

	// a hold-up or an arrest under way
	if (S.Progress >= 0.f)
	{
		const float W = 460.f * K, X = (float(Size.X) - W) * 0.5f, Y = float(Size.Y) * 0.78f;
		Text(S.ProgressText, float(Size.X) * 0.5f, Y - 34.f * K, Font("Bold", 20.f), FLinearColor::White, 0.5f, L1);
		Box(X - 2.f * K, Y - 2.f * K, W + 4.f * K, 12.f * K + 4.f * K, FLinearColor(0.f, 0.f, 0.f, 0.5f), L1);
		Box(X, Y, W * FMath::Clamp(S.Progress, 0.f, 1.f), 12.f * K, FLinearColor(1.f, 0.72f, 0.25f), L1 + 1);
	}

	// the interiors: what E does here (a door, or something inside), and the screen going dark on the way in or out
	if (!S.Prompt.IsEmpty() && !S.bMenu && S.Progress < 0.f)
	{
		const FSlateFontInfo F = Font("Bold", 20.f);
		const FVector2D Sz(Measure->Measure(S.Prompt, F));
		const float Y = float(Size.Y) * 0.82f;
		Box(float(Size.X - Sz.X) * 0.5f - 18.f * K, Y - 8.f * K, float(Sz.X) + 36.f * K, float(Sz.Y) + 16.f * K, FLinearColor(0.f, 0.f, 0.f, 0.45f), L1);
		Text(S.Prompt, float(Size.X) * 0.5f, Y, F, FLinearColor(1.f, 1.f, 1.f, 0.95f), 0.5f, L1 + 1);
	}
	if (S.Fade > 0.f) Box(0.f, 0.f, float(Size.X), float(Size.Y), FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(S.Fade, 0.f, 1.f)), L2 - 1);

	// big words in the middle, and a line under them
	if (S.BigTime > 0.f && !S.Big.IsEmpty())
	{
		const bool bBad = S.Big == TEXT("BUSTED") || S.Big == TEXT("WASTED");
		const float A = FMath::Clamp(S.BigTime, 0.f, 1.f);
		Text(S.Big, float(Size.X) * 0.5f, float(Size.Y) * 0.34f, Font("Bold", bBad ? 96.f : 64.f), bBad ? FLinearColor(0.85f, 0.12f, 0.1f, A) : FLinearColor(1.f, 0.85f, 0.45f, A), 0.5f, L2);
	}
	if (S.SmallTime > 0.f && !S.Small.IsEmpty())
	{
		// (a long note is broken into lines at spaces, to fit 80% of the screen)
		const FSlateFontInfo F = Font("Regular", 24.f);
		const float MaxW = float(Size.X) * 0.8f;
		TArray<FString> Words, Rows;
		S.Small.ParseIntoArray(Words, TEXT(" "), true);
		FString Row;
		for (const FString& Wd : Words)
		{
			const FString Try = Row.IsEmpty() ? Wd : Row + TEXT(" ") + Wd;
			if (!Row.IsEmpty() && float(Measure->Measure(Try, F).X) > MaxW) { Rows.Add(Row); Row = Wd; }
			else Row = Try;
		}
		if (!Row.IsEmpty()) Rows.Add(Row);
		float Y = float(Size.Y) * 0.34f + 120.f * K;
		for (const FString& R : Rows) { Text(R, float(Size.X) * 0.5f, Y, F, FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(S.SmallTime, 0.f, 1.f)), 0.5f, L2); Y += 34.f * K; }
	}

	// after BUSTED or WASTED: the custody desk (or the hospital) over a dark screen, then out on the street
	if (S.Custody >= 0.f && S.CustodyAlpha > 0.f)
	{
		const int32 L4 = L2 + 2;
		const float A = FMath::Clamp(S.CustodyAlpha, 0.f, 1.f);
		const bool bJail = S.CustodyTitle.Contains(TEXT("CUSTODY"));
		Box(0.f, 0.f, float(Size.X), float(Size.Y), FLinearColor(0.012f, 0.014f, 0.022f, 0.98f * A), L4);
		const float Cx = float(Size.X) * 0.5f;
		float Y = float(Size.Y) * 0.2f;
		const FLinearColor Accent = bJail ? FLinearColor(0.55f, 0.68f, 1.f, A) : FLinearColor(0.95f, 0.35f, 0.32f, A);
		Box(Cx - 220.f * K, Y - 18.f * K, 440.f * K, 3.f * K, Accent, L4 + 1);
		Text(S.CustodyTitle, Cx, Y, Font("Bold", 56.f), FLinearColor(0.92f, 0.94f, 1.f, A), 0.5f, L4 + 1);
		Y += 100.f * K;
		for (const FString& Line : S.CustodyLines)
		{
			const bool bHead = Line == TEXT("CHARGES");
			if (!Line.IsEmpty()) Text(Line, Cx, Y, Font(bHead ? "Bold" : "Regular", bHead ? 18.f : 24.f), bHead ? Accent : FLinearColor(1.f, 1.f, 1.f, 0.9f * A), 0.5f, L4 + 1);
			Y += (Line.IsEmpty() ? 18.f : 38.f) * K;
		}
		const float BW = 520.f * K, BX = Cx - BW * 0.5f, BY = FMath::Max(Y + 30.f * K, float(Size.Y) * 0.78f);
		Box(BX, BY, BW, 6.f * K, FLinearColor(1.f, 1.f, 1.f, 0.12f * A), L4 + 1);
		Box(BX, BY, BW * FMath::Clamp(S.Custody, 0.f, 1.f), 6.f * K, Accent, L4 + 2);
		Text(S.CustodyFoot, Cx, BY + 22.f * K, Font("Regular", 18.f), FLinearColor(1.f, 1.f, 1.f, 0.6f * A), 0.5f, L4 + 1);
	}

	// a menu over the paused game: the shop, the jobs, PEOPLE (a long one shows the rows round the cursor, and how many more there are)
	if (S.bMenu)
	{
		const int32 L5 = L2 + 2;
		const FLinearColor Gold(1.f, 0.82f, 0.45f, 1.f), Dim(1.f, 1.f, 1.f, 0.4f), Bright(1.f, 1.f, 1.f, 0.95f);
		Box(0.f, 0.f, float(Size.X), float(Size.Y), FLinearColor(0.01f, 0.01f, 0.03f, 0.6f), L5);
		const float W = FMath::Min(float(Size.X) - 80.f * K, 1100.f * K), X0 = (float(Size.X) - W) * 0.5f, RowH = 40.f * K;
		const int32 RowsAll = S.MenuItems.Num();
		const int32 RowsShown = FMath::Min(RowsAll, FMath::Max(5, int32((float(Size.Y) - 300.f * K) / RowH)));
		const int32 FirstRow = RowsAll > RowsShown ? FMath::Clamp(S.MenuCursor - RowsShown / 2, 0, RowsAll - RowsShown) : 0;
		const float PanelH = 150.f * K + RowH * float(RowsShown);
		float Y = FMath::Max(40.f * K, (float(Size.Y) - PanelH) * 0.5f);
		Box(X0 - 24.f * K, Y - 24.f * K, W + 48.f * K, PanelH + 48.f * K, FLinearColor(0.03f, 0.03f, 0.06f, 0.92f), L5);
		Text(S.MenuTitle, X0, Y, Font("Bold", 36.f), Bright, 0.f, L5 + 1);
		Text(S.MenuFoot, X0 + W, Y + 12.f * K, Font("Regular", 18.f), Gold, 1.f, L5 + 1);
		if (FirstRow > 0) Text(FString::Printf(TEXT("%d more above"), FirstRow), X0 + W, Y + 44.f * K, Font("Regular", 15.f), Dim, 1.f, L5 + 1);
		Y += 70.f * K;
		for (int32 i = FirstRow; i < FirstRow + RowsShown; ++i)
		{
			const bool bHere = i == S.MenuCursor, bDim = S.MenuDim.IsValidIndex(i) && S.MenuDim[i];
			if (bHere) Box(X0 - 10.f * K, Y - 5.f * K, W + 20.f * K, RowH - 2.f * K, FLinearColor(1.f, 0.82f, 0.45f, 0.18f), L5 + 1);
			Text(S.MenuItems[i], X0, Y, Font(bHere ? "Bold" : "Regular", 20.f), bDim ? Dim : Bright, 0.f, L5 + 2);
			if (S.MenuPrices.IsValidIndex(i) && !S.MenuPrices[i].IsEmpty()) Text(S.MenuPrices[i], X0 + W, Y, Font("Bold", 20.f), bDim ? Dim : Gold, 1.f, L5 + 2);
			Y += RowH;
		}
		const int32 Below = RowsAll - FirstRow - RowsShown;
		if (Below > 0) Text(FString::Printf(TEXT("%d more below"), Below), X0 + W, Y - 6.f * K, Font("Regular", 15.f), Dim, 1.f, L5 + 1);
		Y += 14.f * K;
		if (!S.MenuMessage.IsEmpty()) Text(S.MenuMessage, X0, Y, Font("Regular", 18.f), Gold, 0.f, L5 + 1);
		Text(TEXT("Up / down: pick    Enter or Cross: choose    Backspace or Circle: leave"), X0 + W, Y + 34.f * K, Font("Regular", 15.f), Dim, 1.f, L5 + 1);
	}

	// the keys (F1), as they are now
	const FSunsetControls& C = D->GetControls();
	if (S.bHelp && !C.bOpen && S.Custody < 0.f)
	{
		auto L = [&C](ESunsetAct A) { return C.Label(A); };
		const TArray<FString> Lines = {
			TEXT("Sunset City's controls (City Sample's own: WASD or the left stick to move, the mouse or the right stick to look, its car door and drone keys)"),
			TEXT("1 pistol   2 submachine gun   3 shotgun   4 rocket launcher   5 knife   0 or ` fists        Next / previous weapon: ") + L(ESunsetAct::NextWeapon) + TEXT("  /  ") + L(ESunsetAct::PrevWeapon),
			TEXT("Shoot: ") + L(ESunsetAct::Fire) + TEXT("        Aim: ") + L(ESunsetAct::Aim) + TEXT("        Reload: ") + L(ESunsetAct::Reload) + TEXT("        Kick: ") + L(ESunsetAct::Kick),
			TEXT("Grenade: ") + L(ESunsetAct::Grenade) + TEXT("        Duck: ") + L(ESunsetAct::Duck) + TEXT("        Hostage: ") + L(ESunsetAct::Hostage) + TEXT("        Jump, climb over, or aiming on the move, roll: ") + L(ESunsetAct::Jump),
			TEXT("At a building: ") + L(ESunsetAct::HoldUp) + TEXT(" (fists: go in, or buy; a gun out: hold it up)        Graphics: ") + L(ESunsetAct::Graphics) + TEXT("        This: ") + L(ESunsetAct::Help),
			TEXT("Jobs, a taxi, and the way to a bank or a shop: ") + L(ESunsetAct::Jobs) + TEXT("        Mark a waypoint where you look: ") + L(ESunsetAct::Mark) + TEXT("        Radio (in a car): ") + L(ESunsetAct::Radio),
			TEXT("People (be anyone you have seen in the street): ") + L(ESunsetAct::People),
			TEXT("M (or F2, or hold ") + C.KeyName(EKeys::Gamepad_Special_Left) + TEXT(" on the controller): SETTINGS, the graphics and any of these keys, and City Sample's own"),
		};
		const int32 NLines = Lines.Num();
		const FSlateFontInfo F = Font("Regular", 18.f);
		float Y = float(Size.Y) - EdgeB - 100.f * K - float(NLines) * 28.f * K;
		Box(EdgeL - 10.f * K, Y - 12.f * K, 1240.f * K, float(NLines) * 28.f * K + 20.f * K, FLinearColor(0.f, 0.f, 0.f, 0.45f), L1);
		for (const FString& Line : Lines) { Text(Line, EdgeL + 4.f * K, Y, F, FLinearColor(1.f, 1.f, 1.f, 0.95f), 0.f, L1 + 1); Y += 28.f * K; }
		Text(TEXT("Graphics: ") + S.Preset, Right, EdgeT + 104.f * K, Font("Regular", 16.f), FLinearColor(1.f, 1.f, 1.f, 0.8f), 1.f, L1);
	}

	// SETTINGS (M): a list over a darkened, paused game
	if (C.bOpen)
	{
		const int32 L3 = L2 + 6;
		const FLinearColor Orange(1.f, 0.7f, 0.48f, 1.f), Dim(1.f, 1.f, 1.f, 0.55f), Bright(1.f, 1.f, 1.f, 0.95f);
		Box(0.f, 0.f, float(Size.X), float(Size.Y), FLinearColor(0.02f, 0.01f, 0.05f, 0.78f), L3);
		const float W = FMath::Min(float(Size.X) - 80.f * K, 1200.f * K), X0 = (float(Size.X) - W) * 0.5f;
		float Y = 60.f * K;
		Text(TEXT("SETTINGS"), X0, Y, Font("Bold", 40.f), Bright, 0.f, L3 + 1);
		if (C.Page == 1) Text(TEXT("City Sample's own controls"), X0 + W, Y + 14.f * K, Font("Bold", 20.f), Orange, 1.f, L3 + 1);
		Y += 64.f * K;
		const bool bPs = C.bPs;
		const FString Help = C.bWaiting ? TEXT("Press the new key or button now (M: leave it as it is)")
			: C.Page == 0 ? FString::Printf(TEXT("Up / down: pick      Enter or %s: change      M or %s: done"), bPs ? TEXT("Cross") : TEXT("A"), bPs ? TEXT("Circle") : TEXT("B"))
			: FString::Printf(TEXT("Up / down: pick      Enter or %s: change      Backspace or %s: back      M: done"), bPs ? TEXT("Cross") : TEXT("A"), bPs ? TEXT("Circle") : TEXT("B"));
		Text(Help, X0, Y, Font("Regular", 16.f), Dim, 0.f, L3 + 1);
		Y += 30.f * K;
		if (!C.Message.IsEmpty()) { Text(C.Message, X0, Y, Font("Regular", 17.f), Orange, 0.f, L3 + 1); }
		Y += 34.f * K;

		const float RowH = 34.f * K, Bottom = float(Size.Y) - EdgeB - 60.f * K;
		const int32 Fit = FMath::Max(4, int32((Bottom - Y) / RowH));
		const int32 First = FMath::Clamp(C.Cursor - Fit / 2, 0, FMath::Max(0, C.Lines.Num() - Fit));
		const float CellW = 320.f * K;
		const float CellX = X0 + W - CellW * 2.f;
		const FSlateFontInfo F = Font("Regular", 19.f), FB = Font("Bold", 16.f);
		for (int32 i = First; i < C.Lines.Num() && i < First + Fit; ++i)
		{
			const FSunsetControlsLine& Ln = C.Lines[i];
			const bool bHere = i == C.Cursor;
			if (bHere) Box(X0 - 10.f * K, Y - 4.f * K, W + 20.f * K, RowH, FLinearColor(1.f, 1.f, 1.f, 0.08f), L3 + 1);
			if (Ln.bHeading)
			{
				Text(Ln.Label, X0, Y + 6.f * K, Font("Bold", 20.f), Orange, 0.f, L3 + 2);
				for (int32 c = 0; c < Ln.NumCells; ++c) Text(Ln.Cells[c], CellX + CellW * (float(c) + 0.5f), Y + 10.f * K, FB, Dim, 0.5f, L3 + 2);
			}
			else
			{
				Text(Ln.Label, X0, Y, F, Ln.bSelectable ? Bright : Dim, 0.f, L3 + 2);
				for (int32 c = 0; c < Ln.NumCells; ++c)
				{
					const bool bCell = bHere && (C.Page == 0 || c == 0);          // (on the main page Enter changes the whole line: a key goes under KEY, a button under CONTROLLER)
					const float Cx = CellX + CellW * float(c);
					if (bCell) Box(Cx + 6.f * K, Y - 2.f * K, CellW - 12.f * K, RowH - 4.f * K, C.bWaiting ? Orange : FLinearColor(1.f, 0.7f, 0.48f, 0.35f), L3 + 2);
					Text(Ln.Cells[c], Cx + CellW * 0.5f, Y, F, bCell && C.bWaiting ? FLinearColor(0.1f, 0.05f, 0.1f, 1.f) : (Ln.bDim && c == 1 ? Dim : Bright), 0.5f, L3 + 3);
				}
			}
			Y += RowH;
		}
		return L3 + 5;
	}
	return L2 + 6;
}
