#include "Core/TldmPlayerController.h"
#include "Core/TldmGameInstance.h"
#include "Core/TldmProgress.h"
#include "Core/TldmARPawn.h"
#include "AR/TldmARManager.h"
#include "AR/TldmPreviewStudio.h"
#include "AR/TldmExhibitActor.h"
#include "AR/TldmVirtualStage.h"
#include "UI/TldmScreen.h"
#include "UI/TldmHomeScreen.h"
#include "UI/TldmSplashScreen.h"
#include "UI/TldmCollectionScreen.h"
#include "UI/TldmDetailScreen.h"
#include "UI/TldmAboutScreen.h"
#include "UI/TldmARScreen.h"
#include "UI/TldmNavBar.h"
#include "ARPin.h"
#include "ARTraceResult.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "InputCoreTypes.h"

namespace
{
	/** Far above the page counter, which grows by one per page change. */
	constexpr int32 NavBarZOrder = 1000000;
}

namespace
{
	constexpr float DiscoverRadiusFraction = 0.16f; // of viewport width; tapping a part: a wider net, since the pin is still hidden
	constexpr float DragDegreesPerScreen = 300.f;   // one full-width swipe
	constexpr float DriftDistance = 30.f;           // cm from a tracked surface before the model counts as drifted
	constexpr float DriftPromptSeconds = 2.f;       // drifted this long before the card shows
	constexpr float DriftCalmSeconds = 1.f;         // back in place this long before the card hides by itself
	constexpr double DriftSnoozeSeconds = 15.0;     // quiet time after "Keep"
	constexpr float OffScreenMargin = 0.15f;        // the anchor may sit this far past the screen edge
	constexpr int32 TipsBeforeShowing = 3;          // Level 2: after this many misses the pin of the part shows
	constexpr float LiftPerScreen = 120.f;          // model-space cm for a full-height two-finger drag
	constexpr double ToastSeconds = 2.5;
	constexpr float SplashSeconds = 2.2f;
	constexpr float VirtualModelYaw = 150.f;        // three-quarter view towards the fixed camera
	constexpr float MissionZoomSpeed = 5.f;         // how quickly the model eases to its mission size
	constexpr float CameraPullSpeed = 220.f;        // cm/s, virtual camera moving back for a mission
	constexpr float MaxCameraPullBack = 1200.f;     // cm behind the stage viewpoint
	constexpr float ModelMaxLift = 60.f;            // the exhibit's own lift limit (SetUserLift), model-space cm
	constexpr float VirtualLiftReach = 0.95f;       // full lift at normal size: the base rises almost to the middle
	constexpr float VirtualLiftRest = 0.7f;         // without any lift: the vehicle stands around the middle, clear of the controls
	constexpr float VehicleRestY = 0.47f;           // where that puts the middle of the vehicle, as a share of the screen height
	constexpr float MaxViewTilt = 6.f;              // degrees; more would lose the horizon
	constexpr float FollowEase = 11.f;              // how quickly the virtual camera follows the vehicle
	constexpr float InspectWidth = 0.95f;           // share of the screen width the vehicle may fill in Explore and Discover
	constexpr float DriveWidth = 0.84f;             // the same in Command, with room for the camera to catch up
	constexpr float DriveTopRoom = 0.025f;          // share of the screen height kept free under the top bar in Command
	constexpr float FreeDriveCover = 0.35f;         // most of the screen height the controls can claim from the vehicle in Command
	constexpr float SmallestPlacedScale = 0.4f;     // a vehicle placed close to the phone shrinks no further than this
	constexpr float DefaultMarkerAltitude = 32.f;          // default height of an aerial marker, as in the exhibit actor
	const FVector StudioLocation(0.f, 0.f, -100000.f);
}

ATldmPlayerController::ATldmPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
	bEnableTouchEvents = true;
}

void ATldmPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}

	ActivateTouchInterface(nullptr); // No virtual joysticks.

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);

	FActorSpawnParameters Params;
	Params.Owner = this;
	ARManager = GetWorld()->SpawnActor<ATldmARManager>(ATldmARManager::StaticClass(), FTransform::Identity, Params);
	Studio = GetWorld()->SpawnActor<ATldmPreviewStudio>(ATldmPreviewStudio::StaticClass(), FTransform(StudioLocation), Params);
	VirtualStage = GetWorld()->SpawnActor<ATldmVirtualStage>(ATldmVirtualStage::StaticClass(), FTransform::Identity, Params);
	if (VirtualStage)
	{
		VirtualStage->SetStageVisible(false);
	}

	if (const UTldmGameInstance* GI = GetTldmGameInstance())
	{
		SelectedIndex = FMath::Max(0, GI->GetFeaturedIndex());
	}

	RebuildNavBar();

	// App startup screen first, then Home. Covers the moment the engine finishes loading.
	ShowScreen(ETldmScreen::Splash, ETldmTransition::None);
	GetWorldTimerManager().SetTimer(SplashTimer, this, &ATldmPlayerController::FinishSplash, SplashSeconds, false);
}

void ATldmPlayerController::FinishSplash()
{
	ShowScreen(ETldmScreen::Home, ETldmTransition::Fade);
	UTldmGameInstance* GI = GetTldmGameInstance();
	if (GI)
	{
		GI->StartMusic();
	}
	if (GI && GI->IsAutoUpdateEnabled())
	{
		GI->CheckForUpdates();
	}
}

void ATldmPlayerController::ToggleDarkMode()
{
	if (UTldmGameInstance* GI = GetTldmGameInstance())
	{
		GI->SetDarkMode(!GI->IsDarkMode());
	}
	RebuildNavBar();
	ShowScreen(CurrentScreenId, ETldmTransition::Fade);
}

void ATldmPlayerController::RebuildNavBar()
{
	if (NavBar)
	{
		NavBar->RemoveFromParent();
		NavBar = nullptr;
	}
	NavBar = CreateWidget<UTldmNavBar>(this, UTldmNavBar::StaticClass());
	if (NavBar)
	{
		NavBar->InitScreen(this);
		NavBar->AddToViewport(NavBarZOrder); // above every page
		NavBar->SetActiveScreen(CurrentScreen ? CurrentScreenId : ETldmScreen::Splash);
	}
}

ETldmTransition ATldmPlayerController::PickTransition(ETldmScreen From, ETldmScreen To) const
{
	auto Depth = [](ETldmScreen Screen)
	{
		switch (Screen)
		{
		case ETldmScreen::Splash: return 0;
		case ETldmScreen::Detail: return 2;
		case ETldmScreen::AR:     return 3;
		default:                  return 1; // Home, Collection, About
		}
	};
	// The 3D scene behind the AR page changes instantly, so a slide would look torn: fade instead.
	if (From == ETldmScreen::AR || To == ETldmScreen::AR || From == ETldmScreen::Splash)
	{
		return ETldmTransition::Fade;
	}
	const int32 A = Depth(From);
	const int32 B = Depth(To);
	if (B > A) { return ETldmTransition::SlideForward; }
	if (B < A) { return ETldmTransition::SlideBack; }
	// Tab pages lie side by side in the order of the tab bar, and the whole row moves.
	const int32 TabA = UTldmNavBar::TabIndexOf(From);
	const int32 TabB = UTldmNavBar::TabIndexOf(To);
	if (TabA != INDEX_NONE && TabB != INDEX_NONE && TabA != TabB)
	{
		return TabB > TabA ? ETldmTransition::PushForward : ETldmTransition::PushBack;
	}
	return ETldmTransition::Rise;
}

// ---------------------------------------------------------------------------
// Data
// ---------------------------------------------------------------------------

UTldmGameInstance* ATldmPlayerController::GetTldmGameInstance() const
{
	return Cast<UTldmGameInstance>(GetGameInstance());
}

const FTldmExhibit* ATldmPlayerController::GetSelectedExhibit() const
{
	const UTldmGameInstance* GI = GetTldmGameInstance();
	return GI ? GI->GetExhibit(SelectedIndex) : nullptr;
}

UTldmProgressSubsystem* ATldmPlayerController::GetProgress() const
{
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetSubsystem<UTldmProgressSubsystem>() : nullptr;
}

const FTldmSkin* ATldmPlayerController::GetSelectedSkin() const
{
	const UTldmProgressSubsystem* Progress = GetProgress();
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	return Progress && Exhibit ? Progress->GetSelectedSkin(Exhibit->Id) : nullptr;
}

