#include "UI/TldmHomeScreen.h"
#include "AR/TldmColors.h"
#include "Core/TldmGameInstance.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmProgress.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

namespace
{
	// Heights of the lower part in dp. Everything is measured from the bottom of the screen, where the thumb is.
	constexpr float DeckHeight = 344.f;
	constexpr float DeckHeightWithUpdate = 388.f;

	/** Where a vehicle's picture stands, measured from the left edge and from the waterline, in dp. */
	struct FHomePlace
	{
		float Width;
		float Left;
		float Rise;
		float ShadowLeft;
	};
	FHomePlace HomePlaceOf(const FTldmExhibit& Exhibit)
	{
		return Exhibit.IsShip() ? FHomePlace{ 430.f, -36.f, 163.f, 0.f }
			: Exhibit.IsPlane() ? FHomePlace{ 400.f, -22.f, 160.f, 90.f } : FHomePlace{ 440.f, -38.f, 169.f, 120.f };
	}

	FString HomeTitleOf(const FTldmExhibit& Exhibit)
	{
		return Exhibit.IsShip() ? FString(TEXT("Put a navy ship\non your table"))
			: FString::Printf(TEXT("%s a %s\non your table"), Exhibit.IsPlane() ? TEXT("Park") : TEXT("Land"), *Exhibit.GetShortName());
	}
}

