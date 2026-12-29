#include "UI/TldmGlass.h"
#include "Components/Image.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr float DragThreshold = 14.f;     // finger travel before a press becomes a drag
	constexpr float LensGrowX = 22.f;         // the lens outgrows the pill by this much on each side
	constexpr float LensGrowY = 18.f;
	constexpr float LensMinSeconds = 0.22f;   // a quick tap still shows the lens
	constexpr float LensArrived = 8.f;        // the lens lowers only once it is this near its tab
	constexpr float BodyLift = 1.025f;
	constexpr float MaxLeanX = 10.f;
	constexpr float MaxLeanY = 14.f;

	/** Soft limit: follows the finger at first, then resists and never passes Limit. */
	float RubberBand(float Pull, float Limit)
	{
		return Limit * Pull / (FMath::Abs(Pull) + Limit);
	}

	FLinearColor ToParam(const FVector4& V)
	{
		return FLinearColor(static_cast<float>(V.X), static_cast<float>(V.Y), static_cast<float>(V.Z), static_cast<float>(V.W));
	}

}

// ---------------------------------------------------------------------------
// Support
// ---------------------------------------------------------------------------

UMaterialInterface* TldmGlass::LoadMaterial(const TCHAR* Name)
{
	return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/UI/Materials/%s.%s"), Name, Name));
}

FLinearColor TldmGlass::ToDisplay(const FLinearColor& Color)
{
	const FColor Encoded = Color.ToFColorSRGB();
	return FLinearColor(Encoded.R / 255.f, Encoded.G / 255.f, Encoded.B / 255.f, Color.A);
}

bool TldmGlass::CanBend()
{
	static const IConsoleVariable* CopyVar = IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.CopyBackbufferToSlatePostRenderTargets"));
	return CopyVar && CopyVar->GetInt() > 0 && FPlatformMisc::SupportsBackbufferSampling() && LoadMaterial() != nullptr;
}

void TldmGlass::Lean(const FVector2D& Local, const FVector2D& Size, FVector2D& OutScale, FVector2D& OutOffset)
{
	auto Pull = [](double At, double Length)
	{
		const float FromMiddle = static_cast<float>(At - Length * 0.5);
		const float Outside = FMath::Max(FMath::Abs(FromMiddle) - static_cast<float>(Length) * 0.5f, 0.f);
		return FMath::Sign(FromMiddle) * (Outside * 0.25f + (FMath::Abs(FromMiddle) - Outside) * 0.012f);
	};
	const float LeanX = RubberBand(Pull(Local.X, Size.X), MaxLeanX);
	const float LeanY = RubberBand(Pull(Local.Y, Size.Y), MaxLeanY);
	const float StretchY = FMath::Abs(LeanY) / MaxLeanY * 0.05f;
	const float StretchX = FMath::Abs(LeanX) / MaxLeanX * 0.012f;
	OutScale = FVector2D(BodyLift + StretchX - StretchY * 0.3f, BodyLift + StretchY - StretchX);
	OutOffset = FVector2D(LeanX, LeanY);
}

void TldmGlass::Stretch(const FVector2D& Pull, const FVector2D& Size, FVector2D& OutScale, FVector2D& OutOffset)
{
	constexpr float CardSize = 160.f;  // larger both ways than this is a card
	constexpr float MaxPull = 26.f;    // layout units
	const FVector2D Body(FMath::Max(Size.X, 1.0), FMath::Max(Size.Y, 1.0));
	const float Longer = static_cast<float>(Body.GetMax());
	const float Lift = Body.GetMin() > CardSize ? -FMath::Clamp(12.f / Longer, 0.015f, 0.04f) : FMath::Clamp(12.f / Longer, 0.02f, 0.13f);

	// The first units of a pull give most, and it never runs past MaxPull.
	const float Length = static_cast<float>(Pull.Size());
	const FVector2D Along = Length > 1.f ? Pull / Length * (MaxPull * Length / (Length + 90.f)) : FVector2D::ZeroVector;
	const FVector2D Give(FMath::Min(FMath::Abs(Along.X) / Body.X, 0.16), FMath::Min(FMath::Abs(Along.Y) / Body.Y, 0.16));
	OutScale = FVector2D(1.0 + Lift + Give.X - Give.Y * 0.4, 1.0 + Lift + Give.Y - Give.X * 0.4);
	OutOffset = Along * 0.5; // half the stretch, so only the side under the pull moves out
}

