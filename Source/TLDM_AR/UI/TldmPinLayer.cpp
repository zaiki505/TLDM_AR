#include "UI/TldmPinLayer.h"
#include "UI/TldmScreen.h"
#include "AR/TldmColors.h"
#include "AR/TldmExhibitActor.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmProgress.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"

namespace
{
	constexpr float StalkLength = Dp(46.f);
	constexpr float PinSpacing = Dp(52.f);      // two touch areas of 48 with a gap
	constexpr float PinReach = Dp(28.f);        // how far from a pin a tap still counts
	constexpr float MissSeconds = 1.2f;
}

void UTldmPinLayer::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	Disc = FSlateRoundedBoxBrush(FLinearColor::White, 0.f);
	Disc.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	Bar = FSlateColorBrush(FLinearColor::White);
	MissRing = FSlateRoundedBoxBrush(FLinearColor::Transparent, 0.f, FLinearColor::White, Dp(3.f));
	MissRing.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
}

int32 UTldmPinLayer::FindPinAt(const FVector2D& Position) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = PinReach;
	for (int32 i = 0; i < Pins.Num(); ++i)
	{
		if (!Pins[i].bShown)
		{
			continue;
		}
		// The dot or the part itself: both are what the visitor means.
		const double Distance = FMath::Min(FVector2D::Distance(Position, Pins[i].Part + Pins[i].Reach), FVector2D::Distance(Position, Pins[i].Part));
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = i;
		}
	}
	return Best;
}

void UTldmPinLayer::ShowMiss(const FVector2D& Position)
{
	MissAt = Position;
	MissAge = 0.f;
}

void UTldmPinLayer::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	MissAge += InDeltaTime;

	ATldmPlayerController* PC = Controller.Get();
	const ATldmExhibitActor* Exhibit = PC ? PC->GetPlacedExhibit() : nullptr;
	const FVector2D Page(MyGeometry.GetLocalSize());
	const int32 Count = Exhibit ? Exhibit->GetHotspotCount() : 0;
	if (Pins.Num() != Count)
	{
		Pins.Reset();
		Pins.SetNum(Count);
	}
	if (Count == 0 || Page.X < 1.0)
	{
		return;
	}

	const FTldmExhibit* Data = PC->GetSelectedExhibit();
	const UTldmProgressSubsystem* Progress = PC->GetProgress();
	FVector2D Middle = FVector2D::ZeroVector;
	int32 Seen = 0;
	for (int32 i = 0; i < Count; ++i)
	{
		FPin& Pin = Pins[i];
		FVector World;
		const bool bOnScreen = Exhibit->GetHotspotWorldLocation(i, World)
			&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, World, Pin.Part, true);
		Pin.bShown = bWanted && bOnScreen && Exhibit->IsHotspotShown(i);
		Pin.bSelected = PC->GetSelectedHotspot() == i;
		Pin.bRead = PC->GetMode() == ETldmARMode::Explore && Data && Progress && Progress->IsHotspotRead(Data->Id, i);
		if (Pin.bShown)
		{
			Middle += Pin.Part;
			++Seen;
		}
		else
		{
			Pin.bPlaced = false;
		}
	}
	if (Seen == 0)
	{
		return;
	}
	Middle /= Seen;

	// Every dot leans away from the middle of the model, and upwards, where there is free space.
	TArray<FVector2D> Dots;
	Dots.SetNum(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		FVector2D Away = (Pins[i].Part - Middle).GetSafeNormal();
		Away.Y -= 0.7;
		// Straight up when the two cancel out.
		Dots[i] = Pins[i].Part + (Away.IsNearlyZero() ? FVector2D(0.0, -1.0) : Away.GetSafeNormal()) * StalkLength;
	}
	const FVector2D Low(Covered.Left + Dp(20.f), Covered.Top + Dp(20.f));
	const FVector2D High(FMath::Max(Page.X - Covered.Right - Dp(20.f), Low.X), FMath::Max(Page.Y - Covered.Bottom - Dp(20.f), Low.Y));
	for (int32 Round = 0; Round < 10; ++Round)
	{
		for (int32 A = 0; A < Count; ++A)
		{
			for (int32 B = A + 1; B < Count; ++B)
			{
				if (!Pins[A].bShown || !Pins[B].bShown)
				{
					continue;
				}
				FVector2D Gap = Dots[B] - Dots[A];
				const double Distance = Gap.Size();
				if (Distance < PinSpacing)
				{
					Gap = Distance > 1.0 ? Gap / Distance : FVector2D(1.0, 0.0);
					Dots[A] -= Gap * (PinSpacing - Distance) * 0.5;
					Dots[B] += Gap * (PinSpacing - Distance) * 0.5;
				}
			}
		}
		for (FVector2D& Dot : Dots)
		{
			Dot.X = FMath::Clamp(Dot.X, Low.X, High.X);
			Dot.Y = FMath::Clamp(Dot.Y, Low.Y, High.Y);
		}
	}
	const double Ease = 1.0 - FMath::Exp(-12.0 * InDeltaTime);
	for (int32 i = 0; i < Count; ++i)
	{
		FPin& Pin = Pins[i];
		if (!Pin.bShown)
		{
			continue;
		}
		// The selected pin sits right on its part.
		const FVector2D Target = Pin.bSelected ? FVector2D::ZeroVector : Dots[i] - Pin.Part;
		Pin.Reach = Pin.bPlaced ? FMath::Lerp(Pin.Reach, Target, Ease) : Target;
		Pin.bPlaced = true;
	}
}

