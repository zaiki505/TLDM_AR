#include "UI/TldmCollectionScreen.h"
#include "UI/TldmTextField.h"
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
	constexpr float BandHeight = 180.f;   // dp
	constexpr float BandFloor = 143.f;    // where the ground begins below an aircraft
	constexpr float BandWater = 131.f;    // the waterline of the ship's band
}

void UTldmCollectionScreen::BuildUI(UCanvasPanel* Root)
{
	UVerticalBox* Column = MakePageColumn(Root, TldmColors::Page());
	UVerticalBox* Content = MakeScrollContent(Column, FMargin(0.f, Dp(12.f), 0.f, NavBarReserve));
	const FMargin Sides(Dp(20.f), 0.f);

	AddV(Content, MakeText(TEXT("Collection"), 32.f, TldmColors::Ink(), ETldmFont::Title, false), Sides);

	// ---- Search ---------------------------------------------------------------------------
	Search = WidgetTree->ConstructWidget<UTldmTextField>(UTldmTextField::StaticClass());
	Search->Setup(FText::FromString(TEXT("Search ships and aircraft")), 16.f, TldmColors::Ink(), TldmColors::Mute(), TldmColors::Accent(), TldmColors::Line());
	Search->OnChanged = [this](const FText& Text)
	{
		Query = Text.ToString().TrimStartAndEnd();
		RefreshList();
	};
	ClearButton = MakeSizeBox(MakeButton(MakeLabel(TEXT("close"), FString(), 0.f, TldmColors::Ink(), Dp(24.f)), TldmColors::Clear(), Dp(24.f), FMargin(0.f),
		[this]() { Search->Clear(); }), Dp(48.f), Dp(48.f));
	UHorizontalBox* SearchRow = MakeHBox();
	if (UImage* Icon = MakeIcon(TEXT("search"), Dp(26.f), TldmColors::Mute()))
	{
		AddH(SearchRow, Icon, FMargin(0.f, 0.f, Dp(12.f), 0.f));
	}
	AddH(SearchRow, MakeSizeBox(Search, 0.f, Dp(48.f)), FMargin(0.f), true); // the whole height takes the tap
	AddH(SearchRow, ClearButton);
	AddV(Content, MakeSizeBox(MakeOutlineBox(TldmColors::Plate(), TldmColors::Line(), Dp(14.f), FMargin(Dp(18.f), 0.f, Dp(4.f), 0.f), SearchRow), 0.f, Dp(48.f)),
		FMargin(Dp(20.f), Dp(12.f), Dp(20.f), 0.f));

	// ---- Kind ---------------------------------------------------------------------------------
	const TArray<FString> Filters = { TEXT("All"), TEXT("Ships"), TEXT("Aviation") };
	AddV(Content, MakeSegmented({}, Filters, FMath::Max(Filters.IndexOfByKey(Filter), 0),
		[this, Filters](int32 Index)
		{
			Filter = Filters[Index];
			RefreshList();
		}), FMargin(Dp(20.f), Dp(12.f), Dp(20.f), Dp(24.f)));

	List = MakeVBox();
	AddV(Content, List);
	RefreshList();
}

bool UTldmCollectionScreen::PassesFilter(const FTldmExhibit& Exhibit) const
{
	if (!Filter.Equals(TEXT("All")) && !Exhibit.Category.Equals(Filter, ESearchCase::IgnoreCase))
	{
		return false;
	}
	return Query.IsEmpty() || Exhibit.Name.Contains(Query) || Exhibit.Role.Contains(Query) || Exhibit.Category.Contains(Query)
		|| Exhibit.Era.Contains(Query) || Exhibit.Summary.Contains(Query);
}