// ---------------------------------------------------------------------------
// Spring
// ---------------------------------------------------------------------------

void FTldmGlassSpring::Step(float Response, float DampingRatio, float DeltaTime)
{
	const float Omega = 2.f * PI / Response;
	const float MaxStep = 1.f / 120.f;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaTime / MaxStep), 1, 12);
	const float Dt = FMath::Min(DeltaTime, MaxStep * 12.f) / Steps;
	for (int32 i = 0; i < Steps; ++i)
	{
		Velocity += (Omega * Omega * (Target - Value) - 2.f * DampingRatio * Omega * Velocity) * Dt;
		Value += Velocity * Dt;
	}
}

// ---------------------------------------------------------------------------
// Material
// ---------------------------------------------------------------------------

void FTldmGlassPiece::PushToMaterial(float ScreenScale)
{
	UImage* Picture = Image.Get();
	UMaterialInstanceDynamic* Glass = Material.Get();
	if (!Picture || !Glass || !Picture->IsVisible())
	{
		return;
	}
	const FGeometry& Geometry = Picture->GetCachedGeometry();
	const bool bNew = Geometry.GetLocalSize().X <= 0.0 && ScreenScale > 0.f;
	const FVector2D Quad = bNew ? FirstSize : FVector2D(Geometry.GetLocalSize());
	const float Theme = (bDark ? 1.f : 0.f) + (Kind == ETldmGlassKind::Inset ? 2.f : 0.f);
	const FVector4 Body = bFreeShape ? Shape
		: FVector4(0.0, 0.0, Quad.X * 0.5 - TldmGlass::Margin, Quad.Y * 0.5 - TldmGlass::Margin);
	if (Body.Z <= 0.0 || Body.W <= 0.0 || Quad.X <= 0.0)
	{
		Picture->SetRenderOpacity(0.f); // not laid out yet: the material's default look must not show
		return;
	}
	Picture->SetRenderOpacity(1.f);
	const double Limit = FMath::Min(Body.Z, Body.W);
	const double Corner = Radius < 0.f ? Limit : FMath::Min(static_cast<double>(Radius), Limit);

	Glass->SetVectorParameterValue(TEXT("Quad"), FLinearColor(Quad.X, Quad.Y, bNew ? ScreenScale : Geometry.GetAccumulatedLayoutTransform().GetScale(), Theme));
	Glass->SetVectorParameterValue(TEXT("Shape"), ToParam(Body));
	Glass->SetVectorParameterValue(TEXT("Look"), FLinearColor(Corner, TldmGlass::UnitsPerPoint, Kind == ETldmGlassKind::Panel ? 1.f : 0.f, LensRest));
	Glass->SetVectorParameterValue(TEXT("Tint"), TldmGlass::ToDisplay(Tint));
	Glass->SetVectorParameterValue(TEXT("Lens"), ToParam(Lens));
	Glass->SetVectorParameterValue(TEXT("LensMore"), FLinearColor(LensCorner, LensZoom, static_cast<float>(LensPart), BlobSoft));
	Glass->SetVectorParameterValue(TEXT("LensTint"), TldmGlass::ToDisplay(LensTint));
	Glass->SetVectorParameterValue(TEXT("State"), FLinearColor(FMath::Clamp(LensLift, 0.f, 1.f), FMath::Max(Glow.Value, 0.f), Touch.X, Touch.Y));
	Glass->SetVectorParameterValue(TEXT("Drop"), ToParam(Drop));
	if (Blobs.Num() > 0)
	{
		static const FName Names[MaxBlobs] = { TEXT("Blob0"), TEXT("Blob1"), TEXT("Blob2"), TEXT("Blob3"), TEXT("Blob4"), TEXT("Blob5") };
		for (int32 i = 0; i < MaxBlobs; ++i)
		{
			Glass->SetVectorParameterValue(Names[i], Blobs.IsValidIndex(i) ? ToParam(Blobs[i]) : FLinearColor(0.f, 0.f, 0.f, 0.f));
		}
	}
	Glass->SetVectorParameterValue(TEXT("Flat"), TldmGlass::ToDisplay(Page));
}

