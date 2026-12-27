#pragma once
#include "Widgets/SLeafWidget.h"

class ALakeController;
class SLakeHUD : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLakeHUD) {}
        SLATE_ARGUMENT(TWeakObjectPtr<ALakeController>, Player)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&,
        FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const override;
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(960,540); }
private:
    TWeakObjectPtr<ALakeController> Player;
    FSlateBrush RodBrushes[4];
    FSlateBrush FishBrushes[3];
    FSlateBrush HudBrushes[4];
};
