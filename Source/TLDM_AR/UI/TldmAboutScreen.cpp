#include "UI/TldmAboutScreen.h"
#include "AR/TldmColors.h"
#include "Core/TldmGameInstance.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmProgress.h"
#include "Components/Button.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

namespace
{
	constexpr float SectionGap = 40.f;
	constexpr float AvatarSize = 88.f;
}

void UTldmAboutScreen::BuildUI(UCanvasPanel* Root)
{
	ATldmPlayerController* PC = GetAppController();
	const ETldmAboutPage Page = PC ? PC->GetAboutPage() : ETldmAboutPage::Main;
	UVerticalBox* Column = MakePageColumn(Root, TldmColors::Bone());

	if (Page == ETldmAboutPage::Main)
	{
		BuildMain(MakeScrollContent(Column, FMargin(36.f, 24.f, 36.f, 40.f + NavBarReserve)));
		return;
	}

	// ---- Sub page: Back button, then the category's own content --------------------------
	UHorizontalBox* Header = MakeHBox();
	AddH(Header, MakeGlassButton(MakeIconButton(TEXT("back"), TEXT("About"), 24, 36.f, TldmColors::Clear(), TldmColors::Heading(), FMargin(24.f, 14.f), 999.f,
		[PC]() { if (PC) { PC->OpenAboutPage(ETldmAboutPage::Main); } }), 999.f, TldmColors::Bone()));
	AddV(Column, Header, FMargin(36.f, 24.f, 36.f, 0.f));

	UVerticalBox* Content = MakeScrollContent(Column, FMargin(36.f, 16.f, 36.f, 40.f + NavBarReserve));
	switch (Page)
	{
	case ETldmAboutPage::Profile:
		AddV(Content, MakeText(TEXT("Your profile"), 44, TldmColors::Heading(), true), FMargin(0.f, 0.f, 0.f, 20.f));
		BuildProfile(Content);
		break;
	case ETldmAboutPage::Guide:
		AddV(Content, MakeText(TEXT("How to play"), 44, TldmColors::Heading(), true), FMargin(0.f, 0.f, 0.f, 20.f));
		BuildGuide(Content);
		break;
	case ETldmAboutPage::Settings:
		AddV(Content, MakeText(TEXT("Settings"), 44, TldmColors::Heading(), true), FMargin(0.f, 0.f, 0.f, 20.f));
		AddV(Content, MakeCard(MakeSettings()));
		break;
	case ETldmAboutPage::Team:
		AddV(Content, MakeText(TEXT("Team and course"), 44, TldmColors::Heading(), true), FMargin(0.f, 0.f, 0.f, 20.f));
		BuildTeam(Content);
		break;
	default:
		break;
	}
}

