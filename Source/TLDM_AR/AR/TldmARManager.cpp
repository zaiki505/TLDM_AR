#include "AR/TldmARManager.h"
#include "AR/TldmReticle.h"
#include "AR/TldmColors.h"
#include "ARBlueprintLibrary.h"
#include "ARSessionConfig.h"
#include "ARTrackable.h"
#include "ARPin.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Desktop preview: fake a short scan so the onboarding overlay can be tested too.
	constexpr float DesktopScanSeconds = 1.5f;
	constexpr float DesktopFloorRadius = 600.f;
	const FVector DesktopCameraLocation(-160.f, 0.f, 120.f);
	const FRotator DesktopCameraRotation(-32.f, 0.f, 0.f);
}

ATldmARManager::ATldmARManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // After the camera has its tracked pose for this frame.

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	DesktopFloor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DesktopFloor"));
	DesktopFloor->SetupAttachment(Root);
	DesktopFloor->SetStaticMesh(PlaneFinder.Object);
	DesktopFloor->SetRelativeScale3D(FVector(12.f, 12.f, 1.f));
	DesktopFloor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DesktopFloor->SetCastShadow(false);
	DesktopFloor->SetHiddenInGame(true);
}

void ATldmARManager::BeginPlay()
{
	Super::BeginPlay();

#if PLATFORM_DESKTOP
	bDesktopMode = true;
#else
	bDesktopMode = !UARBlueprintLibrary::IsSessionTypeSupported(EARSessionType::World);
#endif

	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* FloorMaterial = UMaterialInstanceDynamic::Create(Base, this);
		FloorMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor(120, 112, 100)));
		DesktopFloor->SetMaterial(0, FloorMaterial);
	}

	FActorSpawnParameters Params;
	Params.Owner = this;
	Reticle = GetWorld()->SpawnActor<ATldmReticle>(ATldmReticle::StaticClass(), FTransform::Identity, Params);
	if (Reticle)
	{
		Reticle->SetActorHiddenInGame(true);
	}
}

void ATldmARManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopSession();
	Super::EndPlay(EndPlayReason);
}

void ATldmARManager::StartSession()
{
	if (bActive)
	{
		return;
	}
	bActive = true;
	SessionTime = 0.f;
	bCenterHit = false;
	Tracking = ETldmTracking::Initializing;

	if (bDesktopMode)
	{
		DesktopFloor->SetHiddenInGame(false);
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				Pawn->SetActorLocationAndRotation(DesktopCameraLocation, DesktopCameraRotation);
			}
		}
		return;
	}

	// A config created in code uses the engine defaults: world tracking, gravity alignment,
	// horizontal and vertical plane detection, automatic camera passthrough.
	// No data asset is needed, which keeps the project free of binary config files.
	if (!SessionConfig)
	{
		SessionConfig = NewObject<UARSessionConfig>(this);
	}
	UARBlueprintLibrary::StartARSession(SessionConfig);
}

void ATldmARManager::StopSession()
{
	if (!bActive)
	{
		return;
	}
	bActive = false;
	bCenterHit = false;
	Tracking = ETldmTracking::NotStarted;

	if (Reticle)
	{
		Reticle->SetActorHiddenInGame(true);
	}
	if (bDesktopMode)
	{
		DesktopFloor->SetHiddenInGame(true);
		return;
	}
	UARBlueprintLibrary::StopARSession();
}

void ATldmARManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive)
	{
		return;
	}
	SessionTime += DeltaSeconds;

	FVector2D Center;
	FTransform Hit;
	FARTraceResult Result;
	bCenterHit = GetViewportCenter(Center) && TraceScreen(Center, Hit, Result);
	if (bCenterHit)
	{
		CenterHit = Hit;
		CenterResult = Result;
	}

	UpdateTracking(DeltaSeconds);
	UpdateReticle();
}

void ATldmARManager::UpdateTracking(float DeltaSeconds)
{
	if (bDesktopMode)
	{
		Tracking = (SessionTime < DesktopScanSeconds) ? ETldmTracking::Scanning : ETldmTracking::Locked;
		return;
	}

	const FARSessionStatus Status = UARBlueprintLibrary::GetARSessionStatus();
	if (Status.Status == EARSessionStatus::NotSupported || Status.Status == EARSessionStatus::FatalError
		|| Status.Status == EARSessionStatus::PermissionNotGranted || Status.Status == EARSessionStatus::UnsupportedConfiguration)
	{
		Tracking = ETldmTracking::Unsupported;
		return;
	}
	if (Status.Status != EARSessionStatus::Running)
	{
		Tracking = ETldmTracking::Initializing;
		return;
	}
	if (UARBlueprintLibrary::GetTrackingQuality() != EARTrackingQuality::OrientationAndPosition)
	{
		Tracking = ETldmTracking::Limited;
		return;
	}

	bool bAnyPlane = bCenterHit;
	if (!bAnyPlane)
	{
		for (UARTrackedGeometry* Geometry : UARBlueprintLibrary::GetAllGeometries())
		{
			if (Cast<UARPlaneGeometry>(Geometry) && Geometry->GetTrackingState() == EARTrackingState::Tracking)
			{
				bAnyPlane = true;
				break;
			}
		}
	}
	Tracking = bAnyPlane ? ETldmTracking::Locked : ETldmTracking::Scanning;
}