// ---------------------------------------------------------------------------
// Lens
// ---------------------------------------------------------------------------

int32 FTldmGlassLens::TabAt(const FVector2D& Local, const FVector2D& Size) const
{
	return FMath::Clamp(FMath::FloorToInt32(Local.X / FMath::Max(Size.X, 1.0) * Count), 0, Count - 1);
}

void FTldmGlassLens::SetWidth(float NewWidth)
{
	if (NewWidth <= 0.f || FMath::IsNearlyEqual(NewWidth, Width))
	{
		return;
	}
	Width = NewWidth;
	X.Target = TabCentre(Index);
	if (!bPlaced)
	{
		bPlaced = true;
		X.Snap(X.Target);
	}
}

void FTldmGlassLens::Select(int32 Tab)
{
	Index = FMath::Clamp(Tab, 0, Count - 1);
	X.Target = TabCentre(Index);
}

void FTldmGlassLens::Press(const FVector2D& Local, const FVector2D& Size)
{
	bPressed = true;
	bDragging = false;
	PressX = static_cast<float>(Local.X);
	SinceLift = 0.f;
	Touch = Local - Size * 0.5;
	Lift.Target = 1.f;
	Glow.Target = 1.f;
	Select(TabAt(Local, Size)); // the lens sets off at once; the choice counts when the finger lifts
}

void FTldmGlassLens::Move(const FVector2D& Local, const FVector2D& Size)
{
	Touch = Local - Size * 0.5;
	if (!bDragging && FMath::Abs(static_cast<float>(Local.X) - PressX) > DragThreshold)
	{
		bDragging = true;
	}
	if (bDragging)
	{
		X.Target = FMath::Clamp(static_cast<float>(Touch.X), TabCentre(0), TabCentre(Count - 1));
		Index = TabAt(Local, Size);
	}
}

int32 FTldmGlassLens::Release(const FVector2D& Local, const FVector2D& Size)
{
	bPressed = false;
	bDragging = false;
	Glow.Target = 0.f;
	Select(TabAt(Local, Size));
	return Index;
}

void FTldmGlassLens::Cancel(int32 Tab)
{
	bPressed = false;
	bDragging = false;
	Glow.Target = 0.f;
	Select(Tab);
}

void FTldmGlassLens::Tick(float DeltaTime)
{
	SinceLift += DeltaTime;
	X.Step(bDragging ? 0.2f : 0.4f, 0.85f, DeltaTime);
	// Lower only on arrival. Lowering on the way looks like two animations.
	if (!bPressed && Lift.Target > 0.f && SinceLift >= LensMinSeconds && FMath::Abs(X.Target - X.Value) < LensArrived)
	{
		Lift.Target = 0.f;
	}
	Lift.Step(0.25f, 1.f, DeltaTime);
	// Longer while it travels fast.
	Squash.Target = FMath::Min(FMath::Abs(X.Velocity) / FMath::Max(Width * 6.f, 1.f), 1.f) * 0.15f;
	Squash.Step(0.2f, 0.7f, DeltaTime);
	Glow.Step(Glow.Target > 0.f ? 0.1f : 0.5f, 1.f, DeltaTime);
}

FVector4 FTldmGlassLens::GetRect(float BarHeight, float InsetX, float InsetY) const
{
	const float Up = FMath::Clamp(Lift.Value, 0.f, 1.f);
	return FVector4(X.Value, 0.f,
		(Width / Count * 0.5f - InsetX + LensGrowX * Grow * Up) * (1.f + Squash.Value),
		(BarHeight * 0.5f - InsetY + LensGrowY * Grow * Up) * (1.f - Squash.Value * 0.7f));
}