void UTldmAboutScreen::BuildMain(UVerticalBox* Content)
{
	AddV(Content, MakeText(TEXT("ABOUT"), 17, TldmColors::BrassDark(), true, false), FMargin(0.f, 8.f, 0.f, 6.f));
	AddV(Content, MakeText(TEXT("About this app"), 46, TldmColors::Heading(), true), FMargin(0.f, 0.f, 0.f, 24.f));

	// ---- Intro (navy feature card) --------------------------------------------------
	UHorizontalBox* Intro = MakeHBox();
	AddH(Intro, MakeIconBadge(TEXT("museum"), 40.f, 76.f, 24.f, TldmColors::White(0.12f), TldmColors::Brass()), FMargin(0.f), false, VAlign_Top);
	UVerticalBox* IntroText = MakeVBox();
	AddV(IntroText, MakeText(TEXT("Museum exhibits, brought to life"), 27, TldmColors::White(), true));
	AddV(IntroText, MakeText(TEXT("Place historic Royal Malaysian Navy ships and aircraft around you, learn their parts, and take the controls."),
		22, TldmColors::White(0.8f)), FMargin(0.f, 8.f, 0.f, 0.f));
	AddH(Intro, IntroText, FMargin(22.f, 0.f, 0.f, 0.f), true, VAlign_Top);
	AddV(Content, MakeBox(TldmColors::Navy(), 30.f, FMargin(30.f), Intro), FMargin(0.f, 0.f, 0.f, 28.f));

	// ---- Categories: each opens its own page -------------------------------------------
	AddV(Content, MakeCategoryRow(TEXT("profile"), TEXT("Your profile"), TEXT("What you have learned, your points and what to try next."),
		ETldmAboutPage::Profile), FMargin(0.f, 0.f, 0.f, 14.f));
	AddV(Content, MakeCategoryRow(TEXT("tip"), TEXT("How to play"), TEXT("The three levels, points, skins and tips for good tracking."),
		ETldmAboutPage::Guide), FMargin(0.f, 0.f, 0.f, 14.f));
	AddV(Content, MakeCategoryRow(TEXT("settings"), TEXT("Settings"), TEXT("Theme, sound, game progress and updates."),
		ETldmAboutPage::Settings), FMargin(0.f, 0.f, 0.f, 14.f));
	AddV(Content, MakeCategoryRow(TEXT("team"), TEXT("Team and course"), TEXT("The JEVENGERS project team and the BITM3113 course."),
		ETldmAboutPage::Team));
}

UWidget* UTldmAboutScreen::MakeCategoryRow(const FString& Icon, const FString& Title, const FString& Body, ETldmAboutPage Page)
{
	ATldmPlayerController* PC = GetAppController();
	UHorizontalBox* Row = MakeHBox();
	AddH(Row, MakeIconBadge(Icon, 34.f, 68.f, 20.f, TldmColors::BrassTint(), TldmColors::BrassDark()));
	UVerticalBox* Text = MakeVBox();
	AddV(Text, MakeText(Title, 25, TldmColors::Heading(), true));
	AddV(Text, MakeText(Body, 20, TldmColors::Muted()), FMargin(0.f, 2.f, 0.f, 0.f));
	AddH(Row, Text, FMargin(20.f, 0.f, 12.f, 0.f), true);
	if (UImage* Arrow = MakeIcon(TEXT("next"), 30.f, TldmColors::BrassDark()))
	{
		AddH(Row, Arrow);
	}
	return Springy(MakeButton(Row, TldmColors::Paper(), 28.f, FMargin(24.f, 22.f),
		[PC, Page]() { if (PC) { PC->OpenAboutPage(Page); } }));
}