void ATldmPlayerController::SelectSkin(const FString& SkinId)
{
	UTldmProgressSubsystem* Progress = GetProgress();
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	if (!Progress || !Exhibit || !Progress->SelectSkin(Exhibit->Id, SkinId))
	{
		return;
	}
	if (Studio && CurrentScreenId == ETldmScreen::Detail)
	{
		Studio->ShowExhibit(*Exhibit, Progress->GetSelectedSkin(Exhibit->Id));
	}
	if (PlacedExhibit)
	{
		// Rebuild the placed model in the new colours. Size, turn and position stay as they are.
		PlacedExhibit->Build(*Exhibit, false, Progress->GetSelectedSkin(Exhibit->Id));
		ApplyHotspotMode();
	}
}

void ATldmPlayerController::AnnounceNewSkins(const FTldmPointsResult& Result)
{
	if (Result.NewSkins.Num() == 0)
	{
		return;
	}
	if (UTldmGameInstance* GI = GetTldmGameInstance())
	{
		GI->PlaySound(ETldmSound::Unlock);
	}
	NewSkin = Result.NewSkins.Last();
	ShowToast(FString::Printf(TEXT("%s skin unlocked"), *NewSkin.Name));
}

FTldmPointsResult ATldmPlayerController::AnswerQuiz(int32 HotspotIndex, int32 Choice, bool& bOutCorrect)
{
	bOutCorrect = false;
	UTldmProgressSubsystem* Progress = GetProgress();
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	if (!Progress || !Exhibit || !Exhibit->Hotspots.IsValidIndex(HotspotIndex) || !Exhibit->Hotspots[HotspotIndex].Quiz.IsValid())
	{
		return FTldmPointsResult();
	}
	bOutCorrect = (Choice == Exhibit->Hotspots[HotspotIndex].Quiz.Answer);
	const FTldmPointsResult Result = Progress->RecordAnswer(*Exhibit, HotspotIndex, bOutCorrect);
	if (UTldmGameInstance* GI = GetTldmGameInstance())
	{
		GI->PlaySound(bOutCorrect ? ETldmSound::Success : ETldmSound::Failure);
	}
	if (Mode == ETldmARMode::Discover && HotspotIndex == GetDiscoverTarget())
	{
		RoundCorrect += bOutCorrect ? 1 : 0;
		RoundPoints += Result.PointsAwarded;
	}
	AnnounceNewSkins(Result);
	return Result;
}

int32 ATldmPlayerController::GetReadCount() const
{
	const UTldmProgressSubsystem* Progress = GetProgress();
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	return Progress && Exhibit ? Progress->GetReadCount(Exhibit->Id) : 0;
}

// ---------------------------------------------------------------------------
// Level 2 round
// ---------------------------------------------------------------------------

int32 ATldmPlayerController::GetDiscoverTarget() const
{
	const bool bActive = DiscoverStage == ETldmDiscoverStage::Finding || DiscoverStage == ETldmDiscoverStage::Answering;
	return bActive && DiscoverOrder.IsValidIndex(DiscoverStep) ? DiscoverOrder[DiscoverStep] : INDEX_NONE;
}

void ATldmPlayerController::StartDiscoverRound()
{
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	DiscoverOrder.Reset();
	if (Exhibit)
	{
		for (int32 i = 0; i < Exhibit->Hotspots.Num(); ++i)
		{
			DiscoverOrder.Add(i);
		}
	}
	// Random order every round, so the visitor has to remember the part, not the sequence.
	for (int32 i = DiscoverOrder.Num() - 1; i > 0; --i)
	{
		DiscoverOrder.Swap(i, FMath::RandRange(0, i));
	}
	DiscoverStep = 0;
	RoundFound = 0;
	RoundCorrect = 0;
	RoundPoints = 0;
	bLastFindCorrect = false;
	LastFindAward = 0;
	NewSkin = FTldmSkin();
	DiscoverMisses = 0;
	DiscoverTip.Reset();
	DiscoverStage = DiscoverOrder.Num() > 0 ? ETldmDiscoverStage::Finding : ETldmDiscoverStage::Finished;
	ClearHotspot();
	ApplyHotspotMode();
	NotifyARScreen();
}

void ATldmPlayerController::NextDiscoverTarget()
{
	if (DiscoverStage != ETldmDiscoverStage::Finding && DiscoverStage != ETldmDiscoverStage::Answering)
	{
		return;
	}
	// Change the stage before closing the card, so ClearHotspot does not call back in here.
	++DiscoverStep;
	DiscoverMisses = 0;
	DiscoverTip.Reset();
	const bool bDone = DiscoverStep >= DiscoverOrder.Num();
	DiscoverStage = bDone ? ETldmDiscoverStage::Finished : ETldmDiscoverStage::Finding;
	ClearHotspot();
	ApplyHotspotMode();
	if (bDone && Mode == ETldmARMode::Discover)
	{
		if (UTldmGameInstance* GI = GetTldmGameInstance())
		{
			GI->PlaySound(ETldmSound::Unlock);
		}
	}
	NotifyARScreen();
}

void ATldmPlayerController::HandleDiscoverTap(const FVector2D& ScreenPos)
{
	if (DiscoverStage != ETldmDiscoverStage::Finding)
	{
		return; // before a round, during a question and after a round, the panel has the buttons
	}
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	UTldmProgressSubsystem* Progress = GetProgress();
	const int32 Target = GetDiscoverTarget();
	if (!Exhibit || !Progress || !Exhibit->Hotspots.IsValidIndex(Target))
	{
		return;
	}
	// Pins are hidden, so use the wider net: the nearest part to the finger is the visitor's answer.
	const int32 Tapped = PlacedExhibit->FindHotspotAtScreen(this, ScreenPos, GetViewportWidth() * DiscoverRadiusFraction, true);
	if (Tapped == INDEX_NONE)
	{
		ShowToast(FString::Printf(TEXT("Tap a part of the %s."), Exhibit->GetWord()));
		return;
	}

	if (Tapped != Target)
	{
		// No penalty: the visitor gets a tip and tries again. Tips grow more precise with each miss.
		++DiscoverMisses;
		DiscoverTip = MakeDiscoverTip(*Exhibit, Target, Tapped, DiscoverMisses);
		if (DiscoverMisses >= TipsBeforeShowing)
		{
			// Third miss: show the gold pin on the right part, so nobody stays stuck.
			PlacedExhibit->SetHotspotRevealed(Target, true);
		}
		if (UTldmARScreen* ARScreen = GetARScreen())
		{
			ARScreen->ShowMiss(ScreenPos);
		}
		if (UTldmGameInstance* GI = GetTldmGameInstance())
		{
			GI->PlaySound(ETldmSound::Failure);
		}
		NotifyARScreen();
		return;
	}

	// Found. Only a find on the first try earns the find points; later finds earn none, and lose none.
	bLastFindCorrect = (DiscoverMisses == 0);
	const FTldmPointsResult Result = Progress->RecordFind(*Exhibit, Target, bLastFindCorrect);
	LastFindAward = Result.PointsAwarded;
	RoundFound += bLastFindCorrect ? 1 : 0;
	RoundPoints += Result.PointsAwarded;
	if (UTldmGameInstance* GI = GetTldmGameInstance())
	{
		GI->PlaySound(ETldmSound::Reveal);
	}
	DiscoverStage = ETldmDiscoverStage::Answering;
	ApplyHotspotMode();
	PlacedExhibit->PlayPartAnimation(Exhibit->Hotspots[Target].Animation);
	SelectHotspot(Target);
	AnnounceNewSkins(Result);
}

