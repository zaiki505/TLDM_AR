#include "UI/TldmSplashScreen.h"
#include "AR/TldmColors.h"
#include "Core/TldmGameInstance.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

void UTldmSplashScreen::BuildUI(UCanvasPanel* Root)
{
	// Everything is placed from the middle of the screen, as Android places the launch image.
	// Tools/LaunchImage/make_launch_image.py uses the same numbers. Change both together.
	constexpr float Waterline = 80.f;           // dp below the middle
	const FAnchors Middle(0.5f, 0.5f);
	const FString Ship = TEXT("vehicles/patrol-vessel_navy-grey_side");
	UCanvasPanel* Scene = MakeScenery();
	AddToCanvas(Root, Scene, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	// The same in both themes, because the launch image cannot know the theme.
	AddToCanvas(Scene, MakeBox(TldmColors::Hex(0xC3D2DD), 0.f, FMargin(0.f)), FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	AddToCanvas(Scene, MakeGradient(TldmColors::Hex(0xC3D2DD), TldmColors::Hex(0xE6ECF0)), FAnchors(0.f, 0.5f, 1.f, 0.5f),
		FMargin(0.f, Dp(Waterline - 470.f), 0.f, Dp(470.f)));
	if (UImage* Name = MakePicture(TEXT("ui/name"), Dp(360.f), TldmColors::Navy()))
	{
		AddToCanvas(Scene, Name, Middle, FMargin(Dp(-180.f), Dp(-338.f), 0.f, 0.f), FVector2D::ZeroVector, true);
	}
	if (UImage* Vehicle = MakePicture(Ship, Dp(430.f)))
	{
		AddToCanvas(Scene, Vehicle, Middle, FMargin(Dp(-216.f), Dp(Waterline - 163.f), 0.f, 0.f), FVector2D::ZeroVector, true);
	}

	UCanvasPanel* Sea = MakeScenery();
	AddToCanvas(Sea, MakeBox(TldmColors::Navy(), 0.f, FMargin(0.f)), FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	AddToCanvas(Sea, MakeGradient(TldmColors::SeaTop(), TldmColors::Navy()), FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(0.f, 0.f, 0.f, Dp(210.f)));
	// The small picture, enlarged: soft, like a reflection.
	if (UImage* Mirror = MakePicture(TEXT("vehicles/patrol-vessel_navy-grey_small"), Dp(430.f), TldmColors::White(0.1f)))
	{
		Mirror->SetRenderScale(FVector2D(1.f, -1.f));
		AddToCanvas(Sea, Mirror, FAnchors(0.5f, 0.f), FMargin(Dp(-216.f), Dp(-76.f), 0.f, 0.f), FVector2D::ZeroVector, true);
	}
	AddToCanvas(Scene, Sea, FAnchors(0.f, 0.5f, 1.f, 1.f), FMargin(0.f, Dp(Waterline), 0.f, 0.f));

	UVerticalBox* Lines = MakeVBox();
	AddV(Lines, MakeText(TEXT("Royal Malaysian Navy Museum"), 19.f, TldmColors::White(), ETldmFont::Title, false));
	AddV(Lines, MakeText(FString::Printf(TEXT("Version %s, by JEVENGERS"), *UTldmGameInstance::GetAppVersion()), 16.f, TldmColors::GlassMute(), ETldmFont::Text, false),
		FMargin(0.f, Dp(2.f), 0.f, 0.f));
	Lines->SetRenderOpacity(0.f);
	Words = Lines;
	AddToCanvas(Scene, Lines, FAnchors(0.f, 1.f), FMargin(Dp(20.f), Dp(-40.f), 0.f, 0.f), FVector2D(0.f, 1.f), true);
}

void UTldmSplashScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Time += InDeltaTime;
	if (Words)
	{
		Words->SetRenderOpacity(FMath::Clamp((Time - 0.2f) / 0.5f, 0.f, 1.f));
	}
}