void UTldmAboutScreen::BuildProfile(UVerticalBox* Content)
{
	ATldmPlayerController* PC = GetAppController();
	const UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr;
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (!Progress || !GI)
	{
		return;
	}
	const TArray<FTldmExhibit>& Exhibits = GI->GetExhibits();

	// ---- Summary over every vehicle ------------------------------------------------------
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
	UVerticalBox* Summary = MakeVBox();
	UHorizontalBox* TotalRow = MakeHBox();
	AddH(TotalRow, MakeText(TEXT("Points earned"), 26, TldmColors::White(), true, false), FMargin(0.f), true);
	AddH(TotalRow, MakeChip(FString::Printf(TEXT("%d PTS"), Progress->GetTotalPoints()), TldmColors::Brass(), TldmColors::White()));
	AddV(Summary, TotalRow);
	AddV(Summary, MakeText(TEXT("All vehicles together. Each vehicle keeps its own points, and only those unlock its skins."), 19, TldmColors::White(0.75f)),
		FMargin(0.f, 6.f, 0.f, 18.f));
	UHorizontalBox* Stats = MakeHBox();
	auto AddStat = [this, Stats](const FString& Label, const FString& Value)
	{
		UVerticalBox* Cell = MakeVBox();
		AddV(Cell, MakeText(Value, 28, TldmColors::White(), true, false));
		AddV(Cell, MakeText(Label, 18, TldmColors::White(0.75f), false, false), FMargin(0.f, 2.f, 0.f, 0.f));
		AddH(Stats, Cell, FMargin(0.f, 0.f, 12.f, 0.f), true, VAlign_Top);
	};
	AddStat(TEXT("Parts read"), FString::Printf(TEXT("%d / %d"), Read, Parts));
	AddStat(TEXT("Answers right"), FString::Printf(TEXT("%d / %d"), Correct, Parts));
	AddStat(TEXT("Missions done"), FString::Printf(TEXT("%d / %d"), MissionsDone, Missions));
	AddV(Summary, Stats);
	AddV(Content, MakeBox(TldmColors::Navy(), 28.f, FMargin(28.f), Summary));

	// ---- What to try next ------------------------------------------------------------------
	TArray<FString> Suggestions;
	for (const FTldmExhibit& Exhibit : Exhibits)
	{
		const int32 Unread = Exhibit.Hotspots.Num() - Progress->GetReadCount(Exhibit.Id);
		const int32 NotRight = Exhibit.Hotspots.Num() - Progress->GetCorrectCount(Exhibit);
		const int32 Best = Progress->GetBestMissionScore(Exhibit.Id);
		if (Unread > 0)
		{
			Suggestions.Add(FString::Printf(TEXT("Read the %d remaining %s %s in Level 1 Explore."), Unread, *Exhibit.ShortName, Unread == 1 ? TEXT("part") : TEXT("parts")));
		}
		else if (NotRight > 0)
		{
			Suggestions.Add(FString::Printf(TEXT("Find and answer %d more %s %s in Level 2 Discover."), NotRight, *Exhibit.ShortName, NotRight == 1 ? TEXT("part") : TEXT("parts")));
		}
		else if (Exhibit.Mission.IsValid() && Best < Exhibit.Mission.GetMaxScore())
		{
			Suggestions.Add(Best > 0
				? FString::Printf(TEXT("Beat your best score of %d in the %s mission. Faster runs earn more."), Best, *Exhibit.Mission.Title)
				: FString::Printf(TEXT("Play the %s mission in Level 3 Command for up to %d points."), *Exhibit.Mission.Title, Exhibit.Mission.GetMaxScore()));
		}
		if (const FTldmSkin* Next = Progress->GetNextLockedSkin(Exhibit.Id))
		{
			Suggestions.Add(FString::Printf(TEXT("Earn %d more %s points to unlock the %s skin."),
				Next->Points - Progress->GetExhibitPoints(Exhibit.Id), *Exhibit.ShortName, *Next->Name));
		}
	}
	AddV(Content, MakeSectionHeader(TEXT("Next steps"), TEXT("What to try next")), FMargin(0.f, SectionGap, 0.f, 18.f));
	UVerticalBox* Next = MakeVBox();
	if (Suggestions.Num() == 0)
	{
		Suggestions.Add(TEXT("You have done everything in the app. Well done. Visit the museum to see the real vehicles."));
	}
	for (int32 i = 0; i < Suggestions.Num(); ++i)
	{
		UHorizontalBox* Row = MakeHBox();
		AddH(Row, MakeIconBadge(TEXT("tip"), 24.f, 44.f, 22.f, TldmColors::BrassTint(), TldmColors::BrassDark()), FMargin(0.f), false, VAlign_Top);
		AddH(Row, MakeText(Suggestions[i], 21, TldmColors::Ink()), FMargin(16.f, 6.f, 0.f, 0.f), true, VAlign_Top);
		AddV(Next, Row, FMargin(0.f, i > 0 ? 16.f : 0.f, 0.f, 0.f));
	}
	AddV(Content, MakeCard(Next));

	// ---- One card per vehicle: what was learned and its own points ------------------------
	AddV(Content, MakeSectionHeader(TEXT("By vehicle"), TEXT("What you have learned")), FMargin(0.f, SectionGap, 0.f, 18.f));
	for (const FTldmExhibit& Exhibit : Exhibits)
	{
		UVerticalBox* Card = MakeVBox();
		UHorizontalBox* Title = MakeHBox();
		AddH(Title, MakeText(Exhibit.ShortName, 26, TldmColors::Heading(), true, false), FMargin(0.f), true);
		AddH(Title, MakeChip(FString::Printf(TEXT("%d PTS"), Progress->GetExhibitPoints(Exhibit.Id)), TldmColors::Brass(), TldmColors::White()));
		AddV(Card, Title, FMargin(0.f, 0.f, 0.f, 12.f));

		TArray<FString> Learned;
		for (int32 i = 0; i < Exhibit.Hotspots.Num(); ++i)
		{
			if (Progress->IsHotspotRead(Exhibit.Id, i))
			{
				Learned.Add(Exhibit.Hotspots[i].Title);
			}
		}
		AddV(Card, MakeText(Learned.Num() > 0
			? FString::Printf(TEXT("Learned: %s."), *FString::Join(Learned, TEXT(", ")))
			: FString(TEXT("Not started. Open it in AR and read the brass pins.")), 20, TldmColors::Ink()));

		const int32 Best = Progress->GetBestMissionScore(Exhibit.Id);
		FString Line = FString::Printf(TEXT("%d of %d answers right"), Progress->GetCorrectCount(Exhibit), Exhibit.Hotspots.Num());
		if (Exhibit.Mission.IsValid())
		{
			Line += Best > 0 ? FString::Printf(TEXT("  ·  mission best %d of %d"), Best, Exhibit.Mission.GetMaxScore())
				: FString(TEXT("  ·  mission not played"));
		}
		Line += FString::Printf(TEXT("  ·  %d of %d skins"), Progress->GetUnlockedSkinCount(Exhibit.Id), Progress->GetSkins().Num());
		AddV(Card, MakeText(Line, 19, TldmColors::Muted()), FMargin(0.f, 8.f, 0.f, 0.f));
		AddV(Content, MakeCard(Card), FMargin(0.f, 0.f, 0.f, 14.f));
	}
}

