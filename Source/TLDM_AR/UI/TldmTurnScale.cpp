#include "UI/TldmTurnScale.h"
#include "UI/TldmScreen.h"
#include "AR/TldmColors.h"
#include "Brushes/SlateColorBrush.h"
#include "Rendering/DrawElements.h"

namespace
{
	constexpr int32 ScaleMarks = 80;            // around the full ring; every fifth one is long
	constexpr float ScaleRadius = Dp(165.f);
	constexpr float ScaleDepth = Dp(16.f);      // how far the ring's front hangs below its sides
}

void UTldmTurnScale::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	Bar = FSlateColorBrush(FLinearColor::White);
}

int32 UTldmTurnScale::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const float Alpha = InWidgetStyle.GetColorAndOpacityTint().A;
	const float Middle = static_cast<float>(AllottedGeometry.GetLocalSize().X) * 0.5f;

	auto Mark = [&](float X, float Y, float Width, float Height, float Opacity)
	{
		FLinearColor Color = TldmColors::Ink();
		Color.A = Opacity * Alpha;
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
			AllottedGeometry.ToPaintGeometry(FVector2f(Width, Height), FSlateLayoutTransform(FVector2f(X - Width * 0.5f, Y))),
			&Bar, ESlateDrawEffect::None, Color);
	};

	for (int32 i = 0; i < ScaleMarks; ++i)
	{
		const float Angle = FMath::DegreesToRadians(i * 360.f / ScaleMarks - Yaw);
		const float Front = FMath::Cos(Angle);
		if (Front > 0.05f) // the back half of the ring is hidden
		{
			Mark(Middle + FMath::Sin(Angle) * ScaleRadius, Dp(6.f) + Front * ScaleDepth, Dp(1.6f), Dp(i % 5 ? 7.f : 13.f), 0.5f * FMath::Min(1.f, Front * 3.f));
		}
	}
	Mark(Middle, Dp(6.f) + ScaleDepth, Dp(4.f), Dp(13.f), 1.f); // which way the vehicle faces
	return LayerId + 1;
}