int32 UTldmPinLayer::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const float Alpha = InWidgetStyle.GetColorAndOpacityTint().A;

	auto Circle = [&](const FVector2D& Centre, float Size, FLinearColor Color, int32 Layer, const FSlateBrush& Brush)
	{
		Color.A *= Alpha;
		FSlateDrawElement::MakeBox(OutDrawElements, Layer,
			AllottedGeometry.ToPaintGeometry(FVector2f(Size, Size), FSlateLayoutTransform(FVector2f(Centre - FVector2D(Size * 0.5)))),
			&Brush, ESlateDrawEffect::None, Color);
	};

	for (const FPin& Pin : Pins)
	{
		if (!Pin.bShown)
		{
			continue;
		}
		const FVector2D Dot = Pin.Part + Pin.Reach;
		const float Length = static_cast<float>(Pin.Reach.Size());
		if (Length > Dp(6.f))
		{
			const float Angle = static_cast<float>(FMath::Atan2(Pin.Reach.Y, Pin.Reach.X));
			const FVector2f Size(Length, Dp(2.f));
			const FVector2f Corner = FVector2f(Pin.Part + Pin.Reach * 0.5) - Size * 0.5f;
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Corner), FSlateRenderTransform(FQuat2D(Angle)), FVector2f(0.5f, 0.5f)),
				&Bar, ESlateDrawEffect::None, TldmColors::White(0.9f * Alpha));
			Circle(Pin.Part, Dp(6.f), TldmColors::White(), LayerId + 1, Disc);
		}
		const float Size = Dp(Pin.bSelected ? 24.f : 17.f);
		const float Ring = Dp(6.f);
		if (Pin.bSelected)
		{
			Circle(Dot, Size + Dp(16.f), TldmColors::Brass().CopyWithNewOpacity(0.45f), LayerId + 2, Disc);
		}
		Circle(Dot, Size + Ring + Dp(3.f), FLinearColor(0.f, 0.f, 0.f, 0.28f), LayerId + 3, Disc); // keeps a white ring visible on a white hull
		Circle(Dot, Size + Ring, Pin.bRead ? TldmColors::Brass() : TldmColors::White(), LayerId + 4, Disc);
		Circle(Dot, Size, Pin.bRead ? TldmColors::White() : TldmColors::Brass(), LayerId + 5, Disc);
	}
	if (MissAge < MissSeconds)
	{
		Circle(MissAt, Dp(44.f), TldmColors::White(0.85f * (1.f - FMath::Square(MissAge / MissSeconds))), LayerId + 5, MissRing);
	}
	return LayerId + 6;
}
