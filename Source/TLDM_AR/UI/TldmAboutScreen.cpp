#include "UI/TldmAboutScreen.h"
#include "AR/TldmColors.h"
#include "Core/TldmGameInstance.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmProgress.h"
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
	const FMargin PageSides(Dp(20.f), 0.f);

	FString Grouped(int32 Number) { return FText::AsNumber(Number).ToString(); } // 1,100
}

void UTldmAboutScreen::BuildUI(UCanvasPanel* Root)
{
	ATldmPlayerController* PC = GetAppController();
	const ETldmAboutPage Page = PC ? PC->GetAboutPage() : ETldmAboutPage::Main;
	if (Page == ETldmAboutPage::Main)
	{
		BuildMain(Root);
		return;
	}

	UVerticalBox* Column = MakePageColumn(Root, TldmColors::Page());
	const TCHAR* Title = Page == ETldmAboutPage::Profile ? TEXT("Your progress") : Page == ETldmAboutPage::Guide ? TEXT("How to play")
		: Page == ETldmAboutPage::Settings ? TEXT("Settings") : TEXT("Team and course");
	UHorizontalBox* Header = MakeHBox();
	AddH(Header, MakeBackButton(TldmColors::Page(), [PC]() { PC->OpenAboutPage(ETldmAboutPage::Main); }));
	AddH(Header, MakeText(Title, 24.f, TldmColors::Ink(), ETldmFont::Title, false), FMargin(Dp(12.f), 0.f, 0.f, 0.f), true);
	AddV(Column, Header, FMargin(Dp(16.f), Dp(8.f), Dp(20.f), Dp(4.f)));

	UVerticalBox* Content = MakeScrollContent(Column, FMargin(Dp(20.f), Dp(8.f), Dp(20.f), NavBarReserve + Dp(12.f)));
	switch (Page)
	{
	case ETldmAboutPage::Profile:  BuildProgress(Content); break;
	case ETldmAboutPage::Guide:    BuildGuide(Content); break;
	case ETldmAboutPage::Settings: BuildSettings(Content); break;
	case ETldmAboutPage::Team:     BuildTeam(Content); break;
	default: break;
	}
}

// ---------------------------------------------------------------------------
// Main page
// ---------------------------------------------------------------------------

void UTldmAboutScreen::BuildMain(UCanvasPanel* Root)
{
	const ATldmPlayerController* PC = GetAppController();
	const UTldmGameInstance* GI = GetTldmGameInstance();
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	UVerticalBox* Column = MakePageColumn(Root, TldmColors::Page(), true);
	UVerticalBox* Content = MakeScrollContent(Column, FMargin(0.f, 0.f, 0.f, NavBarReserve));
	if (!GI || !Progress)
	{
		return;
	}

	int32 Parts = 0, Read = 0;
	const FTldmExhibit* Ship = nullptr;
	for (const FTldmExhibit& Exhibit : GI->GetExhibits())
	{
		Parts += Exhibit.Hotspots.Num();
		Read += Progress->GetReadCount(Exhibit.Id);
		Ship = !Ship && Exhibit.IsShip() ? &Exhibit : Ship;
	}

	// ---- The ship on its waterline -----------------------------------------------------------
	UCanvasPanel* Picture = MakeScenery();
	const FAnchors Wide(0.f, 0.f, 1.f, 0.f);
	AddToCanvas(Picture, MakeGradient(TldmColors::SkyA(), TldmColors::SkyB()), Wide, FMargin(0.f, 0.f, 0.f, Dp(206.f)));
	const FTldmSkin* Skin = Ship ? Progress->GetSelectedSkin(Ship->Id) : nullptr;
	if (Skin)
	{
		if (UImage* Vehicle = MakePicture(FString::Printf(TEXT("vehicles/%s_%s_side"), *Ship->Id, *Skin->Id), Dp(360.f)))
		{
			Place(Picture, Vehicle, 24.f, 69.f);
		}
	}
	AddToCanvas(Picture, MakeGradient(TldmColors::SeaTop(), TldmColors::Navy()), Wide, FMargin(0.f, Dp(206.f), 0.f, Dp(58.f)));
	UOverlay* Head = MakeOverlay();
	AddToOverlay(Head, MakeText(TEXT("About"), 32.f, TldmColors::Ink(), ETldmFont::Title, false), HAlign_Left, VAlign_Top, FMargin(Dp(20.f), Dp(12.f), 0.f, 0.f));
	AddToCanvas(Picture, MakeSafe(Head, true, false), FAnchors(0.f, 0.f), FMargin(0.f), FVector2D::ZeroVector, true);
	AddV(Content, MakeSizeBox(Picture, 0.f, Dp(264.f)), FMargin(0.f, 0.f, 0.f, Dp(12.f)));

	AddV(Content, MakePageRow(TEXT("Your progress"), FString::Printf(TEXT("%s points, %d of %d parts read"), *Grouped(Progress->GetTotalPoints()), Read, Parts),
		ETldmAboutPage::Profile), PageSides);
	AddV(Content, MakeLine(), PageSides);
	AddV(Content, MakePageRow(TEXT("How to play"), TEXT("Three levels, points and skins"), ETldmAboutPage::Guide), PageSides);
	AddV(Content, MakeLine(), PageSides);
	AddV(Content, MakePageRow(TEXT("Settings"), TEXT("Theme, sound and updates"), ETldmAboutPage::Settings), PageSides);
	AddV(Content, MakeLine(), PageSides);
	AddV(Content, MakePageRow(TEXT("Team and course"), TEXT("JEVENGERS, BITM3113"), ETldmAboutPage::Team), PageSides);
}

