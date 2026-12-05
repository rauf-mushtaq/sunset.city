// The HUD, drawn with Slate over the game: money and wanted stars at the top right, health at the bottom left, the weapon, its rounds and a
// crosshair on foot, a bar while a hold-up or an arrest is under way, and big words (BUSTED, WASTED) in the middle.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class ASunsetCityDirector;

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