FString ATldmPlayerController::MakeDiscoverTip(const FTldmExhibit& Exhibit, int32 Target, int32 Tapped, int32 Misses) const
{
	const FTldmHotspot& Goal = Exhibit.Hotspots[Target];
	if (Misses >= TipsBeforeShowing)
	{
		return FString::Printf(TEXT("The gold pin now marks the %s. Tap it."), *Goal.Title);
	}
	if (Misses == 1)
	{
		// First tip: the general area, from where the part sits among all the parts.
		const float GoalX = static_cast<float>(Goal.Offset.X);
		const float GoalZ = static_cast<float>(Goal.Offset.Z);
		float MinX = GoalX, MaxX = GoalX, MinZ = GoalZ, MaxZ = GoalZ;
		for (const FTldmHotspot& Spot : Exhibit.Hotspots)
		{
			MinX = FMath::Min(MinX, static_cast<float>(Spot.Offset.X));
			MaxX = FMath::Max(MaxX, static_cast<float>(Spot.Offset.X));
			MinZ = FMath::Min(MinZ, static_cast<float>(Spot.Offset.Z));
			MaxZ = FMath::Max(MaxZ, static_cast<float>(Spot.Offset.Z));
		}
		const float AlongX = (MaxX > MinX) ? (GoalX - MinX) / (MaxX - MinX) : 0.5f;
		const float AlongZ = (MaxZ > MinZ) ? (GoalZ - MinZ) / (MaxZ - MinZ) : 0.5f;
		const TCHAR* Area = TEXT("Look near the middle.");
		if (AlongZ > 0.75f) { Area = TEXT("Look high up."); }
		else if (AlongX > 0.66f) { Area = Exhibit.IsShip() ? TEXT("Look nearer the front.") : TEXT("Look nearer the nose."); }
		else if (AlongX < 0.33f) { Area = Exhibit.IsShip() ? TEXT("Look nearer the back.") : TEXT("Look nearer the tail."); }
		return FString::Printf(TEXT("Not there. %s"), Area);
	}
	// Second tip: which way to look from the part just tapped.
	const FVector Between = Goal.Offset - (Exhibit.Hotspots.IsValidIndex(Tapped) ? Exhibit.Hotspots[Tapped].Offset : FVector::ZeroVector);
	const FVector Size = Between.GetAbs();
	FString Way;
	if (Size.Z >= Size.X && Size.Z >= Size.Y)
	{
		Way = Between.Z > 0.0 ? TEXT("higher up") : TEXT("lower down");
	}
	else if (Size.X >= Size.Y)
	{
		Way = Between.X > 0.0 ? (Exhibit.IsShip() ? TEXT("further to the front") : TEXT("further to the nose"))
			: (Exhibit.IsShip() ? TEXT("further to the back") : TEXT("further to the tail"));
	}
	else
	{
		Way = Between.Y > 0.0 ? TEXT("on its right side") : TEXT("on its left side");
	}
	return FString::Printf(TEXT("Not there. Look %s."), *Way);
}

bool ATldmPlayerController::HasMission() const
{
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	return Exhibit && Exhibit->Mission.IsValid();
}

void ATldmPlayerController::StartMission()
{
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	if (!PlacedExhibit || !Exhibit || !Exhibit->Mission.IsValid())
	{
		return;
	}
	if (Mode != ETldmARMode::Operate)
	{
		SetMode(ETldmARMode::Operate);
	}
	LastMissionAward = 0;
	NewSkin = FTldmSkin();
	MissionRun.Start(PlacedExhibit, Exhibit->Mission);
	FitMissionView(Exhibit->Mission);
	NotifyARScreen();
}

void ATldmPlayerController::StopMission()
{
	MissionRun.Abort();
	RestoreMissionView();
	NotifyARScreen();
}

void ATldmPlayerController::TickMission(float DeltaTime)
{
	if (!MissionRun.IsRunning())
	{
		return;
	}
	UTldmGameInstance* GI = GetTldmGameInstance();
	switch (MissionRun.Tick(DeltaTime))
	{
	case ETldmMissionEvent::StepDone:
		if (GI) { GI->PlaySound(ETldmSound::Success); }
		break;
	case ETldmMissionEvent::Succeeded:
	{
		if (GI) { GI->PlaySound(ETldmSound::Success); }
		const FTldmExhibit* Exhibit = GetSelectedExhibit();
		if (UTldmProgressSubsystem* Progress = GetProgress(); Progress && Exhibit)
		{
			const FTldmPointsResult Result = Progress->RecordMission(Exhibit->Id, MissionRun.GetScore());
			LastMissionAward = Result.PointsAwarded;
			AnnounceNewSkins(Result);
		}
		RestoreMissionView();
		NotifyARScreen();
		break;
	}
	case ETldmMissionEvent::Failed:
		if (GI) { GI->PlaySound(ETldmSound::Failure); }
		RestoreMissionView();
		NotifyARScreen();
		break;
	default:
		break;
	}
}

// ---------------------------------------------------------------------------
// Mission zoom
// ---------------------------------------------------------------------------

FBox2D ATldmPlayerController::GetMissionClearRect() const
{
	int32 SizeX = 0;
	int32 SizeY = 0;
	GetViewportSize(SizeX, SizeY);
	const float Scale = UWidgetLayoutLibrary::GetViewportScale(this);
	const FMargin Insets = UTldmARScreen::GetMissionClearInsets();
	FBox2D Rect(FVector2D(Insets.Left * Scale, Insets.Top * Scale), FVector2D(SizeX - Insets.Right * Scale, SizeY - Insets.Bottom * Scale));
	if (Rect.Max.X - Rect.Min.X < SizeX * 0.5f || Rect.Max.Y - Rect.Min.Y < SizeY * 0.25f)
	{
		// A very short screen: use the middle of the screen instead.
		Rect = FBox2D(FVector2D(SizeX * 0.05f, SizeY * 0.2f), FVector2D(SizeX * 0.95f, SizeY * 0.7f));
	}
	return Rect;
}