UWidget* UTldmAboutScreen::MakePageRow(const FString& Title, const FString& Text, ETldmAboutPage Page)
{
	ATldmPlayerController* PC = GetAppController();
	UVerticalBox* Words = MakeVBox();
	AddV(Words, MakeText(Title, 20.f, TldmColors::Ink(), ETldmFont::Title, false));
	AddV(Words, MakeText(Text, 16.f, TldmColors::Mute(), ETldmFont::Text, false), FMargin(0.f, Dp(1.f), 0.f, 0.f));
	UHorizontalBox* Row = MakeHBox();
	AddH(Row, Words, FMargin(0.f), true);
	if (UImage* Arrow = MakeIcon(TEXT("next"), Dp(28.f), TldmColors::Mute()))
	{
		AddH(Row, Arrow, FMargin(0.f, 0.f, Dp(-6.f), 0.f));
	}
	return MakeSizeBox(MakeButton(Row, TldmColors::Clear(), 0.f, FMargin(0.f), [PC, Page]() { PC->OpenAboutPage(Page); }), 0.f, Dp(74.f));
}

// ---------------------------------------------------------------------------
// Your progress
// ---------------------------------------------------------------------------

void UTldmAboutScreen::BuildProgress(UVerticalBox* Content)
{
	const UTldmProgressSubsystem* Progress = GetAppController()->GetProgress();
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (!Progress || !GI)
	{
		return;
	}
	const TArray<FTldmExhibit>& Exhibits = GI->GetExhibits();
	int32 Parts = 0, Read = 0, Correct = 0, Missions = 0, MissionsDone = 0;
	for (const FTldmExhibit& Exhibit : Exhibits)
	{
		Parts += Exhibit.Hotspots.Num();
		Read += Progress->GetReadCount(Exhibit.Id);
		Correct += Progress->GetCorrectCount(Exhibit);
		if (Exhibit.Mission.IsValid())
		{
			++Missions;
			MissionsDone += Progress->GetBestMissionScore(Exhibit.Id) > 0 ? 1 : 0;
		}
	}

	UHorizontalBox* Total = MakeHBox();
	AddH(Total, MakeText(Grouped(Progress->GetTotalPoints()), 64.f, TldmColors::Ink(), ETldmFont::Title, false), FMargin(0.f), false, VAlign_Bottom);
	AddH(Total, MakeText(TEXT("points from\nthree vehicles"), 17.f, TldmColors::Ink(), ETldmFont::Text, false), FMargin(Dp(12.f), 0.f, 0.f, Dp(10.f)), false, VAlign_Bottom);
	AddV(Content, Total);

	UHorizontalBox* Stats = MakeHBox();
	auto AddStat = [this, Stats](const FString& Label, int32 Done, int32 Of)
	{
		UVerticalBox* Cell = MakeVBox();
		AddV(Cell, MakeText(FString::Printf(TEXT("%d of %d"), Done, Of), 22.f, TldmColors::Ink(), ETldmFont::Title, false));
		AddV(Cell, MakeText(Label, 14.5f, TldmColors::Mute(), ETldmFont::Text, false));
		AddH(Stats, Cell, FMargin(0.f), true, VAlign_Top);
	};
	AddStat(TEXT("Parts read"), Read, Parts);
	AddStat(TEXT("Answers right"), Correct, Parts);
	AddStat(TEXT("Missions"), MissionsDone, Missions);
	AddV(Content, Stats, FMargin(0.f, Dp(12.f), 0.f, Dp(18.f)));

	for (int32 i = 0; i < Exhibits.Num(); ++i)
	{
		AddV(Content, MakeLine());
		AddV(Content, MakeVehicleProgress(i, Exhibits[i]));
	}
}

