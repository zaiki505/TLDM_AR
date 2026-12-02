#include "UI/TldmCollectionScreen.h"
#include "AR/TldmColors.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmGameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

namespace
{
	// The default editable text style is tiny on a phone. Scaling the whole box is
	// simpler and more robust than rebuilding its style struct.
	constexpr float SearchScale = 1.5f;
	constexpr float SearchWidth = 600.f;   // on-screen width of the text field

	constexpr float CardHeight = 600.f;    // every card is exactly this tall
	constexpr float PictureHeight = 320.f;
	constexpr float CardGap = 28.f;
}

void UTldmCollectionScreen::BuildUI(UCanvasPanel* Root)
{
	UVerticalBox* Column = MakePageColumn(Root, TldmColors::Bone());
	UVerticalBox* Content = MakeScrollContent(Column, FMargin(32.f, 24.f, 32.f, 40.f));

	// ---- Header -------------------------------------------------------------------
	AddV(Content, MakeText(TEXT("THE FLEET"), 17, TldmColors::BrassDark(), true, false), FMargin(4.f, 8.f, 0.f, 6.f));
	UHorizontalBox* TitleRow = MakeHBox();
	AddH(TitleRow, MakeText(TEXT("Collection"), 46, TldmColors::Heading(), true, false), FMargin(0.f), true, VAlign_Bottom);
	CountText = MakeText(TEXT(""), 20, TldmColors::Muted(), true, false);
	AddH(TitleRow, MakeBox(TldmColors::Paper(), 999.f, FMargin(16.f, 8.f), CountText), FMargin(0.f), false, VAlign_Center);
	AddV(Content, TitleRow, FMargin(4.f, 0.f, 4.f, 24.f));

	// ---- Search -------------------------------------------------------------------
	UEditableTextBox* Search = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	Search->SetHintText(FText::FromString(TEXT("Search the fleet")));
	UTldmClickProxy* SearchProxy = NewObject<UTldmClickProxy>(this);
	SearchProxy->OnText = [this](const FText& Text)
	{
		Query = Text.ToString().TrimStartAndEnd();
		RefreshGrid();
	};
	Proxies.Add(SearchProxy);
	Search->OnTextChanged.AddDynamic(SearchProxy, &UTldmClickProxy::HandleTextChanged);

	UScaleBox* SearchScaleBox = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
	SearchScaleBox->SetStretch(EStretch::UserSpecified);
	SearchScaleBox->SetUserSpecifiedScale(SearchScale);
	SearchScaleBox->AddChild(MakeSizeBox(Search, SearchWidth / SearchScale, 0.f));

	UHorizontalBox* SearchRow = MakeHBox();
	if (UImage* SearchIcon = MakeIcon(TEXT("search"), 40.f, TldmColors::BrassDark()))
	{
		AddH(SearchRow, SearchIcon, FMargin(4.f, 0.f, 16.f, 0.f));
	}
	AddH(SearchRow, SearchScaleBox, FMargin(0.f), true);
	AddV(Content, MakeOutlineBox(TldmColors::Paper(), TldmColors::Line(), 30.f, FMargin(22.f, 14.f), SearchRow));

	// ---- Category filter: one segmented control ------------------------------------
	ChipRow = MakeHBox();
	AddV(Content, MakeOutlineBox(TldmColors::Paper(), TldmColors::Line(), 30.f, FMargin(6.f), ChipRow), FMargin(0.f, 20.f, 0.f, 28.f));
	RefreshChips();

	// ---- Cards -----------------------------------------------------------------------
	List = MakeVBox();
	AddV(Content, List);
	RefreshGrid();

	AddV(Column, MakeTabBar(ETldmScreen::Collection));
}

void UTldmCollectionScreen::RefreshChips()
{
	ChipRow->ClearChildren();
	struct FChip { const TCHAR* Icon; const TCHAR* Label; };
	static const FChip Chips[] = { { TEXT("all"), TEXT("All") }, { TEXT("ship"), TEXT("Ships") }, { TEXT("air"), TEXT("Aviation") } };
	const int32 Count = UE_ARRAY_COUNT(Chips);

	for (int32 i = 0; i < Count; ++i)
	{
		const FString Name(Chips[i].Label);
		const bool bActive = Filter.Equals(Name);

		// Selected segment: solid brand fill with white text. Others: transparent with heading text.
		UButton* Segment = MakeIconButton(Chips[i].Icon, Name, 21, 30.f,
			bActive ? TldmColors::Navy() : TldmColors::Clear(), bActive ? TldmColors::White() : TldmColors::Heading(),
			FMargin(8.f, 16.f), 24.f,
			[this, Name]()
			{
				Filter = Name;
				RefreshChips();
				RefreshGrid();
			});
		AddH(ChipRow, Segment, FMargin(0.f), true, VAlign_Fill);

		// Hairline divider between segments, hidden next to the selected one so it does not cut into the fill.
		if (i < Count - 1)
		{
			const bool bNextActive = Filter.Equals(Chips[i + 1].Label);
			const FLinearColor DividerColor = (bActive || bNextActive) ? TldmColors::Clear() : TldmColors::Line();
			AddH(ChipRow, MakeSizeBox(MakeBox(DividerColor, 0.f, FMargin(0.f)), 2.f, 40.f), FMargin(4.f, 0.f), false, VAlign_Center);
		}
	}
}

