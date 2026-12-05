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
	const FVector2D Size = G.GetLocalSize();
	const float K = FMath::Max(0.5f, float(Size.Y) / 1080.f);
	const float Now = float(FPlatformTime::Seconds());
	static const FSlateColorBrush White(FLinearColor::White);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Font = [K](const ANSICHAR* Kind, float Pt) { return FCoreStyle::GetDefaultFontStyle(Kind, FMath::Max(8, FMath::RoundToInt(Pt * K))); };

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

	const int32 L0 = LayerId + 1, L1 = LayerId + 3, L2 = LayerId + 5;

	// being hit: the screen reddens
	if (S.Hurt > 0.f) Box(0.f, 0.f, float(Size.X), float(Size.Y), FLinearColor(0.6f, 0.f, 0.f, 0.28f * S.Hurt), L0);
	if (S.Health < 30.f) Box(0.f, 0.f, float(Size.X), float(Size.Y), FLinearColor(0.4f, 0.f, 0.f, 0.12f + 0.06f * FMath::Sin(Now * 5.f)), L0);

	// money, and the stars under it
	const float Right = float(Size.X) - 40.f * K;
	Text(TEXT("$") + FText::AsNumber(S.Money).ToString(), Right, 26.f * K, Font("Bold", 34.f), FLinearColor(0.55f, 0.92f, 0.5f), 1.f, L1);
	if (S.Wanted > 0)
	{
		const float R = 15.f * K, Step = 36.f * K;
		const bool bBlink = !S.bSeen && FMath::Frac(Now * 1.4f) < 0.5f;         // (they cannot see you: the stars blink while they look)
		for (int32 i = 0; i < 5; ++i)
		{
			const float Cx = Right - R - float(4 - i) * Step, Cy = 92.f * K;
			const bool bOn = i < S.Wanted;
			Star(Cx + 2.f * K, Cy + 2.f * K, R, FLinearColor(0.f, 0.f, 0.f, 0.5f), bOn, L1);
			Star(Cx, Cy, R, bOn ? (bBlink ? FLinearColor(0.55f, 0.6f, 0.7f, 0.8f) : FLinearColor(1.f, 1.f, 1.f, 1.f)) : FLinearColor(1.f, 1.f, 1.f, 0.25f), bOn, L1 + 1);
		}
	}

	// health
	const float HX = 40.f * K, HY = float(Size.Y) - 56.f * K, HW = 280.f * K, HH = 10.f * K;
	Box(HX - 2.f * K, HY - 2.f * K, HW + 4.f * K, HH + 4.f * K, FLinearColor(0.f, 0.f, 0.f, 0.5f), L1);
	Box(HX, HY, HW * FMath::Clamp(S.Health / 100.f, 0.f, 1.f), HH, S.Health < 30.f ? FLinearColor(0.9f, 0.2f, 0.15f) : FLinearColor(0.4f, 0.85f, 0.4f), L1 + 1);

	// on foot: the weapon, its rounds, grenades, and the crosshair
	if (S.bOnFoot)
	{
		const float BY = float(Size.Y) - 72.f * K;
		Text(S.Weapon, Right, BY - 34.f * K, Font("Bold", 16.f), FLinearColor(1.f, 0.85f, 0.45f, 0.95f), 1.f, L1);
		if (S.bShowAmmo)
		{
			const FString A = S.bReloading ? FString(TEXT("RELOADING")) : S.Spare < 0 ? FString::Printf(TEXT("%d"), S.Ammo) : FString::Printf(TEXT("%d / %d"), S.Ammo, S.Spare);
			Text(A, Right, BY, Font("Bold", S.bReloading ? 20.f : 28.f), FLinearColor(1.f, 1.f, 1.f, 0.9f), 1.f, L1);
		}
		Text(FString::Printf(TEXT("GRENADES %d"), S.Grenades), Right, BY + 36.f * K, Font("Regular", 14.f), FLinearColor(1.f, 1.f, 1.f, S.Grenades > 0 ? 0.8f : 0.35f), 1.f, L1);
		if (S.bHostage) Text(TEXT("HOSTAGE: the police hold their fire   T: let go"), float(Size.X) * 0.5f, float(Size.Y) - 120.f * K, Font("Bold", 18.f), FLinearColor(1.f, 0.6f, 0.3f), 0.5f, L1);
		if (S.bDucking) Text(TEXT("DUCKING"), HX, HY - 30.f * K, Font("Bold", 14.f), FLinearColor(1.f, 1.f, 1.f, 0.8f), 0.f, L1);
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

	// big words in the middle, and a line under them
	if (S.BigTime > 0.f && !S.Big.IsEmpty())
	{
		const bool bBad = S.Big == TEXT("BUSTED") || S.Big == TEXT("WASTED");
		const float A = FMath::Clamp(S.BigTime, 0.f, 1.f);
		Text(S.Big, float(Size.X) * 0.5f, float(Size.Y) * 0.34f, Font("Bold", bBad ? 96.f : 64.f), bBad ? FLinearColor(0.85f, 0.12f, 0.1f, A) : FLinearColor(1.f, 0.85f, 0.45f, A), 0.5f, L2);
	}
	if (S.SmallTime > 0.f && !S.Small.IsEmpty())
	{
		Text(S.Small, float(Size.X) * 0.5f, float(Size.Y) * 0.34f + 120.f * K, Font("Regular", 24.f), FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(S.SmallTime, 0.f, 1.f)), 0.5f, L2);
	}

	// the keys (F1)
	if (S.bHelp)
	{
		static const TCHAR* Lines[] = {
			TEXT("Sunset City keys (City Sample's own: WASD, mouse, Shift sprint, C car in and out, X drone)"),
			TEXT("1 pistol   2 submachine gun   3 shotgun   4 rocket launcher   5 knife   0 or ` fists   (mouse wheel: next)"),
			TEXT("Left mouse: shoot, punch or stab        Right mouse: aim        R: reload        Q: kick"),
			TEXT("G: throw a grenade        Left Ctrl: duck        T: grab someone as a hostage, or let go"),
			TEXT("E: hold up the shop or cash machine you face        9 or F10: graphics        H or F1: hide this"),
			TEXT("Pad: RT shoot, LT aim, X reload, B kick, RB grenade, d-pad left/right weapon, d-pad down hostage, R3 duck"),
		};
		const int32 NLines = UE_ARRAY_COUNT(Lines);
		const FSlateFontInfo F = Font("Regular", 18.f);
		float Y = float(Size.Y) - 100.f * K - float(NLines) * 28.f * K;
		Box(30.f * K, Y - 12.f * K, 1060.f * K, float(NLines) * 28.f * K + 20.f * K, FLinearColor(0.f, 0.f, 0.f, 0.45f), L1);
		for (const TCHAR* Line : Lines) { Text(Line, 44.f * K, Y, F, FLinearColor(1.f, 1.f, 1.f, 0.95f), 0.f, L1 + 1); Y += 28.f * K; }
		Text(TEXT("Graphics: ") + S.Preset, Right, 130.f * K, Font("Regular", 16.f), FLinearColor(1.f, 1.f, 1.f, 0.8f), 1.f, L1);
	}
	return L2 + 2;
}