UWidget* UTldmAboutScreen::MakeVehicleProgress(int32 Index, const FTldmExhibit& Exhibit)
{
	ATldmPlayerController* PC = GetAppController();
	const UTldmProgressSubsystem* Progress = PC->GetProgress();
	const int32 Points = Progress->GetExhibitPoints(Exhibit.Id);
	const int32 Best = Progress->GetBestMissionScore(Exhibit.Id);
	const FTldmSkin* Skin = Progress->GetSelectedSkin(Exhibit.Id);
	const FTldmSkin* Next = Progress->GetNextLockedSkin(Exhibit.Id);

	UVerticalBox* Words = MakeVBox();
	UHorizontalBox* Title = MakeHBox();
	AddH(Title, MakeText(Exhibit.GetShortName(), 19.f, TldmColors::Ink(), ETldmFont::Title, false), FMargin(0.f), true);
	AddH(Title, MakeText(FString::Printf(TEXT("%s pts"), *Grouped(Points)), 20.f, TldmColors::Ink(), ETldmFont::Title, false));
	AddV(Words, Title);
	const bool bStarted = Points > 0 || Progress->GetReadCount(Exhibit.Id) > 0;
	AddV(Words, MakeText(Best > 0 ? FString::Printf(TEXT("Mission best %d of %d"), Best, Exhibit.Mission.GetMaxScore())
		: bStarted ? FString(TEXT("Mission not played yet")) : FString(TEXT("Not started")), 14.5f, TldmColors::Mute()), FMargin(0.f, Dp(2.f), 0.f, 0.f));
	UHorizontalBox* Top = MakeHBox();
	if (UImage* Picture = MakePicture(FString::Printf(TEXT("vehicles/%s_%s_above"), *Exhibit.Id, Skin ? *Skin->Id : TEXT("navy-grey")), Dp(112.f)))
	{
		AddH(Top, Picture, FMargin(Dp(-10.f), Dp(-6.f), Dp(12.f), Dp(-6.f)));
	}
	AddH(Top, Words, FMargin(0.f), true);

	// ---- Bar towards the last skin, cut where each skin unlocks ----------------------------------
	int32 Goal = 1;
	for (const FTldmSkin& Each : Progress->GetSkins())
	{
		Goal = FMath::Max(Goal, Each.Points);
	}
	UCanvasPanel* Bar = MakeCanvas();
	const float Fraction = FMath::Clamp(static_cast<float>(Points) / Goal, 0.f, 1.f);
	AddToCanvas(Bar, MakeBox(TldmColors::Line(), Dp(5.f), FMargin(0.f)), FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f, Dp(3.f)));
	if (Fraction > 0.f)
	{
		AddToCanvas(Bar, MakeBox(TldmColors::Strong(), Dp(5.f), FMargin(0.f)), FAnchors(0.f, 0.f, Fraction, 1.f), FMargin(0.f, Dp(3.f)));
	}
	for (const FTldmSkin& Each : Progress->GetSkins())
	{
		if (Each.Points > 0 && Each.Points < Goal)
		{
			const float At = static_cast<float>(Each.Points) / Goal;
			AddToCanvas(Bar, MakeBox(TldmColors::Page(), 0.f, FMargin(0.f)), FAnchors(At, 0.f, At, 1.f), FMargin(0.f, 0.f, Dp(3.f), 0.f), FVector2D(0.5f, 0.f));
		}
	}

	UVerticalBox* Box = MakeVBox();
	AddV(Box, Top);
	AddV(Box, MakeSizeBox(Bar, 0.f, Dp(16.f)), FMargin(0.f, Dp(9.f), 0.f, 0.f));
	AddV(Box, MakeText(Next ? FString::Printf(TEXT("%d more for %s"), Next->Points - Points, *Next->Name) : FString(TEXT("Every skin unlocked")), 14.5f, TldmColors::Ink()),
		FMargin(0.f, Dp(3.f), 0.f, 0.f));
	return MakeButton(Box, TldmColors::Clear(), 0.f, FMargin(0.f, Dp(14.f)), [PC, Index]() { PC->OpenExhibit(Index); });
}