void ATldmPlayerController::FitMissionView(const FTldmMission& Mission)
{
	if (!PlacedExhibit)
	{
		return;
	}
	// Settle any zoom still running, so the fit starts from where the view would end up.
	if (bScaleAnimating)
	{
		PlacedExhibit->SetUserScale(ScaleTarget);
		bScaleAnimating = false;
	}
	bCameraRestoring = false;
	if (!bMissionViewChanged)
	{
		PreMissionScale = PlacedExhibit->GetUserScale();
		bMissionViewChanged = true;
	}

	// Points that must be on screen, in model space: the vehicle at the start and every marker.
	MissionFitPoints.Reset();
	const float Lift = PlacedExhibit->GetModelLift();
	MissionFitPoints.Add(FVector(0.f, 0.f, Lift));
	MissionFitPoints.Add(FVector(0.f, 0.f, Lift + 20.f));
	for (const FTldmMissionStep& Step : Mission.Steps)
	{
		if (Step.Type.Equals(TEXT("TakeOff"), ESearchCase::IgnoreCase))
		{
			continue; // no marker
		}
		const float X = static_cast<float>(Step.Location.X);
		const float Y = static_cast<float>(Step.Location.Y);
		const float Pad = FMath::Clamp(Step.Radius, 8.f, 25.f);
		const bool bAerial = Step.Type.Equals(TEXT("Reach"), ESearchCase::IgnoreCase) && Step.MinAltitude > 0.f;
		const float MarkerZ = Step.Location.Z > 0.0 ? static_cast<float>(Step.Location.Z) : DefaultMarkerAltitude;
		const float HoopRadius = FMath::Max(6.f, Step.Radius * 0.6f);
		const float Top = bAerial ? MarkerZ + HoopRadius : 14.f;
		MissionFitPoints.Add(FVector(X, Y, Top));
		// Points all round, because the scene can be turned any way and four of them would miss the widest part.
		for (int32 i = 0; i < 12; ++i)
		{
			const float Angle = 2.f * PI * i / 12.f;
			const FVector Around(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			MissionFitPoints.Add(FVector(X, Y, 0.f) + Around * Pad);
			if (bAerial)
			{
				MissionFitPoints.Add(FVector(X, Y, MarkerZ) + Around * HoopRadius); // the hoop stands up, so its sides count too
			}
		}
	}

	if (bCameraOn)
	{
		// The phone cannot be moved for the visitor, so the model shrinks around its base instead.
		float Fit = PlacedExhibit->GetUserScale();
		const bool bAllFit = PlacedExhibit->FitPointsToScreen(MissionFitPoints, GetMissionClearRect(), Fit);
		if (Fit < PlacedExhibit->GetUserScale() - 0.01f)
		{
			ScaleTarget = Fit;
			bScaleAnimating = true;
		}
		if (!bAllFit)
		{
			ShowToast(TEXT("Step back to see every marker."));
		}
	}
	else
	{
		// The virtual camera moves back a little each frame until everything fits (TickMissionView).
		CameraPullBack = FMath::Max(CameraPullBack, FollowBack);
		bCameraFitting = true;
	}
}

void ATldmPlayerController::RestoreMissionView()
{
	bCameraFitting = false;
	if (!bMissionViewChanged)
	{
		return;
	}
	bMissionViewChanged = false;
	if (PlacedExhibit)
	{
		// The closer view may not reach where the vehicle was driven, so it drives back to its start point.
		PlacedExhibit->ReturnToStart();
	}
	if (PlacedExhibit && !FMath::IsNearlyEqual(PlacedExhibit->GetUserScale(), PreMissionScale, 0.01f))
	{
		ScaleTarget = PreMissionScale;
		bScaleAnimating = true;
	}
	bCameraRestoring = CameraPullBack > 0.f;
}

void ATldmPlayerController::ClearMissionView()
{
	bMissionViewChanged = false;
	bScaleAnimating = false;
	bCameraFitting = false;
	bCameraRestoring = false;
	MissionFitPoints.Reset();
	CameraPullBack = 0.f;
	FollowBack = 0.f;
	FollowSide = 0.f;
	bFollowSettled = false;
	ApplyVirtualView();
}

void ATldmPlayerController::TickMissionView(float DeltaTime)
{
	// A panel at the bottom pushes the vehicle up: the camera looks down until it is in the middle of what is left.
	float TiltTarget = 0.f;
	float TanX = 0.f;
	float TanY = 0.f;
	if (!bCameraOn)
	{
		int32 SizeX = 0;
		int32 SizeY = 0;
		GetViewportSize(SizeX, SizeY);
		if (SizeX > 0 && SizeY > 0)
		{
			// The projection gives the height of the picture, whichever side the field of view is measured on.
			FVector Up;
			FVector Down;
			FVector Unused;
			if (DeprojectScreenPositionToWorld(SizeX * 0.5f, 0.f, Unused, Up)
				&& DeprojectScreenPositionToWorld(SizeX * 0.5f, static_cast<float>(SizeY), Unused, Down))
			{
				TanY = FMath::Tan(0.5f * FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(Up, Down)), -1.f, 1.f)));
				TanX = TanY * SizeX / SizeY;
			}
		}
		const float Rise = VehicleRestY - 0.5f * (CoveredTop + 1.f - CoveredBottom);
		if (Rise > 0.f)
		{
			const float FullAngle = FMath::RadiansToDegrees(2.f * FMath::Atan(TanY));
			TiltTarget = FMath::Min(Rise * FullAngle, MaxViewTilt);
		}
	}
	ViewTilt = FMath::IsNearlyEqual(ViewTilt, TiltTarget, 0.02f) ? TiltTarget : FMath::FInterpTo(ViewTilt, TiltTarget, DeltaTime, 6.f);

	// After a mission the vehicle first drives back to its start point in the wider view,
	// so it stays visible; only then does the view return.
	const bool bWaitForVehicle = PlacedExhibit && PlacedExhibit->IsReturningToStart() && !bCameraFitting;
	if (bScaleAnimating && PlacedExhibit && !bWaitForVehicle)
	{
		const float Next = FMath::FInterpTo(PlacedExhibit->GetUserScale(), ScaleTarget, DeltaTime, MissionZoomSpeed);
		const bool bDone = FMath::IsNearlyEqual(Next, ScaleTarget, 0.002f);
		PlacedExhibit->SetUserScale(bDone ? ScaleTarget : Next);
		bScaleAnimating = !bDone;
	}

	if (bCameraFitting && FMath::IsNearlyEqual(ViewTilt, TiltTarget, 0.1f)) // the tilt moves the markers too, so it settles first
	{
		const float MaxBack = MaxCameraPullBack * (PlacedExhibit ? FMath::Max(1.f, PlacedExhibit->GetUserScale()) : 1.f); // a larger scene needs more
		if (!PlacedExhibit || CameraPullBack >= MaxBack || PlacedExhibit->ArePointsOnScreen(MissionFitPoints, GetMissionClearRect()))
		{
			bCameraFitting = false;
		}
		else
		{
			// Starts gently and speeds up, so short moves look smooth and long ones stay quick.
			CameraPullBack = FMath::Min(CameraPullBack + (CameraPullSpeed + 2.f * CameraPullBack) * DeltaTime, MaxBack);
		}
	}
	else if (bCameraRestoring && !bWaitForVehicle)
	{
		CameraPullBack = FMath::FInterpTo(CameraPullBack, 0.f, DeltaTime, 4.f);
		if (CameraPullBack < 0.5f)
		{
			CameraPullBack = 0.f;
			bCameraRestoring = false;
		}
	}
	TickFollow(DeltaTime, TanX, TanY);
	ApplyVirtualView();
}

void ATldmPlayerController::TickFollow(float DeltaTime, float TanX, float TanY)
{
	if (bCameraOn || !VirtualStage || !PlacedExhibit || TanX <= 0.f || TanY <= 0.f)
	{
		FollowBack = 0.f;
		FollowSide = 0.f;
		bFollowSettled = false;
		return;
	}
	TArray<FVector> Points;
	PlacedExhibit->GetOutline(Points);
	if (Points.Num() == 0)
	{
		return;
	}
	const bool bDriving = Mode == ETldmARMode::Operate;
	const FTransform ToWorld = PlacedExhibit->GetModelTransform();
	const FTransform Camera = GetVirtualCamera();
	// Moving back follows the stage's own line of sight. When the camera looks further down, that is a little upwards on screen.
	const float Along = FMath::Cos(FMath::DegreesToRadians(ViewTilt));
	const float Upward = FMath::Sin(FMath::DegreesToRadians(ViewTilt));
	const float HalfWidth = TanX * (bDriving ? DriveWidth : InspectWidth);
	const float ClearTop = TanY * (1.f - 2.f * FMath::Clamp(FMath::Max(CoveredTop, CoveredTip) + DriveTopRoom, 0.f, FreeDriveCover));
	const float ClearBottom = TanY * (1.f - 2.f * FMath::Clamp(CoveredBottom, 0.f, FreeDriveCover));
	// A visitor who pinches the model larger than normal wants to see it closer, so the camera then does not make up for it.
	// A mission sets its own view.
	const float Scale = FMath::Max(1.f, PlacedExhibit->GetUserScale());
	const float Zoom = bDriving && bMissionViewChanged ? 1.f : Scale;
	const float MaxBack = MaxCameraPullBack * Scale;
	const int32 HullPoints = Points.Num(); // the fence comes after these
	const FVector Middle = FBox(Points).GetCenter();

	// How far back and aside the camera must stand to hold all points.
	auto Fit = [&](float& OutBack, float& OutAside)
	{
		OutBack = 0.f;
		OutAside = 0.f;
		float RightMost = -MAX_flt;
		float LeftMost = MAX_flt;
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			// While driving, the camera holds the middle of an enlarged vehicle and as much around it as at normal size.
			const FVector World = bDriving ? ToWorld.TransformPosition(i < HullPoints ? Middle + (Points[i] - Middle) / Zoom : Points[i])
				: ToWorld.TransformPosition(Points[i]) / Zoom;
			const FVector P = Camera.InverseTransformPositionNoScale(World); // X ahead, Y right, Z up
			const float Ahead = static_cast<float>(P.X);
			const float Side = static_cast<float>(P.Y);
			const float Height = static_cast<float>(P.Z);
			RightMost = FMath::Max(RightMost, Side - HalfWidth * Ahead);
			LeftMost = FMath::Min(LeftMost, Side + HalfWidth * Ahead);
			if (bDriving)
			{
				const float TopGain = ClearTop * Along - Upward;
				if (TopGain > 0.02f)
				{
					OutBack = FMath::Max(OutBack, (Height - ClearTop * Ahead) / TopGain);
				}
				OutBack = FMath::Max(OutBack, (-Height - ClearBottom * Ahead) / FMath::Max(ClearBottom * Along + Upward, 0.02f));
			}
			else
			{
				// The scene turns around the start point, so the camera stays in line with it and only moves back.
				OutBack = FMath::Max(OutBack, (FMath::Abs(Side) - HalfWidth * Ahead) / (HalfWidth * Along));
			}
		}
		if (bDriving)
		{
			// Far enough back for the width of the vehicle, then only as far aside as it takes to hold both ends of it.
			OutBack = FMath::Max(OutBack, 0.5f * (RightMost - LeftMost) / (HalfWidth * Along));
			const float Reach = HalfWidth * Along * FMath::Max(FMath::Min(OutBack, MaxBack), CameraPullBack);
			const float From = RightMost - Reach;
			const float To = LeftMost + Reach;
			OutAside = From > To ? 0.5f * (From + To) : FMath::Clamp(0.f, From, To);
		}
		OutBack = FMath::Min(OutBack, MaxBack);
	};
	float Back = 0.f;
	float Aside = 0.f;
	Fit(Back, Aside);
	if (bDriving)
	{
		// At the edge of the driving area it makes room for the fence for a moment.
		const float Room = PlacedExhibit->AddBarrierPoints(Points);
		if (Room > 0.f)
		{
			float FenceBack = 0.f;
			float FenceAside = 0.f;
			Fit(FenceBack, FenceAside);
			Back = FMath::Lerp(Back, FenceBack, Room);
			Aside = FMath::Lerp(Aside, FenceAside, Room);
		}
	}
	FollowBack = bFollowSettled ? FMath::FInterpTo(FollowBack, Back, DeltaTime, FollowEase) : Back;
	FollowSide = bFollowSettled ? FMath::FInterpTo(FollowSide, Aside, DeltaTime, FollowEase) : Aside;
	bFollowSettled = true;
}

