// The HUD, drawn with Slate over the game: money and wanted stars at the top right, health at the bottom left, the weapon, its rounds and a
// crosshair on foot, a bar while a hold-up or an arrest is under way, and big words (BUSTED, WASTED) in the middle.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class ASunsetCityDirector;

// Where the things you can say are on the screen, in shares of its width and height (the picture and the mouse go by the same): a column at the
// right, its foot at eight tenths of the way down.
struct FSunsetTalkRows
{
	static constexpr float Left = 0.575f;
	static constexpr float Wide = 0.38f;
	static constexpr float Tall = 0.0445f;
	static constexpr float Step = 0.0515f;
	static constexpr float Foot = 0.80f;
	static float Top(int32 Row, int32 Num) { return Foot - Step * float(Num - Row); }
	// The row at this place on the screen, or -1.
	static int32 At(const FVector2D& Share, int32 Num)
	{
		if (Share.X < double(Left) || Share.X > double(Left + Wide)) return -1;
		for (int32 i = 0; i < Num; ++i) if (Share.Y >= double(Top(i, Num)) && Share.Y < double(Top(i, Num) + Step)) return i;
		return -1;
	}
};

class SSunsetCityHud : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSunsetCityHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ASunsetCityDirector>, Director)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(64.f, 64.f); }

private:
	EActiveTimerReturnType Redraw(double InCurrentTime, float InDeltaTime);
	TWeakObjectPtr<ASunsetCityDirector> Director;
};
