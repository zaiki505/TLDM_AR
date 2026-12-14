#include "Core/TldmPlayerController.h"
#include "Core/TldmGameInstance.h"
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
#include "InputCoreTypes.h"

namespace
{
	/** Far above the page counter, which grows by one per page change. */
	constexpr int32 NavBarZOrder = 1000000;
}

namespace
{
	constexpr float HotspotRadiusFraction = 0.10f;  // of viewport width
	constexpr float DragDegreesPerScreen = 300.f;   // one full-width swipe
	constexpr float LiftPerScreen = 120.f;          // model-space cm for a full-height two-finger drag
	constexpr double ToastSeconds = 2.5;
	constexpr float SplashSeconds = 2.2f;
	constexpr float VirtualModelYaw = 150.f;        // three-quarter view towards the fixed camera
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
	// Between tabs, slide in the direction of the tab bar: a tab to the right slides in from the right.
	const int32 TabA = UTldmNavBar::TabIndexOf(From);
	const int32 TabB = UTldmNavBar::TabIndexOf(To);
	if (TabA != INDEX_NONE && TabB != INDEX_NONE && TabA != TabB)
	{
		return TabB > TabA ? ETldmTransition::SlideForward : ETldmTransition::SlideBack;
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

// ---------------------------------------------------------------------------
// Navigation
// ---------------------------------------------------------------------------

void ATldmPlayerController::ShowScreen(ETldmScreen Screen, ETldmTransition Transition)
{
	if (Transition == ETldmTransition::Auto)
	{
		Transition = CurrentScreen ? PickTransition(CurrentScreenId, Screen) : ETldmTransition::None;
	}

	// Let the old page animate out while the new one animates in on top of it.
	OutgoingScreens.RemoveAll([](const TObjectPtr<UTldmScreen>& Old) { return !Old || !Old->IsInViewport(); });
	UTldmScreen* Leaving = CurrentScreen;
	if (CurrentScreen)
	{
		OutgoingScreens.Add(CurrentScreen);
		CurrentScreen->PlayExit(Transition);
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
		const bool bNeedsPreview = (Screen == ETldmScreen::Home || Screen == ETldmScreen::Detail);
		const int32 PreviewIndex = (Screen == ETldmScreen::Home && GI) ? GI->GetFeaturedIndex() : SelectedIndex;
		if (bNeedsPreview && GI && GI->GetExhibit(PreviewIndex))
		{
			Studio->ShowExhibit(*GI->GetExhibit(PreviewIndex));
			Studio->SetAutoRotate(true);
		}
		Studio->SetCaptureEnabled(bNeedsPreview);
	}

	UTldmScreen* Widget = CreateWidget<UTldmScreen>(this, ScreenClass);
	if (Widget)
	{
		Widget->InitScreen(this);
		Widget->AddToViewport(++ScreenZOrder);
		Widget->PlayEnter(Transition);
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
		if (Transition == ETldmTransition::SlideForward || Transition == ETldmTransition::SlideBack)
		{
			NavBar->PulseMotionBlur(0.2f); // about half the slide: a quick smear, not a fog
		}
	}
}

void ATldmPlayerController::OpenExhibit(int32 Index)
{
	const UTldmGameInstance* GI = GetTldmGameInstance();
	if (GI && GI->GetExhibit(Index))
	{
		SelectedIndex = Index;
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
	Mode = ETldmARMode::Explore;
	SelectedHotspot = INDEX_NONE;
	bCameraOn = false;
	ShowScreen(ETldmScreen::AR);
	// Start in the virtual scene: instant, works anywhere, no scanning needed.
	EnterVirtualScene();
}

void ATldmPlayerController::ExitAR()
{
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

void ATldmPlayerController::GoBack()
{
	switch (CurrentScreenId)
	{
	case ETldmScreen::AR:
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
		ShowScreen(ETldmScreen::Collection);
		break;
	case ETldmScreen::Collection:
	case ETldmScreen::About:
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
		}
	}

	// In the virtual scene the model is placed for the visitor, at the centre of the stage.
	PlacedExhibit = SpawnExhibit(FTransform(FRotator(0.f, VirtualModelYaw, 0.f), FVector::ZeroVector));
	if (PlacedExhibit)
	{
		PlacedExhibit->SetBaseVisible(false);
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
		Mode = ETldmARMode::Explore; // Nothing to drive until the model is placed.
	}
	NotifyARScreen();
}

void ATldmPlayerController::ToggleCamera()
{
	bCameraOn = !bCameraOn;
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
		ShowToast(TEXT("Cleared. Aim at a surface and tap to place."));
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

void ATldmPlayerController::SetMode(ETldmARMode NewMode)
{
	if (NewMode == ETldmARMode::Operate && !PlacedExhibit)
	{
		ShowToast(TEXT("Place the model first, then tap Operate."));
		return;
	}
	ClearHotspot();
	Mode = NewMode;
	if (PlacedExhibit)
	{
		PlacedExhibit->SetSimulationActive(Mode == ETldmARMode::Operate);
	}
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
	PlacedExhibit->SetSelectedHotspot(Index);
	if (UTldmARScreen* ARScreen = GetARScreen())
	{
		ARScreen->ShowHotspot(Index);
	}
}

void ATldmPlayerController::ClearHotspot()
{
	SelectedHotspot = INDEX_NONE;
	if (PlacedExhibit)
	{
		PlacedExhibit->SetSelectedHotspot(INDEX_NONE);
	}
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

	if (DeltaTime > KINDA_SMALL_NUMBER)
	{
		SmoothedFPS = FMath::Lerp(SmoothedFPS, 1.f / DeltaTime, 0.05f);
	}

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
		PlacedExhibit->SetHotspotsVisible(Mode == ETldmARMode::Explore);
	}

	HandleDesktopKeys(DeltaTime);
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
	if (PlacedExhibit && Mode == ETldmARMode::Explore)
	{
		if (IsInputKeyDown(EKeys::Q)) { PlacedExhibit->SetUserYaw(PlacedExhibit->GetUserYaw() - 90.f * DeltaTime); }
		if (IsInputKeyDown(EKeys::E)) { PlacedExhibit->SetUserYaw(PlacedExhibit->GetUserYaw() + 90.f * DeltaTime); }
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

void ATldmPlayerController::OnGestureDrag(float DeltaFraction)
{
	if (PlacedExhibit && Mode == ETldmARMode::Explore)
	{
		PlacedExhibit->SetUserYaw(PlacedExhibit->GetUserYaw() - DeltaFraction * DragDegreesPerScreen);
	}
}

void ATldmPlayerController::OnGesturePinchStart()
{
	if (PlacedExhibit)
	{
		PinchStartScale = PlacedExhibit->GetUserScale();
		PinchStartYaw = PlacedExhibit->GetUserYaw();
		PinchStartLift = PlacedExhibit->GetUserLift();
	}
}

void ATldmPlayerController::OnGesturePinch(float ScaleRatio, float AngleDeltaDegrees, float LiftFraction)
{
	if (PlacedExhibit && Mode == ETldmARMode::Explore)
	{
		PlacedExhibit->SetUserScale(PinchStartScale * ScaleRatio);
		PlacedExhibit->SetUserYaw(PinchStartYaw + AngleDeltaDegrees);
		PlacedExhibit->SetUserLift(PinchStartLift + LiftFraction * LiftPerScreen);
	}
}

void ATldmPlayerController::OnGestureWheel(float Delta)
{
	if (PlacedExhibit && Mode == ETldmARMode::Explore)
	{
		PlacedExhibit->SetUserScale(PlacedExhibit->GetUserScale() * (Delta > 0.f ? 1.08f : 1.f / 1.08f));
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
	if (PlacedExhibit)
	{
		const int32 Index = PlacedExhibit->FindHotspotAtScreen(this, ScreenPos, GetViewportWidth() * HotspotRadiusFraction);
		if (Index != INDEX_NONE)
		{
			SelectHotspot(Index);
		}
		else if (SelectedHotspot != INDEX_NONE)
		{
			ClearHotspot(); // Tap on empty space closes the card.
		}
	}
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
	ShowToast(TEXT("No surface there. Aim the ring at a floor."));
	return false;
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
		Actor->Build(*Exhibit, false);
		Actor->SetSimulationActive(Mode == ETldmARMode::Operate);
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