bool UTldmCollectionScreen::PassesFilter(const FTldmExhibit& Exhibit) const
{
	if (!Filter.Equals(TEXT("All")) && !Exhibit.Category.Equals(Filter, ESearchCase::IgnoreCase))
	{
		return false;
	}
	if (Query.IsEmpty())
	{
		return true;
	}
	return Exhibit.Name.Contains(Query) || Exhibit.Role.Contains(Query) || Exhibit.Category.Contains(Query) || Exhibit.Era.Contains(Query);
}

void UTldmCollectionScreen::RefreshGrid()
{
	List->ClearChildren();
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (!GI)
	{
		return;
	}

	int32 Shown = 0;
	const TArray<FTldmExhibit>& Exhibits = GI->GetExhibits();
	for (int32 i = 0; i < Exhibits.Num(); ++i)
	{
		if (!PassesFilter(Exhibits[i]))
		{
			continue;
		}
		AddV(List, MakeCard(i, Exhibits[i]), FMargin(0.f, Shown == 0 ? 0.f : CardGap, 0.f, 0.f));
		++Shown;
	}

	if (Shown == 0)
	{
		// Empty state explains what happened and what to try next.
		UVerticalBox* Empty = MakeVBox();
		if (UWidget* Icon = MakeIconBadge(TEXT("search"), 44.f, 96.f, 48.f, TldmColors::Paper(), TldmColors::Muted()))
		{
			AddV(Empty, Icon, FMargin(0.f, 40.f, 0.f, 16.f), HAlign_Center);
		}
		AddV(Empty, MakeText(TEXT("No exhibits match"), 26, TldmColors::Heading(), true, false, ETextJustify::Center), FMargin(0.f), HAlign_Center);
		AddV(Empty, MakeText(TEXT("Try another name or switch the filter to All."), 21, TldmColors::Muted(), false, true, ETextJustify::Center),
			FMargin(0.f, 6.f, 0.f, 0.f), HAlign_Center);
		AddV(List, Empty);
	}
	CountText->SetText(FText::FromString(FString::Printf(TEXT("%d of %d"), Shown, Exhibits.Num())));
}

UWidget* UTldmCollectionScreen::MakeCard(int32 Index, const FTldmExhibit& Exhibit)
{
	ATldmPlayerController* PC = GetAppController();
	const bool bShip = Exhibit.IsShip();

	// ---- Picture: category mark until the team adds photos ------------------------
	UOverlay* Picture = MakeOverlay();
	AddToOverlay(Picture, MakeBox(bShip ? TldmColors::Navy() : TldmColors::NavySoft(), 24.f, FMargin(0.f)), HAlign_Fill, VAlign_Fill);
	if (UImage* CategoryIcon = MakeIcon(bShip ? TEXT("ship") : (Exhibit.IsPlane() ? TEXT("plane") : TEXT("air")), 150.f, TldmColors::White(0.85f)))
	{
		AddToOverlay(Picture, CategoryIcon, HAlign_Center, VAlign_Center);
	}
	AddToOverlay(Picture, MakeIconChip(TEXT("check"), TEXT("AR READY"), TldmColors::Cyan(), TldmColors::OnAccent(), 17),
		HAlign_Left, VAlign_Top, FMargin(20.f));
	AddToOverlay(Picture, MakeIconChip(bShip ? TEXT("ship") : (Exhibit.IsPlane() ? TEXT("plane") : TEXT("air")), Exhibit.Category, TldmColors::White(0.16f), TldmColors::White(), 17),
		HAlign_Right, VAlign_Top, FMargin(20.f));

	// ---- Text ------------------------------------------------------------------------
	UVerticalBox* Body = MakeVBox();
	AddV(Body, MakeSizeBox(Picture, 0.f, PictureHeight));
	AddV(Body, MakeText(Exhibit.Name, 30, TldmColors::Heading(), true, false), FMargin(12.f, 24.f, 12.f, 4.f));
	AddV(Body, MakeText(Exhibit.Era.ToUpper(), 18, TldmColors::BrassDark(), true, false), FMargin(12.f, 0.f, 12.f, 10.f));
	AddV(Body, MakeText(Exhibit.Role, 21, TldmColors::Muted()), FMargin(12.f, 0.f, 12.f, 0.f));

	// Spacer takes the leftover height, which pins the footer to the bottom of every card.
	AddV(Body, MakeSpacer(0.f, 0.f), FMargin(0.f), HAlign_Fill, true);

	// ---- Footer ----------------------------------------------------------------------
	UHorizontalBox* Footer = MakeHBox();
	AddH(Footer, MakeText(TEXT("View profile"), 22, TldmColors::BrassDark(), true, false), FMargin(0.f), true, VAlign_Center);
	AddH(Footer, MakeIconBadge(TEXT("arrow"), 28.f, 60.f, 30.f, TldmColors::Brass(), TldmColors::White()));
	AddV(Body, Footer, FMargin(12.f, 12.f, 8.f, 4.f));

	// Fixed height and clipping keep all cards identical, even if a role line runs long.
	USizeBox* Sized = MakeSizeBox(MakeBox(TldmColors::Paper(), 32.f, FMargin(16.f), Body), 0.f, CardHeight);
	Sized->SetClipping(EWidgetClipping::ClipToBounds);

	return MakeButton(Sized, TldmColors::Clear(), 32.f, FMargin(0.f),
		[PC, Index]() { if (PC) { PC->OpenExhibit(Index); } });
}