void ATldmARManager::UpdateReticle()
{
	if (!Reticle)
	{
		return;
	}
	const bool bShow = bReticleWanted && Tracking != ETldmTracking::Unsupported;
	Reticle->SetActorHiddenInGame(!bShow);
	if (!bShow)
	{
		return;
	}

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APlayerCameraManager* Cam = PC ? PC->PlayerCameraManager.Get() : nullptr;
	if (!Cam)
	{
		return;
	}

	if (bCenterHit)
	{
		// Sit just above the surface to avoid z-fighting with the floor.
		Reticle->SetActorLocationAndRotation(CenterHit.GetLocation() + FVector(0.f, 0.f, 0.3f), FRotator::ZeroRotator);
		Reticle->SetValid(true);
	}
	else
	{
		// Float 60 cm ahead of the phone so the user still sees where the app is looking.
		const FVector Ahead = Cam->GetCameraLocation() + Cam->GetCameraRotation().Vector() * 60.f;
		Reticle->SetActorLocationAndRotation(Ahead, FRotator::ZeroRotator);
		Reticle->SetValid(false);
	}
}

bool ATldmARManager::GetViewportCenter(FVector2D& OutCenter) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return false;
	}
	int32 SizeX = 0;
	int32 SizeY = 0;
	PC->GetViewportSize(SizeX, SizeY);
	if (SizeX <= 0 || SizeY <= 0)
	{
		return false;
	}
	OutCenter = FVector2D(SizeX * 0.5f, SizeY * 0.5f);
	return true;
}

bool ATldmARManager::TraceScreen(const FVector2D& ScreenPos, FTransform& OutHit, FARTraceResult& OutResult) const
{
	if (!bActive)
	{
		return false;
	}

	if (bDesktopMode)
	{
		if (Tracking != ETldmTracking::Locked)
		{
			return false;
		}
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		FVector Origin;
		FVector Direction;
		if (!PC || !PC->DeprojectScreenPositionToWorld(ScreenPos.X, ScreenPos.Y, Origin, Direction) || Direction.Z > -0.01f)
		{
			return false;
		}
		const double T = -Origin.Z / Direction.Z;
		const FVector Point = Origin + Direction * T;
		if (FVector2D(Point.X, Point.Y).Size() > DesktopFloorRadius)
		{
			return false;
		}
		OutHit = FTransform(Point);
		OutResult = FARTraceResult();
		return true;
	}

	// Plane extents and boundary polygon only: feature points are too noisy for placing a model.
	const TArray<FARTraceResult> Hits = UARBlueprintLibrary::LineTraceTrackedObjects(ScreenPos, false, false, true, true);
	for (const FARTraceResult& Hit : Hits)
	{
		const UARPlaneGeometry* Plane = Cast<UARPlaneGeometry>(Hit.GetTrackedGeometry());
		if (!Plane)
		{
			continue;
		}
		// Skip walls. Use the plane's own classification rather than the hit rotation:
		// the axis convention of an ARCore hit pose does not reliably map "up" to Unreal's +Z.
		if (Plane->GetOrientation() == EARPlaneOrientation::Vertical)
		{
			continue;
		}
		// Keep only the position. PlaceExhibit works out the facing from the camera.
		OutHit = FTransform(Hit.GetLocalToWorldTransform().GetLocation());
		OutResult = Hit;
		return true;
	}
	return false;
}

bool ATldmARManager::IsNearTrackedSurface(const FVector& WorldPoint, float MaxDistance) const
{
	if (!bActive || bDesktopMode)
	{
		return true;
	}
	for (UARTrackedGeometry* Geometry : UARBlueprintLibrary::GetAllGeometries())
	{
		UARPlaneGeometry* Plane = Cast<UARPlaneGeometry>(Geometry);
		if (!Plane || Plane->GetTrackingState() != EARTrackingState::Tracking || Plane->GetOrientation() == EARPlaneOrientation::Vertical)
		{
			continue;
		}
		// World space on purpose: the axis convention of an ARCore plane pose is not reliable (see TraceScreen).
		// Horizontal planes are level, so height is world Z, and the larger extent bounds the area loosely.
		const FTransform& PlaneToWorld = Plane->GetLocalToWorldTransform();
		const FVector Center = PlaneToWorld.TransformPosition(Plane->GetCenter());
		const FVector Extent = Plane->GetExtent() * PlaneToWorld.GetScale3D().GetAbsMax();
		const double Reach = FMath::Max(Extent.X, Extent.Y) + MaxDistance;
		if (FMath::Abs(WorldPoint.Z - Center.Z) <= MaxDistance && FVector2D::Distance(FVector2D(WorldPoint), FVector2D(Center)) <= Reach)
		{
			return true;
		}
	}
	return false;
}

UARPin* ATldmARManager::PinComponent(USceneComponent* Component, const FTransform& WorldTransform, const FARTraceResult* TraceResult)
{
	if (!Component)
	{
		return nullptr;
	}
	Component->SetWorldTransform(WorldTransform);
	if (bDesktopMode)
	{
		return nullptr;
	}
	// The pin keeps the component locked to the real surface as ARCore refines its map,
	// which is what removes drift when the user walks around the model.
	UARTrackedGeometry* Geometry = TraceResult ? TraceResult->GetTrackedGeometry() : nullptr;
	return UARBlueprintLibrary::PinComponent(Component, WorldTransform, Geometry, TEXT("TLDM_Exhibit"));
}

void ATldmARManager::RemovePin(UARPin* Pin)
{
	if (Pin && !bDesktopMode)
	{
		UARBlueprintLibrary::RemovePin(Pin);
	}
}
