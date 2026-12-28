#include "UI/TldmHomeScreen.h"
#include "AR/TldmColors.h"
#include "AR/TldmPreviewStudio.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmGameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/TextureRenderTarget2D.h"

namespace
{
	constexpr float PageSide = 36.f; // left and right page margin
	constexpr float StripRoom = 8.f; // above and below the cards, which wobble when they are pressed
	constexpr float PageGap = 44.f; // vertical rhythm between sections
}

void UTldmHomeScreen::BuildUI(UCanvasPanel* Root)
{
	ATldmPlayerController* PC = GetAppController();
	const UTldmGameInstance* GI = GetTldmGameInstance();
	const int32 Featured = GI ? GI->GetFeaturedIndex() : INDEX_NONE;

	UVerticalBox* Column = MakePageColumn(Root, TldmColors::Bone());
	UVerticalBox* Content = MakeScrollContent(Column, FMargin(PageSide, 24.f, PageSide, 40.f + NavBarReserve));

	AddV(Content, MakeHeader());

	BannerSlot = MakeVBox();
	AddV(Content, BannerSlot);
	RefreshUpdateBanner();

	// ---- Intro -----------------------------------------------------------------
	AddV(Content, MakeText(TEXT("AUGMENTED REALITY TOUR"), 17, TldmColors::BrassDark(), true, false), FMargin(0.f, PageGap, 0.f, 8.f));
	AddV(Content, MakeText(TEXT("Step aboard Malaysia's naval heritage."), 46, TldmColors::Heading(), true));
	AddV(Content, MakeText(TEXT("Bring historic ships and aircraft onto any table, look inside their systems, then take the controls."),
		23, TldmColors::Muted()), FMargin(0.f, 12.f, 0.f, 28.f));

	// ---- Hero + primary action ---------------------------------------------------
	if (Featured != INDEX_NONE)
	{
		AddV(Content, MakeHeroCard(Featured));
		AddV(Content, MakeSizeBox(MakeGlassButton(MakeIconButton(TEXT("ar"), TEXT("Explore in AR"), 28, 46.f, TldmColors::Clear(), TldmColors::White(),
			FMargin(0.f), 30.f,
			[PC, Featured]()
			{
				if (PC)
				{
					PC->SelectExhibit(Featured);
					PC->LaunchAR();
				}
			}), 30.f, TldmColors::Bone(), BrassGlass()), 0.f, 112.f), FMargin(0.f, 20.f, 0.f, 0.f));
	}

	// ---- The fleet ---------------------------------------------------------------
	AddV(Content, MakeSectionHeader(TEXT("The fleet"), TEXT("Featured exhibits"), TEXT("See all"),
		[PC]() { if (PC) { PC->ShowScreen(ETldmScreen::Collection); } }), FMargin(0.f, PageGap, 0.f, 18.f));
	AddV(Content, MakeFleetStrip(), FMargin(-PageSide, -StripRoom)); // cards run off the edge of the screen instead of stopping at the margin

	// ---- How it works ----------------------------------------------------------
	AddV(Content, MakeSectionHeader(TEXT("How it works"), TEXT("Get your bearings")), FMargin(0.f, PageGap, 0.f, 18.f));
	UVerticalBox* Steps = MakeVBox();
	AddV(Steps, MakeInfoRow(TEXT("camera"), TEXT("Turn on the camera"),
		TEXT("Point at a table or floor. When the ring turns cyan, tap to place the exhibit. Leave it off to use the virtual scene.")));
	AddV(Steps, MakeInfoRow(TEXT("explore"), TEXT("Level 1: Explore"),
		TEXT("Place the exhibit, resize it and turn it left and right. Tap the brass pins to learn about each part.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Steps, MakeInfoRow(TEXT("search"), TEXT("Level 2: Discover"),
		TEXT("The app names a part. Find it on the model from memory, then answer its question to earn points.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Steps, MakeInfoRow(TEXT("operate"), TEXT("Level 3: Command"),
		TEXT("Take the throttle and helm and finish a timed mission for more points. Each vehicle's points unlock its own skins.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Content, MakeBox(TldmColors::Paper(), 28.f, FMargin(28.f), Steps));

	AddV(Content, MakeText(TEXT("BITM3113 Interactive Media Project Management  |  JEVENGERS"), 17, TldmColors::Muted(), false, true,
		ETextJustify::Center), FMargin(0.f, 36.f, 0.f, 0.f));

}

UWidget* UTldmHomeScreen::MakeHeader()
{
	ATldmPlayerController* PC = GetAppController();

	UHorizontalBox* Header = MakeHBox();
	AddH(Header, MakeIconBadge(TEXT("anchor"), 36.f, 64.f, 20.f, TldmColors::Navy(), TldmColors::Brass()));
	UVerticalBox* Title = MakeVBox();
	AddV(Title, MakeText(TEXT("MUZIUM TLDM  \u00B7  MELAKA"), 16, TldmColors::BrassDark(), true, false));
	AddV(Title, MakeText(TEXT("Royal Malaysian Navy Museum"), 22, TldmColors::Heading(), true, true), FMargin(0.f, 2.f, 0.f, 0.f)); // wraps instead of running under the buttons
	AddH(Header, Title, FMargin(18.f, 0.f), true);
	// Theme toggle shows the theme you would switch to.
	AddH(Header, MakeSizeBox(MakeGlassButton(MakeIconButton(TldmColors::IsDark() ? TEXT("light") : TEXT("dark"), TEXT(""), 0, 34.f,
		TldmColors::Clear(), TldmColors::Heading(), FMargin(0.f), 36.f,
		[PC]() { if (PC) { PC->ToggleDarkMode(); } }), 36.f, TldmColors::Bone()), 72.f, 72.f), FMargin(0.f, 0.f, 12.f, 0.f));
	AddH(Header, MakeSizeBox(MakeGlassButton(MakeIconButton(TEXT("info"), TEXT(""), 0, 36.f, TldmColors::Clear(), TldmColors::Heading(), FMargin(0.f), 36.f,
		[PC]() { if (PC) { PC->ShowScreen(ETldmScreen::About); } }), 36.f, TldmColors::Bone()), 72.f, 72.f));
	return Header;
}

UWidget* UTldmHomeScreen::MakeHeroCard(int32 FeaturedIndex)
{
	ATldmPlayerController* PC = GetAppController();
	const UTldmGameInstance* GI = GetTldmGameInstance();
	const FTldmExhibit* Exhibit = GI ? GI->GetExhibit(FeaturedIndex) : nullptr;

	UOverlay* Hero = MakeOverlay();
	AddToOverlay(Hero, MakeBox(TldmColors::Navy(), 36.f, FMargin(0.f)), HAlign_Fill, VAlign_Fill);

	// Live turntable render of the featured exhibit.
	if (PC && PC->GetStudio() && PC->GetStudio()->GetRenderTarget())
	{
		UImage* Preview = MakeCardPicture(PC->GetStudio()->GetRenderTarget(), 660.f, 520.f * ATldmPreviewStudio::ViewMargin, 300.f, 36.f);
		AddToOverlay(Hero, Preview, HAlign_Fill, VAlign_Fill);
	}

	UHorizontalBox* Chips = MakeHBox();
	AddH(Chips, MakeChip(TEXT("FEATURED"), TldmColors::Brass(), TldmColors::White(), 17), FMargin(0.f, 0.f, 10.f, 0.f));
	AddH(Chips, MakeIconChip(TEXT("check"), TEXT("AR READY"), TldmColors::Cyan(), TldmColors::OnAccent(), 17));
	AddToOverlay(Hero, Chips, HAlign_Left, VAlign_Top, FMargin(24.f));

	// Caption panel at the bottom keeps text readable over any part of the render.
	if (Exhibit)
	{
		UHorizontalBox* CaptionRow = MakeHBox();
		UVerticalBox* Caption = MakeVBox();
		AddV(Caption, MakeText(Exhibit->Name, 30, TldmColors::White(), true));
		AddV(Caption, MakeText(Exhibit->Era, 20, TldmColors::White(0.75f)), FMargin(0.f, 4.f, 0.f, 0.f));
		AddH(CaptionRow, Caption, FMargin(0.f), true);
		AddH(CaptionRow, MakeIconBadge(TEXT("arrow"), 30.f, 60.f, 30.f, TldmColors::White(0.16f), TldmColors::White()));
		AddToOverlay(Hero, MakeBox(FLinearColor(0.f, 0.f, 0.f, 0.32f), 26.f, FMargin(24.f, 18.f), CaptionRow),
			HAlign_Fill, VAlign_Bottom, FMargin(14.f));
	}

	return MakeButton(MakeSizeBox(Hero, 0.f, 660.f), TldmColors::Clear(), 36.f, FMargin(0.f),
		[PC, FeaturedIndex]() { if (PC) { PC->OpenExhibit(FeaturedIndex); } });
}

UWidget* UTldmHomeScreen::MakeFleetStrip()
{
	UScrollBox* Strip = MakeScrollBox();
	Strip->SetOrientation(Orient_Horizontal);
	Strip->SetConsumePointerInput(false); // so that a finger moving up or down on a card scrolls the page

	UHorizontalBox* Row = MakeHBox();
	if (const UTldmGameInstance* GI = GetTldmGameInstance())
	{
		const TArray<FTldmExhibit>& Exhibits = GI->GetExhibits();
		for (int32 i = 0; i < Exhibits.Num(); ++i)
		{
			AddH(Row, MakeFleetCard(i, Exhibits[i]), FMargin(i == 0 ? PageSide : 0.f, StripRoom, i == Exhibits.Num() - 1 ? PageSide : 18.f, StripRoom), false, VAlign_Top);
		}
	}
	Strip->AddChild(Row);
	return Strip;
}

UWidget* UTldmHomeScreen::MakeFleetCard(int32 Index, const FTldmExhibit& Exhibit)
{
	ATldmPlayerController* PC = GetAppController();
	const bool bShip = Exhibit.IsShip();

	UOverlay* Picture = MakeOverlay();
	AddToOverlay(Picture, MakeBox(bShip ? TldmColors::Navy() : TldmColors::NavySoft(), 22.f, FMargin(0.f)), HAlign_Fill, VAlign_Fill);
	if (UImage* Icon = MakeIcon(bShip ? TEXT("ship") : (Exhibit.IsPlane() ? TEXT("plane") : TEXT("helicopter")), 96.f, TldmColors::White(0.85f)))
	{
		AddToOverlay(Picture, Icon, HAlign_Center, VAlign_Center);
	}

	UVerticalBox* Body = MakeVBox();
	AddV(Body, MakeSizeBox(Picture, 0.f, 190.f));
	AddV(Body, MakeText(Exhibit.GetShortName(), 24, TldmColors::Heading(), true, false), FMargin(4.f, 16.f, 4.f, 2.f));
	AddV(Body, MakeText(Exhibit.Category, 19, TldmColors::Muted(), false, false), FMargin(4.f, 0.f, 4.f, 4.f));

	return MakeButton(MakeSizeBox(MakeBox(TldmColors::Paper(), 28.f, FMargin(12.f), Body), 280.f, 0.f), TldmColors::Clear(), 28.f,
		FMargin(0.f), [PC, Index]() { if (PC) { PC->OpenExhibit(Index); } });
}

void UTldmHomeScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (GI && GI->GetUpdateRevision() != SeenUpdateRevision)
	{
		RefreshUpdateBanner();
	}
}

void UTldmHomeScreen::RefreshUpdateBanner()
{
	UTldmGameInstance* GI = GetTldmGameInstance();
	if (!BannerSlot || !GI)
	{
		return;
	}
	SeenUpdateRevision = GI->GetUpdateRevision();
	BannerSlot->ClearChildren();
	if (GI->GetUpdateState() != ETldmUpdateState::Available || GI->bUpdateBannerDismissed)
	{
		return;
	}

	UHorizontalBox* Row = MakeHBox();
	AddH(Row, MakeIconBadge(TEXT("update"), 34.f, 64.f, 20.f, TldmColors::Brass(), TldmColors::White()), FMargin(0.f), false, VAlign_Top);
	UVerticalBox* Text = MakeVBox();
	AddV(Text, MakeText(FString::Printf(TEXT("Update %s available"), *GI->GetLatestVersion()), 24, TldmColors::Heading(), true));
	AddV(Text, MakeText(TEXT("Download the new version from GitHub, then tap Install."), 20, TldmColors::Muted()), FMargin(0.f, 4.f, 0.f, 14.f));
	UHorizontalBox* Buttons = MakeHBox();
	AddH(Buttons, MakeGlassButton(MakeIconButton(TEXT("download"), TEXT("Download"), 21, 30.f, TldmColors::Clear(), TldmColors::White(), FMargin(22.f, 12.f), 999.f,
		[GI]() { GI->OpenUpdateDownload(); }), 999.f, TldmColors::BrassTint(), BrassGlass()));
	AddH(Buttons, MakeTextButton(TEXT("Later"), 21, TldmColors::Clear(), TldmColors::BrassDark(), FMargin(22.f, 12.f), 999.f,
		[this, GI]()
		{
			GI->bUpdateBannerDismissed = true;
			RefreshUpdateBanner();
		}), FMargin(8.f, 0.f, 0.f, 0.f));
	AddV(Text, Buttons, FMargin(0.f), HAlign_Left);
	AddH(Row, Text, FMargin(20.f, 0.f, 0.f, 0.f), true, VAlign_Top);
	AddV(BannerSlot, MakeOutlineBox(TldmColors::BrassTint(), TldmColors::Brass(), 26.f, FMargin(24.f), Row), FMargin(0.f, 28.f, 0.f, 0.f));
}