void UTldmAboutScreen::BuildGuide(UVerticalBox* Content)
{
	UVerticalBox* Guide = MakeVBox();
	AddV(Guide, MakeInfoRow(TEXT("camera"), TEXT("Camera"),
		TEXT("Off: the exhibit appears in a virtual scene. On: aim at a floor, wait for the cyan ring, then tap to place.")));
	AddV(Guide, MakeInfoRow(TEXT("explore"), TEXT("Level 1: Explore"),
		TEXT("Learn and explore. Place the model, pinch to resize, drag or twist to turn it left and right. Tap the brass pins to read about each part.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Guide, MakeInfoRow(TEXT("search"), TEXT("Level 2: Discover"),
		TEXT("Test your memory. The pins are hidden and the app names a part. Tap it on the model, then answer its question. A first-try find earns 50 points and a correct answer earns 100. A miss costs nothing and brings a tip.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Guide, MakeInfoRow(TEXT("operate"), TEXT("Level 3: Command"),
		TEXT("Left thumb sets the throttle, right thumb turns the helm. Start the timed mission to earn points, or drive freely.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Guide, MakeInfoRow(TEXT("palette"), TEXT("Points and skins"),
		TEXT("Every level is open from the start. Each vehicle has its own points, so the quizzes and mission of a vehicle unlock that vehicle's skins. Tap the Skin button in AR to switch between unlocked skins.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Guide, MakeInfoRow(TEXT("reset"), TEXT("Reset"),
		TEXT("Clears the placement if tracking drifts. In the virtual scene it restores the original view. In Command it brings the vehicle back to centre. It never clears your progress.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Content, MakeCard(Guide));

	AddV(Content, MakeSectionHeader(TEXT("Tips"), TEXT("Best results")), FMargin(0.f, SectionGap, 0.f, 18.f));
	UVerticalBox* Tips = MakeVBox();
	AddV(Tips, MakeInfoRow(TEXT("tip"), TEXT("Good light, textured surface"),
		TEXT("Wooden tables, rugs and tiled floors track well. Plain white tables, glass and mirrors are hard for the camera.")));
	AddV(Tips, MakeInfoRow(TEXT("swipe"), TEXT("Move slowly"),
		TEXT("Sweep the phone gently while scanning. Fast moves make tracking slip.")), FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Content, MakeCard(Tips));
}

void UTldmAboutScreen::BuildTeam(UVerticalBox* Content)
{
	AddV(Content, MakeSectionHeader(TEXT("JEVENGERS  ·  Section 1 Group 6"), TEXT("Project team")), FMargin(0.f, 0.f, 0.f, 18.f));
	UVerticalBox* Team = MakeVBox();
	AddV(Team, MakeMemberRow(TEXT("Team/uzair"), TEXT("MU"), TEXT("Muhammad Uzair bin Shamsulbaharin"), TEXT("Project Manager, XR Developer")));
	AddV(Team, MakeMemberRow(TEXT("Team/dhiya"), TEXT("DM"), TEXT("Muhammad Dhiya Mirza bin Mohd Farish"), TEXT("Editor, Co-Animator")), FMargin(0.f, 20.f, 0.f, 0.f));
	AddV(Team, MakeMemberRow(TEXT("Team/jeven"), TEXT("CJ"), TEXT("Capuras Jeven John Gelaga"), TEXT("Animator, 3D Modeller")), FMargin(0.f, 20.f, 0.f, 0.f));
	AddV(Team, MakeMemberRow(TEXT("Team/daniel"), TEXT("DD"), TEXT("Daniel Dev bin Dev Anand"), TEXT("Technical Artist")), FMargin(0.f, 20.f, 0.f, 0.f));
	AddV(Team, MakeMemberRow(TEXT("Team/xinhao"), TEXT("XH"), TEXT("Cheng Xin Hao"), TEXT("UI/UX Designer, 3D Generalist")), FMargin(0.f, 20.f, 0.f, 0.f));
	AddV(Content, MakeCard(Team));

	AddV(Content, MakeSectionHeader(TEXT("Course"), TEXT("Academic project")), FMargin(0.f, SectionGap, 0.f, 18.f));
	AddV(Content, MakeCard(MakeInfoRow(TEXT("school"), TEXT("BITM3113 Interactive Media Project Management"),
		TEXT("Faculty of Information and Communication Technology (FTMK), Universiti Teknikal Malaysia Melaka (UTeM)"))));

	AddV(Content, MakeText(TEXT("Academic prototype. Not an official app of the Royal Malaysian Navy or the museum. Icons: Google Material Icons (Apache 2.0)."),
		17, TldmColors::Muted(), false, true, ETextJustify::Center), FMargin(0.f, 32.f, 0.f, 0.f));
}

UWidget* UTldmAboutScreen::MakeSettings()
{
	ATldmPlayerController* PC = GetAppController();
	UTldmGameInstance* GI = GetTldmGameInstance();
	UVerticalBox* Box = MakeVBox();

	// Theme
	AddV(Box, MakeText(TEXT("Theme"), 24, TldmColors::Heading(), true));
	AddV(Box, MakeText(TEXT("Dark mode is easier on the eyes in dim museum halls."), 20, TldmColors::Muted()), FMargin(0.f, 4.f, 0.f, 14.f));
	AddV(Box, MakeSegmented({ TEXT("light"), TEXT("dark") }, { TEXT("Light"), TEXT("Dark") }, TldmColors::IsDark() ? 1 : 0, TldmColors::Paper(),
		[PC](int32 Index)
		{
			if (PC && (Index == 1) != TldmColors::IsDark())
			{
				PC->ToggleDarkMode();
			}
		}));

	AddV(Box, MakeSizeBox(MakeBox(TldmColors::Line(), 0.f, FMargin(0.f)), 0.f, 2.f), FMargin(0.f, 28.f));

	// Sound
	AddV(Box, MakeText(TEXT("Sound"), 24, TldmColors::Heading(), true));
	AddV(Box, MakeText(TEXT("Turn all sound on or off, or set the volume of each kind below."), 20, TldmColors::Muted()),
		FMargin(0.f, 4.f, 0.f, 14.f));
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
	AddV(Box, MakeSegmented({ FString(), FString() }, { TEXT("On"), TEXT("Off") }, (GI && GI->IsSoundEnabled()) ? 0 : 1, TldmColors::Paper(),
		[GI, ShowSliders](int32 Index)
		{
			if (GI && GI->IsSoundEnabled() != (Index == 0))
			{
				GI->SetSoundEnabled(Index == 0);
			}
			ShowSliders(Index == 0);
		}));
	auto AddSlider = [this, GI, Sliders](ETldmVolume Group, const TCHAR* Title, const TCHAR* Body)
	{
		AddV(Sliders, MakeSlider(Title, Body, GI ? GI->GetVolume(Group) : 1.f, TldmColors::Paper(),
			[GI, Group](float Value, bool bDone)
			{
				if (GI)
				{
					GI->SetVolume(Group, Value, bDone);
					if (bDone)
					{
						GI->PreviewVolume(Group);
					}
				}
			}), FMargin(0.f, 18.f, 0.f, 0.f));
	};
	AddSlider(ETldmVolume::Music, TEXT("Background music"), TEXT("The quiet music that plays on every page."));
	AddSlider(ETldmVolume::Vehicles, TEXT("Vehicle sounds"), TEXT("Engines, rotor and sonar."));
	AddSlider(ETldmVolume::Effects, TEXT("Sound effects"), TEXT("Answers, pins, missions and unlocks."));
	ShowSliders(GI && GI->IsSoundEnabled());
	AddV(Box, Sliders, FMargin(0.f, 6.f, 0.f, 0.f));

	AddV(Box, MakeSizeBox(MakeBox(TldmColors::Line(), 0.f, FMargin(0.f)), 0.f, 2.f), FMargin(0.f, 28.f));

	// Game progress
	AddV(Box, MakeText(TEXT("Game progress"), 24, TldmColors::Heading(), true));
	AddV(Box, MakeText(TEXT("Points, level progress and skins are saved on this phone. Clearing them starts every exhibit again from Level 1."),
		20, TldmColors::Muted()), FMargin(0.f, 4.f, 0.f, 14.f));
	// Two taps, so a stray touch cannot wipe a visitor's progress.
	UTextBlock* ResetLabel = MakeText(TEXT("Reset progress"), 21, TldmColors::Danger(), true, false);
	TWeakObjectPtr<UTextBlock> WeakLabel(ResetLabel);
	TSharedRef<bool> bArmed = MakeShared<bool>(false);
	AddV(Box, MakeGlassButton(MakeButton(ResetLabel, TldmColors::Clear(), 999.f, FMargin(24.f, 14.f),
		[PC, WeakLabel, bArmed]()
		{
			if (!*bArmed)
			{
				*bArmed = true;
				if (WeakLabel.IsValid())
				{
					WeakLabel->SetText(FText::FromString(TEXT("Tap again to clear all progress")));
				}
				return;
			}
			if (UTldmProgressSubsystem* Progress = PC ? PC->GetProgress() : nullptr)
			{
				Progress->ResetAll();
			}
			if (PC)
			{
				PC->ShowScreen(ETldmScreen::About, ETldmTransition::None);
			}
		}), 999.f, TldmColors::Paper()), FMargin(0.f), HAlign_Left);

	AddV(Box, MakeSizeBox(MakeBox(TldmColors::Line(), 0.f, FMargin(0.f)), 0.f, 2.f), FMargin(0.f, 28.f));

	// Updates
	AddV(Box, MakeText(TEXT("Updates"), 24, TldmColors::Heading(), true));
	AddV(Box, MakeText(FString::Printf(TEXT("Installed version %s. New versions are published on GitHub."), *UTldmGameInstance::GetAppVersion()),
		20, TldmColors::Muted()), FMargin(0.f, 4.f, 0.f, 14.f));
	AddV(Box, MakeText(TEXT("Check automatically when the app starts"), 21, TldmColors::Ink()), FMargin(0.f, 0.f, 0.f, 10.f));
	AddV(Box, MakeSegmented({ FString(), FString() }, { TEXT("On"), TEXT("Off") }, (GI && GI->IsAutoUpdateEnabled()) ? 0 : 1, TldmColors::Paper(),
		[GI](int32 Index)
		{
			if (GI)
			{
				GI->SetAutoUpdateEnabled(Index == 0);
			}
		}));

	UpdateStatus = MakeText(TEXT(""), 20, TldmColors::BrassDark(), true);
	AddV(Box, UpdateStatus, FMargin(0.f, 18.f, 0.f, 14.f));

	UHorizontalBox* Buttons = MakeHBox();
	AddH(Buttons, MakeGlassButton(MakeIconButton(TEXT("update"), TEXT("Check now"), 21, 30.f, TldmColors::Clear(), TldmColors::Heading(), FMargin(24.f, 14.f), 999.f,
		[GI]() { if (GI) { GI->CheckForUpdates(); } }), 999.f, TldmColors::Paper()));
	UWidget* Download = MakeGlassButton(MakeIconButton(TEXT("download"), TEXT("Download"), 21, 30.f, TldmColors::Clear(), TldmColors::White(), FMargin(24.f, 14.f), 999.f,
		[GI]() { if (GI) { GI->OpenUpdateDownload(); } }), 999.f, TldmColors::Paper(), BrassGlass());
	DownloadButton = Download;
	AddH(Buttons, Download, FMargin(12.f, 0.f, 0.f, 0.f));
	AddV(Box, Buttons, FMargin(0.f), HAlign_Left);
	return Box;
}

void UTldmAboutScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (!GI || !UpdateStatus || GI->GetUpdateRevision() == SeenUpdateRevision)
	{
		return;
	}
	SeenUpdateRevision = GI->GetUpdateRevision();
	const FString Message = GI->GetUpdateMessage().IsEmpty() ? FString(TEXT("Not checked yet.")) : GI->GetUpdateMessage();
	UpdateStatus->SetText(FText::FromString(Message));
	if (DownloadButton)
	{
		DownloadButton->SetVisibility(GI->GetUpdateState() == ETldmUpdateState::Available ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

UWidget* UTldmAboutScreen::MakeCard(UWidget* Content)
{
	return MakeBox(TldmColors::Paper(), 28.f, FMargin(28.f), Content);
}

UWidget* UTldmAboutScreen::MakeMemberRow(const FString& Photo, const FString& Initials, const FString& Name, const FString& Role)
{
	// Round photo from Content/UI/Icons/Team. Without the file, the initials take its place.
	UWidget* Avatar = MakeIcon(Photo, AvatarSize, TldmColors::White());
	if (!Avatar)
	{
		UBorder* Circle = MakeBox(TldmColors::Brass(), AvatarSize * 0.5f, FMargin(0.f));
		Circle->SetHorizontalAlignment(HAlign_Center); // before the content: a border hands these to its slot when it is filled
		Circle->SetVerticalAlignment(VAlign_Center);
		Circle->SetContent(MakeText(Initials, 26, TldmColors::White(), true, false, ETextJustify::Center));
		Avatar = Circle;
	}

	UHorizontalBox* Row = MakeHBox();
	AddH(Row, MakeSizeBox(Avatar, AvatarSize, AvatarSize));
	UVerticalBox* Text = MakeVBox();
	AddV(Text, MakeText(Name, 23, TldmColors::Heading(), true));
	AddV(Text, MakeText(Role, 20, TldmColors::Muted()), FMargin(0.f, 2.f, 0.f, 0.f));
	AddH(Row, Text, FMargin(20.f, 0.f, 0.f, 0.f), true);
	return Row;
}
