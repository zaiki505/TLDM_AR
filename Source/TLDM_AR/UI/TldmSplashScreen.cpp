#include "UI/TldmSplashScreen.h"
#include "AR/TldmColors.h"
#include "Core/TldmGameInstance.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

namespace
{
	// Same navy as the Android launch image, so the hand-over is invisible.
	FLinearColor SplashNavy() { return FLinearColor(FColor(16, 33, 61)); }

	float EaseOutBack(float T)
	{
		// Slight overshoot gives the logo a soft "settle".
		const float C1 = 1.70158f;
		const float C3 = C1 + 1.f;
		const float X = FMath::Clamp(T, 0.f, 1.f) - 1.f;
		return 1.f + C3 * X * X * X + C1 * X * X;
	}
}

void UTldmSplashScreen::BuildUI(UCanvasPanel* Root)
{
	AddToCanvas(Root, MakeBox(SplashNavy(), 0.f, FMargin(0.f)), FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	UVerticalBox* Center = MakeVBox();
	Logo = MakeIconBadge(TEXT("anchor"), 110.f, 190.f, 56.f, TldmColors::White(0.08f), TldmColors::Brass());
	AddV(Center, Logo, FMargin(0.f, 0.f, 0.f, 40.f), HAlign_Center);

	UVerticalBox* Text = MakeVBox();
	AddV(Text, MakeText(TEXT("TLDM AR"), 64, TldmColors::White(), true, false, ETextJustify::Center), FMargin(0.f), HAlign_Center);
	AddV(Text, MakeText(TEXT("Royal Malaysian Navy Museum"), 24, TldmColors::White(0.75f), false, false, ETextJustify::Center),
		FMargin(0.f, 10.f, 0.f, 0.f), HAlign_Center);
	Dots = MakeText(TEXT("o  o  o"), 26, TldmColors::Brass(), true, false, ETextJustify::Center);
	AddV(Text, Dots, FMargin(0.f, 40.f, 0.f, 0.f), HAlign_Center);
	Titles = Text;
	AddV(Center, Text, FMargin(0.f), HAlign_Center);

	AddToCanvas(Root, Center, FAnchors(0.5f, 0.45f), FMargin(0.f), FVector2D(0.5f, 0.5f), true);

	UVerticalBox* Footer = MakeVBox();
	AddV(Footer, MakeText(TEXT("JEVENGERS  \u00B7  BITM3113"), 17, TldmColors::White(0.5f), true, false, ETextJustify::Center), FMargin(0.f), HAlign_Center);
	AddV(Footer, MakeText(FString::Printf(TEXT("Version %s"), *UTldmGameInstance::GetAppVersion()), 16, TldmColors::White(0.35f), false, false,
		ETextJustify::Center), FMargin(0.f, 6.f, 0.f, 0.f), HAlign_Center);
	AddToCanvas(Root, Footer, FAnchors(0.5f, 1.f), FMargin(0.f, -60.f, 0.f, 0.f), FVector2D(0.5f, 1.f), true);

	Logo->SetRenderScale(FVector2D(0.7f, 0.7f));
	Logo->SetRenderOpacity(0.f);
	Titles->SetRenderOpacity(0.f);
}

void UTldmSplashScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Time += InDeltaTime;

	// Logo pops in first, then the titles fade up a moment later.
	const float LogoAlpha = FMath::Clamp(Time / 0.6f, 0.f, 1.f);
	const float Scale = FMath::Lerp(0.7f, 1.f, EaseOutBack(LogoAlpha));
	if (Logo)
	{
		Logo->SetRenderScale(FVector2D(Scale, Scale));
		Logo->SetRenderOpacity(LogoAlpha);
	}
	if (Titles)
	{
		const float TitleAlpha = FMath::Clamp((Time - 0.35f) / 0.5f, 0.f, 1.f);
		Titles->SetRenderOpacity(TitleAlpha);
		Titles->SetRenderTranslation(FVector2D(0.f, 20.f * (1.f - TitleAlpha)));
	}
	if (Dots)
	{
		static const TCHAR* Frames[] = { TEXT("O  o  o"), TEXT("o  O  o"), TEXT("o  o  O") };
		Dots->SetText(FText::FromString(Frames[static_cast<int32>(Time * 3.f) % 3]));
	}
}