FTransform ATldmPlayerController::GetVirtualCamera() const
{
	const FTransform View = VirtualStage->GetViewpoint();
	FVector Location = View.GetLocation();
	// Lift: lowering the camera makes the model and its ground rise together on screen.
	// It starts partly lifted, so the vehicle stands clear of the controls. The full lift brings its base almost to the
	// middle of the screen, where the line of sight passes above the start point, so it does not rise behind the top panels.
	const FVector Forward = View.GetRotation().GetForwardVector();
	const FVector2D FlatForward(Forward.X, Forward.Y);
	const double FlatLength = FlatForward.SizeSquared();
	const double T = FlatLength > KINDA_SMALL_NUMBER ? -FVector2D::DotProduct(FVector2D(Location.X, Location.Y), FlatForward) / FlatLength : 0.0;
	const float SightHeight = FMath::Max(0.f, static_cast<float>(Location.Z + Forward.Z * T)); // height of the sight line above the start
	const float LiftShare = PlacedExhibit ? FMath::Clamp(PlacedExhibit->GetUserLift() / ModelMaxLift, 0.f, 1.f) : 0.f;
	const float Scale = PlacedExhibit ? PlacedExhibit->GetUserScale() : 1.f;
	// A bigger model is taller on screen, so it rises less, keeping its top below the panels.
	Location.Z -= SightHeight * FMath::Lerp(VirtualLiftRest, VirtualLiftReach, LiftShare) / FMath::Max(1.f, Scale);
	FRotator Look = View.Rotator();
	Look.Pitch -= ViewTilt;
	return FTransform(Look, Location);
}

void ATldmPlayerController::ApplyVirtualView()
{
	if (bCameraOn || !VirtualStage)
	{
		return;
	}
	const float Scale = PlacedExhibit ? PlacedExhibit->GetUserScale() : 1.f;
	const float Lift = PlacedExhibit ? PlacedExhibit->GetUserLift() : 0.f;
	const float Yaw = PlacedExhibit ? PlacedExhibit->GetUserYaw() : 0.f;
	const float PullBack = FMath::Max(CameraPullBack, FollowBack);
	const FVector Key(Scale, Lift, PullBack);
	if (Key.Equals(LastVirtualView, 0.001f) && FMath::IsNearlyEqual(Yaw, LastVirtualYaw, 0.001f) && ViewTilt == LastViewTilt
		&& FMath::IsNearlyEqual(FollowSide, LastFollowSide, 0.001f))
	{
		return;
	}
	LastVirtualView = Key;
	LastVirtualYaw = Yaw;
	LastViewTilt = ViewTilt;
	LastFollowSide = FollowSide;

	// The stage was built around the model's base at the origin, so scaling and turning it keeps the two in step.
	VirtualStage->SetActorScale3D(FVector(Scale));
	VirtualStage->SetTurn(Yaw);
	if (APawn* ViewPawn = GetPawn())
	{
		// Straight back along the stage's line of sight, so the framing only widens, and level to the side.
		const FTransform Camera = GetVirtualCamera();
		const FQuat View = VirtualStage->GetViewpoint().GetRotation();
		ViewPawn->SetActorLocationAndRotation(Camera.GetLocation() - View.GetForwardVector() * PullBack + View.GetRightVector() * FollowSide,
			Camera.GetRotation());
	}
}

void ATldmPlayerController::CheckExploreDone()
{
	UTldmProgressSubsystem* Progress = GetProgress();
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	if (!Progress || !Exhibit || Progress->GetReadCount(Exhibit->Id) < Exhibit->Hotspots.Num())
	{
		return;
	}
	if (Progress->MarkExploreDone(Exhibit->Id))
	{
		if (UTldmGameInstance* GI = GetTldmGameInstance())
		{
			GI->PlaySound(ETldmSound::Unlock);
		}
		bExploreJustDone = true; // the AR page shows its panel once the last card is closed
	}
}

void ATldmPlayerController::ApplyHotspotMode()
{
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	if (!PlacedExhibit || !Exhibit)
	{
		return;
	}
	// Level 1: every pin shows. Level 2: pins hide, and only the part just tapped is shown with its question.
	const bool bDiscover = (Mode == ETldmARMode::Discover);
	const bool bShowTarget = DiscoverStage == ETldmDiscoverStage::Answering
		|| (DiscoverStage == ETldmDiscoverStage::Finding && DiscoverMisses >= TipsBeforeShowing);
	const int32 Shown = (bDiscover && bShowTarget) ? GetDiscoverTarget() : INDEX_NONE;
	PlacedExhibit->SetDiscoveryMode(bDiscover);
	for (int32 i = 0; i < Exhibit->Hotspots.Num(); ++i)
	{
		PlacedExhibit->SetHotspotRevealed(i, i == Shown);
	}
}

// ---------------------------------------------------------------------------
// Navigation
// ---------------------------------------------------------------------------

void ATldmPlayerController::ShowScreen(ETldmScreen Screen, ETldmTransition Transition)
{
	if (Screen == ETldmScreen::About && CurrentScreenId != ETldmScreen::About)
	{
		AboutPage = ETldmAboutPage::Main;
	}
	if (Transition == ETldmTransition::Auto)
	{
		Transition = CurrentScreen ? PickTransition(CurrentScreenId, Screen) : ETldmTransition::None;
	}

	// Let the old page animate out while the new one animates in on top of it.
	OutgoingScreens.RemoveAll([](const TObjectPtr<UTldmScreen>& Old) { return !Old || !Old->IsInViewport(); });
	UTldmScreen* Leaving = CurrentScreen;
	const bool bPush = (Transition == ETldmTransition::PushForward || Transition == ETldmTransition::PushBack);
	if (CurrentScreen)
	{
		OutgoingScreens.Add(CurrentScreen);
		if (!bPush) // in a push, the new page moves the old one along
		{
			CurrentScreen->PlayExit(Transition);
		}
		CurrentScreen = nullptr;
	}

	TSubclassOf<UTldmScreen> ScreenClass;
	switch (Screen)
	{
	case ETldmScreen::Splash:     ScreenClass = UTldmSplashScreen::StaticClass(); break;
	case ETldmScreen::Home:       ScreenClass = UTldmHomeScreen::StaticClass(); break;
	case ETldmScreen::Collection: ScreenClass = UTldmCollectionScreen::StaticClass(); break;
	case ETldmScreen::Detail:     ScreenClass = UTldmDetailScreen::StaticClass(); break;
	case ETldmScreen::About:      ScreenClass = UTldmAboutScreen::StaticClass(); break;
	case ETldmScreen::AR:         ScreenClass = UTldmARScreen::StaticClass(); break;
	}
	CurrentScreenId = Screen;

	// The turntable only renders while a page shows it. Scene captures cost GPU time.
	if (Studio)
	{
		const UTldmGameInstance* GI = GetTldmGameInstance();
		const bool bNeedsPreview = (Screen == ETldmScreen::Detail);
		if (bNeedsPreview && GI && GI->GetExhibit(SelectedIndex))
		{
			const UTldmProgressSubsystem* Progress = GetProgress();
			const FTldmExhibit& PreviewExhibit = *GI->GetExhibit(SelectedIndex);
			Studio->ShowExhibit(PreviewExhibit, Progress ? Progress->GetSelectedSkin(PreviewExhibit.Id) : nullptr);
			Studio->SetAutoRotate(true);
		}
		Studio->SetCaptureEnabled(bNeedsPreview);
	}

	UTldmScreen* Widget = CreateWidget<UTldmScreen>(this, ScreenClass);
	if (Widget)
	{
		Widget->InitScreen(this);
		Widget->AddToViewport(++ScreenZOrder);
		if (bPush)
		{
			Widget->PlayPush(Leaving, Transition == ETldmTransition::PushForward);
		}
		else
		{
			Widget->PlayEnter(Transition);
		}
		CurrentScreen = Widget;
	}

	// Going back, the old page slides off the top and uncovers the new one, so it must be drawn above it.
	if (Leaving && Transition == ETldmTransition::SlideBack && Leaving->IsInViewport())
	{
		Leaving->RemoveFromParent();
		Leaving->AddToViewport(++ScreenZOrder);
	}

	if (NavBar)
	{
		NavBar->SetActiveScreen(Screen);
	}
}