void UTldmHomeScreen::BuildUI(UCanvasPanel* Root)
{
	Scenery = MakeScenery();
	AddToCanvas(Root, Scenery, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	AddBackdropCapture(Root); // the buttons on the sea bend this picture
	Front = MakeCanvas();
	AddToCanvas(Root, MakeSafe(Front, true, false), FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	Rebuild(false);
}

bool UTldmHomeScreen::IsUpdateWaiting() const
{
	const UTldmGameInstance* GI = GetTldmGameInstance();
	return GI && GI->GetUpdateState() == ETldmUpdateState::Available && !GI->bUpdateBannerDismissed;
}

void UTldmHomeScreen::Rebuild(bool bArriving)
{
	ATldmPlayerController* PC = GetAppController();
	const UTldmGameInstance* GI = GetTldmGameInstance();
	const int32 Index = PC ? PC->GetSelectedIndex() : 0;
	const FTldmExhibit* Exhibit = GI ? GI->GetExhibit(Index) : nullptr;
	Scenery->ClearChildren();
	Front->ClearChildren();
	if (!Exhibit || !PC)
	{
		return;
	}
	SeenUpdateRevision = GI->GetUpdateRevision();
	const bool bUpdate = IsUpdateWaiting();
	const bool bShip = Exhibit->IsShip();
	const float Deck = Dp(bUpdate ? DeckHeightWithUpdate : DeckHeight);
	const FHomePlace Spot = HomePlaceOf(*Exhibit);
	const FTldmSkin* Skin = PC->GetProgress() ? PC->GetProgress()->GetSelectedSkin(Exhibit->Id) : nullptr;
	const FString PictureName = FString::Printf(TEXT("vehicles/%s_%s_side"), *Exhibit->Id, Skin ? *Skin->Id : TEXT("navy-grey"));
	const FAnchors Bottom(0.f, 1.f, 1.f, 1.f);
	const FAnchors BottomLeft(0.f, 1.f);

	// ---- Scenery: sky, vehicle, and the sea or the deck in front of it -----------------------
	AddToCanvas(Scenery, MakeGradient(TldmColors::SkyA(), TldmColors::SkyB()), FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f, 0.f, 0.f, Deck));

	UCanvasPanel* Floor = MakeScenery();
	AddToCanvas(Floor, MakeBox(bShip ? TldmColors::Navy() : TldmColors::DeckLow(), 0.f, FMargin(0.f)), FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));
	AddToCanvas(Floor, MakeGradient(bShip ? TldmColors::SeaTop() : TldmColors::DeckTop(), bShip ? TldmColors::Navy() : TldmColors::DeckLow()),
		FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(0.f, 0.f, 0.f, Dp(210.f)));
	if (bShip)
	{
		// The small picture, enlarged: soft, like a reflection.
		if (UImage* Mirror = MakePicture(PictureName.Replace(TEXT("_side"), TEXT("_small")), Dp(Spot.Width), TldmColors::White(0.1f)))
		{
			Mirror->SetRenderScale(FVector2D(1.f, -1.f));
			Place(Floor, Mirror, Spot.Left, -76.f);
		}
	}
	UImage* Vehicle = MakePicture(PictureName, Dp(Spot.Width));
	auto AddVehicle = [this, Vehicle, &Spot, Deck, &BottomLeft, bArriving]()
	{
		if (Vehicle)
		{
			AddToCanvas(Scenery, Vehicle, BottomLeft, FMargin(Dp(Spot.Left), -Deck - Dp(Spot.Rise), 0.f, 0.f), FVector2D::ZeroVector, true);
			if (bArriving)
			{
				SetSpringFeel(Vehicle, 120.f, 22.f); // no rebound: these are heavy
				SnapSpring(Vehicle, FVector2D(1.f, 1.f), FVector2D(Dp(70.f), 0.f));
				SetSpringTarget(Vehicle, FVector2D(1.f, 1.f));
			}
		}
	};
	if (bShip)
	{
		AddVehicle(); // the sea covers the hull below the waterline
	}
	AddToCanvas(Scenery, Floor, Bottom, FMargin(0.f, -Deck, 0.f, Deck));
	if (!bShip)
	{
		if (UImage* Shadow = MakePicture(TEXT("ui/shadow"), Dp(256.f), TldmColors::Hex(0x060E1A, 0.55f)))
		{
			// The ellipse fills 200 x 28 of the picture's 256 x 64.
			AddToCanvas(Scenery, Shadow, BottomLeft, FMargin(Dp(Spot.ShadowLeft - 28.f), -Deck - Dp(10.f), Dp(256.f), Dp(32.f)));
		}
		AddVehicle();
	}

	// ---- Title ----------------------------------------------------------------------------------
	UVerticalBox* Head = MakeVBox();
	AddV(Head, MakeText(TEXT("Royal Malaysian Navy Museum, Melaka"), 15.f, TldmColors::Ink(), ETldmFont::TextBold));
	AddV(Head, MakeText(HomeTitleOf(*Exhibit), bUpdate ? 31.f : 34.f, TldmColors::Ink(), ETldmFont::Title), FMargin(0.f, Dp(12.f), 0.f, 0.f));
	AddToCanvas(Front, Head, FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(Dp(20.f), Dp(12.f), Dp(20.f), 0.f), FVector2D::ZeroVector, true);

	// ---- Name, the two actions, and the other vehicles -----------------------------------------------
	UVerticalBox* Lower = MakeVBox();
	if (bUpdate)
	{
		AddV(Lower, MakeUpdateBar(), FMargin(0.f, 0.f, 0.f, Dp(16.f)));
	}
	AddV(Lower, MakeText(Exhibit->Name, 24.f, TldmColors::White(), ETldmFont::Title, false));
	AddV(Lower, MakeText(Exhibit->Era, 16.f, TldmColors::GlassMute(), ETldmFont::Text, false), FMargin(0.f, Dp(1.f), 0.f, 0.f));
	UHorizontalBox* Actions = MakeHBox();
	AddShare(Actions, MakeMainButton(TEXT("ar"), TEXT("Start in AR"), [PC]() { PC->LaunchAR(); }, true), 1.7f);
	AddShare(Actions, MakeSizeBox(MakeLiquidButton(MakeButton(MakeLabel(FString(), TEXT("Details"), 16.5f, TldmColors::White()), TldmColors::Clear(), Dp(14.f), FMargin(0.f),
		[PC, Index]() { PC->OpenExhibit(Index); }), Dp(14.f)), 0.f, Dp(50.f)), 1.f, FMargin(Dp(12.f), 0.f, 0.f, 0.f));
	AddV(Lower, Actions, FMargin(0.f, Dp(bUpdate ? 14.f : 18.f), 0.f, Dp(16.f)));
	AddV(Lower, MakePicker());
	AddToCanvas(Front, Lower, Bottom, FMargin(Dp(20.f), -Deck + Dp(bUpdate ? 16.f : 24.f), Dp(20.f), 0.f), FVector2D::ZeroVector, true);
}

