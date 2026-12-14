#include "UI/TldmAboutScreen.h"
#include "AR/TldmColors.h"
#include "Core/TldmGameInstance.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmProgress.h"
#include "Components/Button.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

namespace
{
	constexpr float SectionGap = 40.f;
}

void UTldmAboutScreen::BuildUI(UCanvasPanel* Root)
{
	UVerticalBox* Column = MakePageColumn(Root, TldmColors::Bone());
	UVerticalBox* Content = MakeScrollContent(Column, FMargin(36.f, 24.f, 36.f, 40.f + NavBarReserve));

	// ---- Header -------------------------------------------------------------------
	AddV(Content, MakeText(TEXT("ABOUT"), 17, TldmColors::BrassDark(), true, false), FMargin(0.f, 8.f, 0.f, 6.f));
	AddV(Content, MakeText(TEXT("About this app"), 46, TldmColors::Heading(), true), FMargin(0.f, 0.f, 0.f, 24.f));

	// ---- Intro (navy feature card) --------------------------------------------------
	UHorizontalBox* Intro = MakeHBox();
	AddH(Intro, MakeIconBadge(TEXT("museum"), 40.f, 76.f, 24.f, TldmColors::White(0.12f), TldmColors::Brass()), FMargin(0.f), false, VAlign_Top);
	UVerticalBox* IntroText = MakeVBox();
	AddV(IntroText, MakeText(TEXT("Museum exhibits, brought to life"), 27, TldmColors::White(), true));
	AddV(IntroText, MakeText(TEXT("Place historic Royal Malaysian Navy ships and aircraft around you, see how their systems move, and take the controls."),
		22, TldmColors::White(0.8f)), FMargin(0.f, 8.f, 0.f, 0.f));
	AddH(Intro, IntroText, FMargin(22.f, 0.f, 0.f, 0.f), true, VAlign_Top);
	AddV(Content, MakeBox(TldmColors::Navy(), 30.f, FMargin(30.f), Intro));

	// ---- Settings ---------------------------------------------------------------------
	AddV(Content, MakeSectionHeader(TEXT("Settings"), TEXT("Appearance, sound and updates")), FMargin(0.f, SectionGap, 0.f, 18.f));
	AddV(Content, MakeCard(MakeSettings()));

	// ---- How to use -------------------------------------------------------------------
	AddV(Content, MakeSectionHeader(TEXT("Guide"), TEXT("How to use it")), FMargin(0.f, SectionGap, 0.f, 18.f));
	UVerticalBox* Guide = MakeVBox();
	AddV(Guide, MakeInfoRow(TEXT("camera"), TEXT("Camera"),
		TEXT("Off: the exhibit appears in a virtual scene. On: aim at a floor, wait for the cyan ring, then tap to place.")));
	AddV(Guide, MakeInfoRow(TEXT("explore"), TEXT("Level 1: Explore"),
		TEXT("Learn and explore. Place the model, pinch to resize, drag to turn it any way and twist to roll it. Tap the brass pins to read about each part.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Guide, MakeInfoRow(TEXT("search"), TEXT("Level 2: Discover"),
		TEXT("Test your memory. The pins are hidden and the app names a part. Tap it on the model, then answer its question. A first-try find earns 50 points and a correct answer earns 100. A miss costs nothing and brings a tip.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Guide, MakeInfoRow(TEXT("operate"), TEXT("Level 3: Command"),
		TEXT("Left thumb sets the throttle, right thumb turns the helm. Start the timed mission to earn points, or drive freely.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Guide, MakeInfoRow(TEXT("ar"), TEXT("Points and skins"),
		TEXT("Every level is open from the start. Points from Discover and Command add up across all exhibits. More points unlock more skin options on each exhibit page.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Guide, MakeInfoRow(TEXT("reset"), TEXT("Reset"),
		TEXT("Clears the placement if tracking drifts. In the virtual scene it restores the original view. In Command it brings the vehicle back to centre. It never clears your progress.")),
		FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Content, MakeCard(Guide));

	// ---- Tips -------------------------------------------------------------------------
	AddV(Content, MakeSectionHeader(TEXT("Tips"), TEXT("Best results")), FMargin(0.f, SectionGap, 0.f, 18.f));
	UVerticalBox* Tips = MakeVBox();
	AddV(Tips, MakeInfoRow(TEXT("tip"), TEXT("Good light, textured surface"),
		TEXT("Wooden tables, rugs and tiled floors track well. Plain white tables, glass and mirrors are hard for the camera.")));
	AddV(Tips, MakeInfoRow(TEXT("swipe"), TEXT("Move slowly"),
		TEXT("Sweep the phone gently while scanning. Fast moves make tracking slip.")), FMargin(0.f, 24.f, 0.f, 0.f));
	AddV(Content, MakeCard(Tips));

	// ---- Team ---------------------------------------------------------------------------
	AddV(Content, MakeSectionHeader(TEXT("JEVENGERS  \u00B7  Section 1 Group 6"), TEXT("Project team")), FMargin(0.f, SectionGap, 0.f, 18.f));
	UVerticalBox* Team = MakeVBox();
	AddV(Team, MakeMemberRow(TEXT("MU"), TEXT("Muhammad Uzair bin Shamsulbaharin"), TEXT("Project Manager, XR Developer")));
	AddV(Team, MakeMemberRow(TEXT("DM"), TEXT("Muhammad Dhiya Mirza bin Mohd Farish"), TEXT("Editor, Co-Animator")), FMargin(0.f, 20.f, 0.f, 0.f));
	AddV(Team, MakeMemberRow(TEXT("CJ"), TEXT("Capuras Jeven John Gelaga"), TEXT("Animator, 3D Modeller")), FMargin(0.f, 20.f, 0.f, 0.f));
	AddV(Team, MakeMemberRow(TEXT("DD"), TEXT("Daniel Dev bin Dev Anand"), TEXT("Technical Artist")), FMargin(0.f, 20.f, 0.f, 0.f));
	AddV(Team, MakeMemberRow(TEXT("XH"), TEXT("Cheng Xin Hao"), TEXT("UI/UX Designer, 3D Generalist")), FMargin(0.f, 20.f, 0.f, 0.f));
	AddV(Content, MakeCard(Team));

	// ---- Course -------------------------------------------------------------------------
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
	AddV(Box, MakeSegmented({ TEXT("light"), TEXT("dark") }, { TEXT("Light"), TEXT("Dark") }, TldmColors::IsDark() ? 1 : 0,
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
	AddV(Box, MakeText(TEXT("Short cues for right answers, missions and unlocks, plus quiet ambient music."), 20, TldmColors::Muted()),
		FMargin(0.f, 4.f, 0.f, 14.f));
	AddV(Box, MakeSegmented({ FString(), FString() }, { TEXT("On"), TEXT("Off") }, (GI && GI->IsSoundEnabled()) ? 0 : 1,
		[this, GI](int32 Index)
		{
			if (GI && GI->IsSoundEnabled() != (Index == 0))
			{
				GI->SetSoundEnabled(Index == 0);
				if (ATldmPlayerController* Controller = GetAppController())
				{
					Controller->ShowScreen(ETldmScreen::About, ETldmTransition::None); // redraw the selection
				}
			}
		}));

	AddV(Box, MakeSizeBox(MakeBox(TldmColors::Line(), 0.f, FMargin(0.f)), 0.f, 2.f), FMargin(0.f, 28.f));

	// Game progress
	AddV(Box, MakeText(TEXT("Game progress"), 24, TldmColors::Heading(), true));
	AddV(Box, MakeText(TEXT("Points, level progress and skins are saved on this phone. Clearing them starts every exhibit again from Level 1."),
		20, TldmColors::Muted()), FMargin(0.f, 4.f, 0.f, 14.f));
	// Two taps, so a stray touch cannot wipe a visitor's progress.
	UTextBlock* ResetLabel = MakeText(TEXT("Reset progress"), 21, TldmColors::Danger(), true, false);
	TWeakObjectPtr<UTextBlock> WeakLabel(ResetLabel);
	TSharedRef<bool> bArmed = MakeShared<bool>(false);
	AddV(Box, Springy(MakeButton(ResetLabel, TldmColors::Paper(), 999.f, FMargin(24.f, 14.f),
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
		})), FMargin(0.f), HAlign_Left);

	AddV(Box, MakeSizeBox(MakeBox(TldmColors::Line(), 0.f, FMargin(0.f)), 0.f, 2.f), FMargin(0.f, 28.f));

	// Updates
	AddV(Box, MakeText(TEXT("Updates"), 24, TldmColors::Heading(), true));
	AddV(Box, MakeText(FString::Printf(TEXT("Installed version %s. New versions are published on GitHub."), *UTldmGameInstance::GetAppVersion()),
		20, TldmColors::Muted()), FMargin(0.f, 4.f, 0.f, 14.f));
	AddV(Box, MakeText(TEXT("Check automatically when the app starts"), 21, TldmColors::Ink()), FMargin(0.f, 0.f, 0.f, 10.f));
	AddV(Box, MakeSegmented({ FString(), FString() }, { TEXT("On"), TEXT("Off") }, (GI && GI->IsAutoUpdateEnabled()) ? 0 : 1,
		[this, GI](int32 Index)
		{
			if (GI)
			{
				GI->SetAutoUpdateEnabled(Index == 0);
				if (ATldmPlayerController* Controller = GetAppController())
				{
					Controller->ShowScreen(ETldmScreen::About, ETldmTransition::None); // redraw the selection
				}
			}
		}));

	UpdateStatus = MakeText(TEXT(""), 20, TldmColors::BrassDark(), true);
	AddV(Box, UpdateStatus, FMargin(0.f, 18.f, 0.f, 14.f));

	UHorizontalBox* Buttons = MakeHBox();
	AddH(Buttons, Springy(MakeIconButton(TEXT("update"), TEXT("Check now"), 21, 30.f, TldmColors::Navy(), TldmColors::White(), FMargin(24.f, 14.f), 999.f,
		[GI]() { if (GI) { GI->CheckForUpdates(); } })));
	UButton* Download = MakeIconButton(TEXT("download"), TEXT("Download"), 21, 30.f, TldmColors::Brass(), TldmColors::White(), FMargin(24.f, 14.f), 999.f,
		[GI]() { if (GI) { GI->OpenUpdateDownload(); } });
	Springy(Download);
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

UWidget* UTldmAboutScreen::MakeMemberRow(const FString& Initials, const FString& Name, const FString& Role)
{
	UBorder* Avatar = MakeBox(TldmColors::Brass(), 32.f, FMargin(0.f), MakeText(Initials, 21, TldmColors::White(), true, false, ETextJustify::Center));
	Avatar->SetHorizontalAlignment(HAlign_Center);
	Avatar->SetVerticalAlignment(VAlign_Center);

	UHorizontalBox* Row = MakeHBox();
	AddH(Row, MakeSizeBox(Avatar, 64.f, 64.f));
	UVerticalBox* Text = MakeVBox();
	AddV(Text, MakeText(Name, 23, TldmColors::Heading(), true));
	AddV(Text, MakeText(Role, 20, TldmColors::Muted()), FMargin(0.f, 2.f, 0.f, 0.f));
	AddH(Row, Text, FMargin(20.f, 0.f, 0.f, 0.f), true);
	return Row;
}