void ATldmPlayerController::OpenExhibit(int32 Index)
{
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (GI && GI->GetExhibit(Index))
	{
		SelectedIndex = Index;
		DetailCameFrom = CurrentScreenId == ETldmScreen::Home ? ETldmScreen::Home : ETldmScreen::Collection;
		ShowScreen(ETldmScreen::Detail);
	}
}

void ATldmPlayerController::SelectExhibit(int32 Index)
{
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (GI && GI->GetExhibit(Index))
	{
		SelectedIndex = Index;
	}
}

void ATldmPlayerController::LaunchAR()
{
	// A returning visitor who already finished Level 1 starts straight in Discover. Every level stays open.
	const UTldmProgressSubsystem* Progress = GetProgress();
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	LaunchAR(Progress && Exhibit && Progress->IsExploreDone(Exhibit->Id) ? ETldmARMode::Discover : ETldmARMode::Explore);
}

void ATldmPlayerController::LaunchAR(ETldmARMode Level)
{
	Mode = Level;
	if (CurrentScreenId == ETldmScreen::Home)
	{
		DetailCameFrom = ETldmScreen::Home; // leaving AR leads to the exhibit page, and Back from there leads home
	}
	SelectedHotspot = INDEX_NONE;
	DiscoverStage = ETldmDiscoverStage::Idle;
	DiscoverOrder.Reset();
	bDriftPrompt = false;
	DriftSeconds = 0.f;
	DriftSnoozeUntil = 0.0;
	bExploreJustDone = false;
	NewSkin = FTldmSkin();
	LastMissionAward = 0;
	bCameraOn = false;
	ShowScreen(ETldmScreen::AR);
	// Start in the virtual scene: instant, works anywhere, no scanning needed.
	EnterVirtualScene();
	if (Mode == ETldmARMode::Explore)
	{
		ShowToast(TEXT("Drag to turn. Pinch to resize."));
	}
}