UWidget* UTldmHomeScreen::MakeUpdateBar()
{
	UTldmGameInstance* GI = GetTldmGameInstance();
	UHorizontalBox* Row = MakeHBox();
	AddH(Row, MakeText(FString::Printf(TEXT("Version %s is ready"), *GI->GetLatestVersion()), 16.f, TldmColors::Navy(), ETldmFont::TextBold), FMargin(0.f), true);
	AddH(Row, MakeSizeBox(MakeGlassButton(MakeButton(MakeLabel(FString(), TEXT("Download"), 15.f, TldmColors::OnBrass()), TldmColors::Clear(), Dp(12.f), FMargin(Dp(14.f), 0.f),
		[GI]() { GI->OpenUpdateDownload(); }), Dp(12.f), TldmColors::Hex(0xDDE4E9), TldmColors::BrassGlass()), 0.f, Dp(48.f)), FMargin(Dp(8.f), 0.f, 0.f, 0.f));
	AddH(Row, MakeSizeBox(MakeButton(MakeLabel(TEXT("close"), FString(), 0.f, TldmColors::Navy(), Dp(24.f)), TldmColors::Clear(), Dp(24.f), FMargin(0.f),
		[this, GI]()
		{
			GI->bUpdateBannerDismissed = true;
			Rebuild(false);
		}), Dp(48.f), Dp(48.f)));
	return MakeBox(TldmColors::Hex(0xDDE4E9), Dp(16.f), FMargin(Dp(16.f), Dp(8.f), Dp(4.f), Dp(8.f)), Row);
}

UWidget* UTldmHomeScreen::MakePicker()
{
	ATldmPlayerController* PC = GetAppController();
	const UTldmGameInstance* GI = GetTldmGameInstance();
	const UTldmProgressSubsystem* Progress = PC->GetProgress();
	UHorizontalBox* Row = MakeHBox();
	const TArray<FTldmExhibit>& Exhibits = GI->GetExhibits();
	for (int32 i = 0; i < Exhibits.Num(); ++i)
	{
		const bool bChosen = i == PC->GetSelectedIndex();
		const FTldmSkin* Skin = Progress ? Progress->GetSelectedSkin(Exhibits[i].Id) : nullptr;
		UOverlay* Cell = MakeOverlay();
		if (UImage* Picture = MakePicture(FString::Printf(TEXT("vehicles/%s_%s_small"), *Exhibits[i].Id, Skin ? *Skin->Id : TEXT("navy-grey")), Dp(94.f)))
		{
			AddToOverlay(Cell, Picture, HAlign_Center, VAlign_Top, FMargin(0.f, Dp(-5.f), 0.f, 0.f));
		}
		AddToOverlay(Cell, MakeText(Exhibits[i].GetShortName(), 13.5f, bChosen ? TldmColors::Navy() : TldmColors::White(), ETldmFont::TextBold, false, ETextJustify::Center),
			HAlign_Center, VAlign_Bottom, FMargin(0.f, 0.f, 0.f, Dp(3.f)));
		// Every third is as wide as the others whatever its name, so the row does not jump.
		AddH(Row, MakeLiquidButton(MakeButton(MakeSizeBox(Cell, 0.f, Dp(70.f)), TldmColors::Clear(), Dp(14.f), FMargin(0.f),
			[this, PC, i]()
			{
				if (i != PC->GetSelectedIndex())
				{
					PC->SelectExhibit(i);
					Rebuild(true);
				}
			}), Dp(14.f), bChosen ? TldmColors::Hex(0xDDE4E9, 0.8f) : TldmColors::Clear()), FMargin(i > 0 ? Dp(12.f) : 0.f, 0.f, 0.f, 0.f), true);
	}
	return Row;
}

void UTldmHomeScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (GI && Scenery && GI->GetUpdateRevision() != SeenUpdateRevision)
	{
		Rebuild(false);
	}
}