// ---------------------------------------------------------------------------
// How to play
// ---------------------------------------------------------------------------

void UTldmAboutScreen::BuildGuide(UVerticalBox* Content)
{
	auto AddLevel = [this, Content](const TCHAR* Picture, int32 Number, const TCHAR* Title, const TCHAR* Text)
	{
		if (UImage* Image = MakePicture(Picture, Dp(320.f)))
		{
			AddV(Content, Image);
		}
		UVerticalBox* Words = MakeVBox();
		AddV(Words, MakeText(Title, 19.f, TldmColors::Ink(), ETldmFont::Title, false));
		AddV(Words, MakeText(Text, 16.f, TldmColors::Ink()), FMargin(0.f, Dp(2.f), 0.f, 0.f));
		UHorizontalBox* Row = MakeHBox();
		AddH(Row, MakeSizeBox(MakeText(FString::FromInt(Number), 44.f, TldmColors::Accent(), ETldmFont::Title, false), Dp(26.f), 0.f), FMargin(0.f), false, VAlign_Top);
		AddH(Row, Words, FMargin(Dp(14.f), Dp(6.f), 0.f, 0.f), true, VAlign_Top);
		AddV(Content, Row, FMargin(0.f, Dp(6.f), 0.f, Dp(22.f)));
	};
	AddLevel(TEXT("guide/explore"), 1, TEXT("Explore"), TEXT("Turn and resize the vehicle. Tap the gold pins to read about each part."));
	AddLevel(TEXT("guide/discover"), 2, TEXT("Discover"), TEXT("The pins disappear. Find the part the app names, then answer a question. Up to 150 points for each part."));
	AddLevel(TEXT("guide/command"), 3, TEXT("Command"), TEXT("Left thumb on the throttle, right thumb on the helm. Finish the mission in time for up to 500 points."));
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

void UTldmAboutScreen::BuildSettings(UVerticalBox* Content)
{
	ATldmPlayerController* PC = GetAppController();
	UTldmGameInstance* GI = GetTldmGameInstance();
	if (!GI)
	{
		return;
	}
	auto AddTitle = [this, Content](const TCHAR* Title) { AddV(Content, MakeText(Title, 19.f, TldmColors::Ink(), ETldmFont::Title, false)); };

	AddTitle(TEXT("Theme"));
	AddV(Content, MakeSegmented({ TEXT("light"), TEXT("dark") }, { TEXT("Light"), TEXT("Dark") }, TldmColors::IsDark() ? 1 : 0,
		[PC](int32 Index)
		{
			if ((Index == 1) != TldmColors::IsDark())
			{
				PC->ToggleDarkMode();
			}
		}), FMargin(0.f, Dp(10.f), 0.f, Dp(22.f)));
	AddV(Content, MakeLine());

	// ---- Sound ---------------------------------------------------------------------------------
	UVerticalBox* Sliders = MakeVBox();
	TWeakObjectPtr<UVerticalBox> WeakSliders(Sliders);
	auto ShowSliders = [WeakSliders](bool bSoundOn)
	{
		// With sound off the sliders stay in view, faded, and keep their values.
		if (WeakSliders.IsValid())
		{
			WeakSliders->SetRenderOpacity(bSoundOn ? 1.f : 0.4f);
			WeakSliders->SetVisibility(bSoundOn ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
		}
	};
	AddV(Content, MakeSwitchRow(TEXT("Sound"), GI->IsSoundEnabled(), [GI, ShowSliders](bool bOn)
	{
		GI->SetSoundEnabled(bOn);
		ShowSliders(bOn);
	}));
	auto AddSlider = [this, GI, Sliders](ETldmVolume Group, const TCHAR* Title)
	{
		AddV(Sliders, MakeSlider(Title, GI->GetVolume(Group), [GI, Group](float Value, bool bDone)
		{
			GI->SetVolume(Group, Value, bDone);
			if (bDone)
			{
				GI->PreviewVolume(Group);
			}
		}), FMargin(0.f, Dp(8.f), 0.f, 0.f));
	};
	AddSlider(ETldmVolume::Music, TEXT("Background music"));
	AddSlider(ETldmVolume::Vehicles, TEXT("Vehicle sounds"));
	AddSlider(ETldmVolume::Effects, TEXT("Sound effects"));
	ShowSliders(GI->IsSoundEnabled());
	AddV(Content, Sliders, FMargin(0.f, 0.f, 0.f, Dp(18.f)));
	AddV(Content, MakeLine(), FMargin(0.f, 0.f, 0.f, Dp(26.f)));

	// ---- Updates ---------------------------------------------------------------------------------
	AddTitle(TEXT("Updates"));
	AddV(Content, MakeSwitchRow(TEXT("Check when the app starts"), GI->IsAutoUpdateEnabled(), [GI](bool bOn) { GI->SetAutoUpdateEnabled(bOn); }));
	UpdateArea = MakeVBox();
	AddV(Content, UpdateArea);
	RefreshUpdates();
	AddV(Content, MakeLine(), FMargin(0.f, Dp(32.f), 0.f, Dp(26.f)));

	// ---- Game progress -----------------------------------------------------------------------------
	AddTitle(TEXT("Game progress"));
	AddV(Content, MakeText(TEXT("Points and skins are saved on this phone only. Clearing them starts every vehicle from zero."), 16.f, TldmColors::Mute()),
		FMargin(0.f, Dp(4.f), 0.f, Dp(16.f)));
	ClearArea = MakeVBox();
	AddV(Content, ClearArea);
	RefreshClear(false, false);
}

void UTldmAboutScreen::RefreshUpdates()
{
	UTldmGameInstance* GI = GetTldmGameInstance();
	SeenUpdateRevision = GI->GetUpdateRevision();
	UpdateArea->ClearChildren();
	const FString Message = GI->GetUpdateMessage().IsEmpty() ? FString::Printf(TEXT("Version %s is installed."), *UTldmGameInstance::GetAppVersion()) : GI->GetUpdateMessage();
	AddV(UpdateArea, MakeText(Message, 16.f, TldmColors::Mute()), FMargin(0.f, 0.f, 0.f, Dp(12.f)));
	if (GI->GetUpdateState() == ETldmUpdateState::Available)
	{
		AddV(UpdateArea, MakeMainButton(TEXT("download"), TEXT("Download"), [GI]() { GI->OpenUpdateDownload(); }), FMargin(0.f, 0.f, 0.f, Dp(12.f)));
	}
	AddV(UpdateArea, MakePlainButton(TEXT("update"), TEXT("Check now"), [GI]() { GI->CheckForUpdates(); }, TldmColors::Ink(), TldmColors::Line()));
}

void UTldmAboutScreen::RefreshClear(bool bArmed, bool bCleared)
{
	ClearArea->ClearChildren();
	const TCHAR* Label = bCleared ? TEXT("Progress cleared") : bArmed ? TEXT("Tap again to clear it") : TEXT("Clear all progress");
	const FLinearColor Color = bCleared ? TldmColors::Mute() : TldmColors::Red();
	AddV(ClearArea, MakePlainButton(FString(), Label, [this, bArmed, bCleared]()
	{
		if (bCleared)
		{
			return;
		}
		UTldmProgressSubsystem* Progress = GetAppController()->GetProgress();
		if (bArmed && Progress)
		{
			Progress->ResetAll();
		}
		RefreshClear(!bArmed, bArmed);
	}, Color, bCleared ? TldmColors::Line() : TldmColors::Red()));
}

// ---------------------------------------------------------------------------
// Team
// ---------------------------------------------------------------------------

void UTldmAboutScreen::BuildTeam(UVerticalBox* Content)
{
	AddV(Content, MakeText(TEXT("JEVENGERS, Section 1 Group 6"), 17.f, TldmColors::Ink()), FMargin(0.f, 0.f, 0.f, Dp(4.f)));
	auto AddMember = [this, Content](const TCHAR* Photo, const TCHAR* Name, const TCHAR* Role)
	{
		UVerticalBox* Words = MakeVBox();
		AddV(Words, MakeText(Name, 17.f, TldmColors::Ink(), ETldmFont::TextBold));
		AddV(Words, MakeText(Role, 14.5f, TldmColors::Mute()));
		UHorizontalBox* Row = MakeHBox();
		if (UImage* Picture = MakePicture(Photo, Dp(64.f)))
		{
			AddH(Row, Picture, FMargin(0.f, 0.f, Dp(16.f), 0.f));
		}
		AddH(Row, Words, FMargin(0.f), true);
		AddV(Content, Row, FMargin(0.f, Dp(9.f)));
	};
	AddMember(TEXT("Team/uzair"), TEXT("Muhammad Uzair bin Shamsulbaharin"), TEXT("Project Manager, XR Developer"));
	AddMember(TEXT("Team/dhiya"), TEXT("Muhammad Dhiya Mirza bin Mohd Farish"), TEXT("Editor, Co-Animator"));
	AddMember(TEXT("Team/jeven"), TEXT("Capuras Jeven John Gelaga"), TEXT("Animator, 3D Modeller"));
	AddMember(TEXT("Team/daniel"), TEXT("Daniel Dev bin Dev Anand"), TEXT("Technical Artist"));
	AddMember(TEXT("Team/xinhao"), TEXT("Cheng Xin Hao"), TEXT("UI/UX Designer, 3D Generalist"));
	AddV(Content, MakeLine(), FMargin(0.f, Dp(12.f), 0.f, Dp(14.f)));
	AddV(Content, MakeText(TEXT("BITM3113 Interactive Media Project Management"), 19.f, TldmColors::Ink(), ETldmFont::Title));
	AddV(Content, MakeText(TEXT("FTMK, Universiti Teknikal Malaysia Melaka"), 16.f, TldmColors::Mute()), FMargin(0.f, Dp(4.f), 0.f, 0.f));
	AddV(Content, MakeText(TEXT("Student project, not an official app of the Royal Malaysian Navy or the museum. Icons: Google Material Icons (Apache 2.0). Fonts: Saira and Overpass (SIL Open Font License)."),
		14.5f, TldmColors::Mute()), FMargin(0.f, Dp(20.f), 0.f, 0.f));
}

void UTldmAboutScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (GI && UpdateArea && GI->GetUpdateRevision() != SeenUpdateRevision)
	{
		RefreshUpdates();
	}
}