void ATldmPlayerController::ExitAR()
{
	MissionRun.Abort();
	DestroyPlacedExhibit();
	if (ARManager)
	{
		ARManager->StopSession();
	}
	if (VirtualStage)
	{
		VirtualStage->SetStageVisible(false);
	}
	if (ATldmARPawn* ARPawn = Cast<ATldmARPawn>(GetPawn()))
	{
		ARPawn->SetTrackedCamera(true);
		ARPawn->SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	bCameraOn = false;
	ShowScreen(ETldmScreen::Detail);
}

void ATldmPlayerController::OpenAboutPage(ETldmAboutPage Page)
{
	const bool bDeeper = Page != ETldmAboutPage::Main;
	AboutPage = Page;
	ShowScreen(ETldmScreen::About, bDeeper ? ETldmTransition::SlideForward : ETldmTransition::SlideBack);
}

void ATldmPlayerController::GoBack()
{
	switch (CurrentScreenId)
	{
	case ETldmScreen::AR:
		if (UTldmARScreen* ARScreen = GetARScreen(); ARScreen && ARScreen->CloseTopPanel())
		{
			break;
		}
		if (SelectedHotspot != INDEX_NONE)
		{
			ClearHotspot();
		}
		else if (Mode == ETldmARMode::Operate)
		{
			SetMode(ETldmARMode::Explore);
		}
		else
		{
			ExitAR();
		}
		break;
	case ETldmScreen::Detail:
		ShowScreen(DetailCameFrom);
		break;
	case ETldmScreen::About:
		if (AboutPage != ETldmAboutPage::Main)
		{
			OpenAboutPage(ETldmAboutPage::Main);
			break;
		}
		ShowScreen(ETldmScreen::Home);
		break;
	case ETldmScreen::Collection:
		ShowScreen(ETldmScreen::Home);
		break;
	case ETldmScreen::Home:
	case ETldmScreen::Splash:
		break;
	}
}

// ---------------------------------------------------------------------------
// Camera switch
// ---------------------------------------------------------------------------

void ATldmPlayerController::EnterVirtualScene()
{
	DestroyPlacedExhibit();
	if (ARManager)
	{
		ARManager->StopSession();
	}

	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	const ETldmModelKind Kind = Exhibit ? Exhibit->GetKind() : ETldmModelKind::Helicopter;
	if (VirtualStage)
	{
		VirtualStage->Build(Kind, VirtualModelYaw);
		VirtualStage->SetStageVisible(true);
	}
	if (ATldmARPawn* ARPawn = Cast<ATldmARPawn>(GetPawn()))
	{
		ARPawn->SetTrackedCamera(false);
		if (VirtualStage)
		{
			ARPawn->SetActorTransform(VirtualStage->GetViewpoint());
			LastVirtualView = FVector(-1.f); // the view was just reset, so the next tick applies scale and lift again
		}
	}

	// In the virtual scene the model is placed for the visitor, at the centre of the stage.
	PlacedExhibit = SpawnExhibit(FTransform(FRotator(0.f, VirtualModelYaw, 0.f), FVector::ZeroVector));
	if (PlacedExhibit)
	{
		PlacedExhibit->SetShadowVisible(false);
		PlacedExhibit->SetLiftWithScene(true); // the scene rises with the model, so it stays on the ground
	}
	NotifyARScreen();
}

void ATldmPlayerController::EnterCameraScene()
{
	DestroyPlacedExhibit();
	if (VirtualStage)
	{
		VirtualStage->SetStageVisible(false);
	}
	if (ATldmARPawn* ARPawn = Cast<ATldmARPawn>(GetPawn()))
	{
		ARPawn->SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		ARPawn->SetTrackedCamera(true);
	}
	if (ARManager)
	{
		ARManager->StartSession(); // Scanning starts straight away.
	}
	if (Mode == ETldmARMode::Operate)
	{
		// Nothing to drive until the model is placed.
		Mode = ETldmARMode::Explore;
	}
	NotifyARScreen();
}

void ATldmPlayerController::ToggleCamera()
{
	bCameraOn = !bCameraOn;
	bFollowSettled = false;
	ClearHotspot();
	if (bCameraOn)
	{
		EnterCameraScene();
	}
	else
	{
		EnterVirtualScene();
	}
}

void ATldmPlayerController::ResetView()
{
	if (Mode == ETldmARMode::Operate)
	{
		if (PlacedExhibit)
		{
			PlacedExhibit->CenterVehicle();
		}
		NotifyARScreen();
		return;
	}
	ClearHotspot();
	if (bCameraOn)
	{
		// Recover from drift or a bad placement in one tap (XR heuristic 3).
		DestroyPlacedExhibit();
	}
	else if (PlacedExhibit)
	{
		PlacedExhibit->ResetView();
	}
	NotifyARScreen();
}

// ---------------------------------------------------------------------------
// Modes, actions, hotspots
// ---------------------------------------------------------------------------

UTldmARScreen* ATldmPlayerController::GetARScreen() const
{
	return Cast<UTldmARScreen>(CurrentScreen);
}

void ATldmPlayerController::NotifyARScreen()
{
	if (UTldmARScreen* ARScreen = GetARScreen())
	{
		ARScreen->OnModeChanged();
	}
}

bool ATldmPlayerController::IsLevelUnlocked(ETldmARMode Level) const
{
	const UTldmProgressSubsystem* Progress = GetProgress();
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	return Progress && Exhibit ? Progress->IsLevelUnlocked(*Exhibit, Level) : true;
}

void ATldmPlayerController::SetMode(ETldmARMode NewMode)
{
	if (NewMode == ETldmARMode::Operate && !PlacedExhibit)
	{
		ShowToast(TEXT("Place it first, then tap Command."));
		return;
	}
	if (NewMode != ETldmARMode::Operate)
	{
		MissionRun.Abort(); // leaving Command ends the attempt
		RestoreMissionView();
		if (Mode == ETldmARMode::Operate && PlacedExhibit)
		{
			PlacedExhibit->ReturnToStart(); // free driving can end far from the start, out of the Explore view
		}
	}
	ClearHotspot();
	const ETldmARMode OldMode = Mode;
	Mode = NewMode;
	if (PlacedExhibit)
	{
		if (Mode == ETldmARMode::Operate)
		{
			PlacedExhibit->LevelUserRotation(); // the vehicle drives upright; the facing is kept
		}
		PlacedExhibit->SetSimulationActive(Mode == ETldmARMode::Operate);
	}
	bExploreJustDone = false;
	if (Mode == ETldmARMode::Discover && OldMode != ETldmARMode::Discover && DiscoverStage != ETldmDiscoverStage::Finding)
	{
		DiscoverStage = ETldmDiscoverStage::Idle; // the panel offers a fresh round, unless one is waiting
	}
	ApplyHotspotMode();
	NotifyARScreen();
}

void ATldmPlayerController::TriggerAction(ETldmAction Action)
{
	if (PlacedExhibit)
	{
		PlacedExhibit->TriggerAction(Action);
	}
}

void ATldmPlayerController::SelectHotspot(int32 Index)
{
	if (!PlacedExhibit || Index < 0 || Index >= PlacedExhibit->GetHotspotCount())
	{
		return;
	}
	SelectedHotspot = Index;
	if (UTldmARScreen* ARScreen = GetARScreen())
	{
		ARScreen->ShowHotspot(Index);
	}
}

void ATldmPlayerController::OpenHotspot(int32 Index)
{
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	if (!PlacedExhibit || !Exhibit || !Exhibit->Hotspots.IsValidIndex(Index))
	{
		return;
	}
	// Every open replays the part animation, so the visitor can watch it again.
	PlacedExhibit->PlayPartAnimation(Exhibit->Hotspots[Index].Animation);
	if (Mode == ETldmARMode::Explore)
	{
		UTldmProgressSubsystem* Progress = GetProgress();
		if (Progress && Progress->MarkHotspotRead(Exhibit->Id, Index))
		{
			if (UTldmGameInstance* GI = GetTldmGameInstance())
			{
				GI->PlaySound(ETldmSound::Reveal);
			}
		}
		CheckExploreDone();
	}
	SelectHotspot(Index);
}

void ATldmPlayerController::ClearHotspot()
{
	if (Mode == ETldmARMode::Discover && DiscoverStage == ETldmDiscoverStage::Answering)
	{
		NextDiscoverTarget(); // closing the card moves on; NextDiscoverTarget comes back here once the stage changed
		return;
	}
	SelectedHotspot = INDEX_NONE;
	if (UTldmARScreen* ARScreen = GetARScreen())
	{
		ARScreen->HideHotspot();
	}
}

void ATldmPlayerController::SetSimInput(float Throttle, float Rudder)
{
	if (PlacedExhibit)
	{
		PlacedExhibit->SetSimInput(Throttle, Rudder);
	}
}

void ATldmPlayerController::ShowToast(const FString& Message)
{
	ToastMessage = Message;
	ToastTime = GetWorld()->GetRealTimeSeconds();
}

bool ATldmPlayerController::GetActiveToast(FString& OutMessage) const
{
	if (GetWorld()->GetRealTimeSeconds() - ToastTime < ToastSeconds)
	{
		OutMessage = ToastMessage;
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------
// Tick and gestures
// ---------------------------------------------------------------------------

void ATldmPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (WasInputKeyJustPressed(EKeys::Android_Back) || WasInputKeyJustPressed(EKeys::Escape))
	{
		GoBack();
	}

	if (CurrentScreenId != ETldmScreen::AR)
	{
		return;
	}

	if (ARManager)
	{
		// The reticle only matters while there is something to place.
		ARManager->SetReticleWanted(bCameraOn && !PlacedExhibit);
	}
	if (PlacedExhibit)
	{
		// Level 1 shows every pin. Level 2 keeps them hidden (discovery mode), Command shows none.
		PlacedExhibit->SetHotspotsVisible(IsInspectMode());
	}

	HandleDesktopKeys(DeltaTime);
	TickDrift(DeltaTime);
	TickMission(DeltaTime);
	TickMissionView(DeltaTime);
}

float ATldmPlayerController::GetViewportWidth() const
{
	int32 SizeX = 0;
	int32 SizeY = 0;
	GetViewportSize(SizeX, SizeY);
	return static_cast<float>(FMath::Max(1, SizeX));
}

void ATldmPlayerController::HandleDesktopKeys(float DeltaTime)
{
#if PLATFORM_DESKTOP
	// Editor testing: Q / E twist, R / F lift. Mouse wheel resizes through the gesture layer.
	if (PlacedExhibit && IsInspectMode())
	{
		// Q / E turn left and right, like a mouse drag.
		const float TurnStep = 90.f * DeltaTime;
		if (IsInputKeyDown(EKeys::Q)) { TurnModel(-TurnStep); }
		if (IsInputKeyDown(EKeys::E)) { TurnModel(TurnStep); }
		if (IsInputKeyDown(EKeys::R)) { PlacedExhibit->SetUserLift(PlacedExhibit->GetUserLift() + 30.f * DeltaTime); }
		if (IsInputKeyDown(EKeys::F)) { PlacedExhibit->SetUserLift(PlacedExhibit->GetUserLift() - 30.f * DeltaTime); }
	}
#endif
}

void ATldmPlayerController::OnGestureTap(const FVector2D& ViewportPixels)
{
	if (CurrentScreenId == ETldmScreen::AR)
	{
		HandleTap(ViewportPixels);
	}
}

void ATldmPlayerController::TurnModel(float YawDegrees)
{
	if (!PlacedExhibit)
	{
		return;
	}
	auto IsVehicleOnScreen = [this]()
	{
		int32 SizeX = 0;
		int32 SizeY = 0;
		GetViewportSize(SizeX, SizeY);
		FVector2D At;
		return ProjectWorldLocationToScreen(PlacedExhibit->GetVehicleLocation(), At)
			&& At.X > 0.0 && At.Y > 0.0 && At.X < SizeX && At.Y < SizeY;
	};
	// Left and right only (Zaiki, 14 Dec): the model stays upright on its surface.
	// In Command the whole course turns around the start point, with the vehicle and the markers on it (Zaiki, 29 Dec).
	const float OldYaw = PlacedExhibit->GetUserYaw();
	const bool bHold = Mode == ETldmARMode::Operate && bCameraOn && IsVehicleOnScreen();
	PlacedExhibit->SetUserYaw(OldYaw + YawDegrees);
	if (bHold && !IsVehicleOnScreen())
	{
		PlacedExhibit->SetUserYaw(OldYaw); // nothing follows the vehicle in the camera view, so a turn must not throw it off the screen
	}
	if (MissionRun.IsRunning() && !bCameraOn)
	{
		bCameraFitting = true; // from this side the markers may need a wider view
	}
	ApplyVirtualView(); // the scene turns in the same frame, so the vehicle never slides against it
}

void ATldmPlayerController::OnGestureDrag(float DeltaX, float DeltaY)
{
	// Sideways drag turns the model left and right. Up and down movement is ignored.
	TurnModel(-DeltaX * DragDegreesPerScreen);
}

void ATldmPlayerController::OnGesturePinchStart()
{
	PinchLastAngle = 0.f;
	bPinchResizes = CanResize();
	if (bPinchResizes)
	{
		bScaleAnimating = false; // the visitor takes over the size
	}
	if (PlacedExhibit)
	{
		PinchStartScale = PlacedExhibit->GetUserScale();
		PinchStartLift = PlacedExhibit->GetUserLift();
	}
}

void ATldmPlayerController::OnGesturePinch(float ScaleRatio, float AngleDeltaDegrees, float LiftFraction)
{
	bPinchResizes = bPinchResizes && CanResize(); // a mission that starts ends it, also for after the mission
	if (PlacedExhibit && bPinchResizes)
	{
		PlacedExhibit->ResizeInPlace(PinchStartScale * ScaleRatio);
	}
	if (PlacedExhibit && IsInspectMode())
	{
		PlacedExhibit->SetUserLift(PinchStartLift + LiftFraction * LiftPerScreen);
	}
	if (PlacedExhibit)
	{
		// The twist also turns the model left and right. The layer reports the total since the pinch
		// started, so apply only the change since the last update.
		const float Twist = FMath::FindDeltaAngleDegrees(PinchLastAngle, AngleDeltaDegrees);
		PinchLastAngle = AngleDeltaDegrees;
		TurnModel(Twist);
	}
}

void ATldmPlayerController::OnGestureWheel(float Delta)
{
	if (PlacedExhibit && CanResize())
	{
		bScaleAnimating = false;
		PlacedExhibit->ResizeInPlace(PlacedExhibit->GetUserScale() * (Delta > 0.f ? 1.08f : 1.f / 1.08f));
	}
}

void ATldmPlayerController::HandleTap(const FVector2D& ScreenPos)
{
	if (Mode == ETldmARMode::Operate)
	{
		return; // Operate is driven by the on-screen controls.
	}
	if (bCameraOn && !PlacedExhibit)
	{
		TryPlaceAt(ScreenPos);
		return;
	}
	if (!PlacedExhibit)
	{
		return;
	}
	if (Mode == ETldmARMode::Discover)
	{
		HandleDiscoverTap(ScreenPos);
		return;
	}

	// Level 1: tap a gold pin to read about that part.
	const UTldmARScreen* ARScreen = GetARScreen();
	const int32 Index = ARScreen ? ARScreen->FindPinAt(ScreenPos) : INDEX_NONE;
	if (Index == INDEX_NONE)
	{
		if (SelectedHotspot != INDEX_NONE)
		{
			ClearHotspot(); // Tap on empty space closes the card.
		}
		return;
	}
	OpenHotspot(Index);
}

bool ATldmPlayerController::TryPlaceAt(const FVector2D& ScreenPos)
{
	if (!ARManager)
	{
		return false;
	}
	FTransform Hit;
	FARTraceResult Result;
	if (ARManager->TraceScreen(ScreenPos, Hit, Result))
	{
		PlaceExhibit(Hit, &Result);
		return true;
	}
	// The finger missed a plane. Fall back to the reticle, since that is what the user was aiming at.
	if (ARManager->HasCenterHit())
	{
		PlaceExhibit(ARManager->GetCenterHitTransform(), &ARManager->GetCenterHitResult());
		return true;
	}
	ShowToast(TEXT("No surface there. Aim at a table or floor."));
	return false;
}

void ATldmPlayerController::PlaceAtRing()
{
	if (ARManager && ARManager->HasCenterHit())
	{
		PlaceExhibit(ARManager->GetCenterHitTransform(), &ARManager->GetCenterHitResult());
	}
}

ATldmExhibitActor* ATldmPlayerController::SpawnExhibit(const FTransform& Transform)
{
	const FTldmExhibit* Exhibit = GetSelectedExhibit();
	if (!Exhibit)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	ATldmExhibitActor* Actor = GetWorld()->SpawnActor<ATldmExhibitActor>(ATldmExhibitActor::StaticClass(), Transform, Params);
	if (Actor)
	{
		const UTldmProgressSubsystem* Progress = GetProgress();
		Actor->Build(*Exhibit, false, Progress ? Progress->GetSelectedSkin(Exhibit->Id) : nullptr);
		Actor->SetSimulationActive(Mode == ETldmARMode::Operate);
		PlacedExhibit = Actor; // so ApplyHotspotMode can see it straight away
		ApplyHotspotMode();
	}
	return Actor;
}

void ATldmPlayerController::PlaceExhibit(const FTransform& Hit, const FARTraceResult* Result)
{
	if (!ARManager)
	{
		return;
	}
	// Face the model three-quarters towards the user, which shows both the profile and the front.
	const FVector Location = Hit.GetLocation();
	FVector ToCamera = PlayerCameraManager ? PlayerCameraManager->GetCameraLocation() - Location : FVector::ForwardVector;
	ToCamera.Z = 0.f;
	const float Yaw = ToCamera.IsNearlyZero() ? 0.f : static_cast<float>(ToCamera.Rotation().Yaw) - 35.f;
	const FTransform Placement(FRotator(0.f, Yaw, 0.f), Location);

	if (!PlacedExhibit)
	{
		PlacedExhibit = SpawnExhibit(Placement);
		if (!PlacedExhibit)
		{
			return;
		}
		// The phone may be too close to show the whole vehicle, so it starts as large as fits between the sides of the screen.
		int32 SizeX = 0;
		int32 SizeY = 0;
		GetViewportSize(SizeX, SizeY);
		TArray<FVector> Outline;
		PlacedExhibit->GetOutline(Outline);
		float Fit = PlacedExhibit->GetUserScale();
		PlacedExhibit->FitPointsToScreen(Outline, FBox2D(FVector2D(SizeX * 0.04f, -SizeY), FVector2D(SizeX * 0.96f, SizeY * 2.f)), Fit);
		PlacedExhibit->SetUserScale(FMath::Max(Fit, SmallestPlacedScale));
	}
	else if (CurrentPin)
	{
		ARManager->RemovePin(CurrentPin);
		CurrentPin = nullptr;
	}
	CurrentPin = ARManager->PinComponent(PlacedExhibit->GetRootComponent(), Placement, Result);
	NotifyARScreen();
}

void ATldmPlayerController::DestroyPlacedExhibit()
{
	MissionRun.Abort();
	ClearMissionView();
	SelectedHotspot = INDEX_NONE;
	if (ARManager && CurrentPin)
	{
		ARManager->RemovePin(CurrentPin);
	}
	CurrentPin = nullptr;
	if (PlacedExhibit)
	{
		PlacedExhibit->Destroy();
		PlacedExhibit = nullptr;
	}
}

// ---------------------------------------------------------------------------
// Drift prompt
// ---------------------------------------------------------------------------

void ATldmPlayerController::TickDrift(float DeltaTime)
{
	if (!bCameraOn || !PlacedExhibit || !ARManager)
	{
		bDriftPrompt = false;
		DriftSeconds = 0.f;
		return;
	}

	// Drifted means: the anchor is far from any tracked surface, ARCore lost the anchor,
	// or the model has left the camera view. The anchor ignores lift, so lifting never counts.
	const FVector Anchor = PlacedExhibit->GetActorLocation();
	bool bDrifted = !ARManager->IsNearTrackedSurface(Anchor, DriftDistance);
	if (CurrentPin && CurrentPin->GetTrackingState() != EARTrackingState::Tracking)
	{
		bDrifted = true;
	}
	int32 SizeX = 0;
	int32 SizeY = 0;
	GetViewportSize(SizeX, SizeY);
	FVector2D Screen;
	const bool bProjected = ProjectWorldLocationToScreen(Anchor, Screen, false);
	const float MarginX = SizeX * OffScreenMargin;
	const float MarginY = SizeY * OffScreenMargin;
	if (!bProjected || Screen.X < -MarginX || Screen.Y < -MarginY || Screen.X > SizeX + MarginX || Screen.Y > SizeY + MarginY)
	{
		bDrifted = true;
	}

	if (bDrifted)
	{
		DriftSeconds += DeltaTime;
		CalmSeconds = 0.f;
		if (!bDriftPrompt && DriftSeconds >= DriftPromptSeconds && GetWorld()->GetRealTimeSeconds() >= DriftSnoozeUntil)
		{
			bDriftPrompt = true; // the visitor decides; the app never resets on its own
		}
	}
	else
	{
		DriftSeconds = 0.f;
		CalmSeconds += DeltaTime;
		if (bDriftPrompt && CalmSeconds >= DriftCalmSeconds)
		{
			bDriftPrompt = false; // back in place, so the question no longer applies
		}
	}
}

void ATldmPlayerController::AcceptDriftReset()
{
	bDriftPrompt = false;
	DriftSeconds = 0.f;
	ResetView();
}

void ATldmPlayerController::DismissDriftPrompt()
{
	bDriftPrompt = false;
	DriftSeconds = 0.f;
	DriftSnoozeUntil = GetWorld()->GetRealTimeSeconds() + DriftSnoozeSeconds;
}