void UTldmCollectionScreen::RefreshList()
{
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (!GI || !List)
	{
		return;
	}
	ClearButton->SetVisibility(Query.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	List->ClearChildren();
	const TArray<FTldmExhibit>& Exhibits = GI->GetExhibits();
	bool bFound = false;
	for (int32 i = 0; i < Exhibits.Num(); ++i)
	{
		if (PassesFilter(Exhibits[i]))
		{
			AddV(List, MakeBand(i, Exhibits[i]));
			bFound = true;
		}
	}
	if (!bFound)
	{
		ATldmPlayerController* PC = GetAppController();
		UVerticalBox* Empty = MakeVBox();
		AddV(Empty, MakeText(FString::Printf(TEXT("No exhibit called \u201C%s\u201D"), *Query), 24.f, TldmColors::Ink(), ETldmFont::Title));
		AddV(Empty, MakeText(TEXT("The app has one ship, one helicopter and one aeroplane."), 17.f, TldmColors::Mute()), FMargin(0.f, Dp(10.f), 0.f, Dp(24.f)));
		AddV(Empty, MakePlainButton(FString(), TEXT("Show all three"), [PC]() { PC->ShowScreen(ETldmScreen::Collection, ETldmTransition::None); },
			TldmColors::Ink(), TldmColors::Line()));
		AddV(List, Empty, FMargin(Dp(20.f), 0.f));
	}
}

UWidget* UTldmCollectionScreen::MakeBand(int32 Index, const FTldmExhibit& Exhibit)
{
	ATldmPlayerController* PC = GetAppController();
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	const FTldmSkin* Skin = Progress ? Progress->GetSelectedSkin(Exhibit.Id) : nullptr;
	const bool bShip = Exhibit.IsShip();
	const bool bPlane = Exhibit.IsPlane();
	const FAnchors Wide(0.f, 0.f, 1.f, 0.f);

	UCanvasPanel* Band = MakeScenery();
	const float Ground = bShip ? BandWater : BandFloor;
	UWidget* Sky = bShip ? MakeGradient(TldmColors::SkyA(), TldmColors::SkyB())
		: MakeBox(bPlane ? TldmColors::Pick(0xAFC6D6, 0x2C4B66) : TldmColors::Pick(0x8795A1, 0x33424F), 0.f, FMargin(0.f));
	UWidget* Floor = bShip ? MakeGradient(TldmColors::SeaTop(), TldmColors::Navy()) : MakeBox(TldmColors::Hex(bPlane ? 0x6E8494 : 0x4D5B67), 0.f, FMargin(0.f));
	AddToCanvas(Band, Sky, Wide, FMargin(0.f, 0.f, 0.f, Dp(Ground)));
	UImage* Picture = MakePicture(FString::Printf(TEXT("vehicles/%s_%s_side"), *Exhibit.Id, Skin ? *Skin->Id : TEXT("navy-grey")), Dp(bShip ? 330.f : bPlane ? 270.f : 300.f));
	auto AddPicture = [this, Band, Picture, bShip, bPlane]()
	{
		if (Picture)
		{
			// Runs a little off the right edge.
			AddToCanvas(Band, Picture, FAnchors(1.f, 0.f), FMargin(Dp(bShip ? 26.f : bPlane ? 22.f : 34.f), Dp(bShip ? 6.f : bPlane ? 38.f : 30.f), 0.f, 0.f),
				FVector2D(1.f, 0.f), true);
		}
	};
	if (bShip) { AddPicture(); } // the sea covers the hull below the waterline
	AddToCanvas(Band, Floor, Wide, FMargin(0.f, Dp(Ground), 0.f, Dp(BandHeight - Ground)));
	if (!bShip) { AddPicture(); }

	const FLinearColor Ink = bShip ? TldmColors::Ink() : bPlane ? TldmColors::Pick(0x10213D, 0xFFFFFF) : TldmColors::White();
	UVerticalBox* Words = MakeVBox();
	AddV(Words, MakeText(Exhibit.Name, 24.f, Ink, ETldmFont::Title, false));
	AddV(Words, MakeText(Exhibit.Era, 15.f, Ink, ETldmFont::Text, false), FMargin(0.f, Dp(1.f), 0.f, 0.f));
	AddToCanvas(Band, Words, FAnchors(0.f, 0.f), FMargin(Dp(20.f), Dp(14.f), 0.f, 0.f), FVector2D::ZeroVector, true);

	return MakeButton(MakeSizeBox(Band, 0.f, Dp(BandHeight)), TldmColors::Clear(), 0.f, FMargin(0.f),
		[PC, Index]() { if (PC) { PC->OpenExhibit(Index); } });
}
