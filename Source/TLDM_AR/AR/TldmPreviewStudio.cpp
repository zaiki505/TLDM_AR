#include "AR/TldmPreviewStudio.h"
#include "AR/TldmExhibitActor.h"
#include "AR/TldmColors.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 RenderSize = 640;
	constexpr float AutoRotateSpeed = 14.f; // deg/s
	/** Unlit, so one even colour. It shows as about (83, 114, 154) on screen. */
	const FLinearColor BackdropColor(0.062f, 0.0885f, 0.15f);
}

ATldmPreviewStudio::ATldmPreviewStudio()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Root);
	Capture->FOVAngle = 2.f * FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(17.5f)) * ViewMargin)); // the model needs 35 degrees
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	// The engine darkens the corners by default. The backdrop must stay one even colour up to the edge of the card.
	Capture->PostProcessSettings.bOverride_VignetteIntensity = true;
	Capture->PostProcessSettings.VignetteIntensity = 0.f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Backdrop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Backdrop"));
	Backdrop->SetupAttachment(Root);
	Backdrop->SetStaticMesh(CubeFinder.Object);
	Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Backdrop->SetCastShadow(false);
}

void ATldmPreviewStudio::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	RenderTarget = NewObject<UTextureRenderTarget2D>(this);
	RenderTarget->ClearColor = TldmColors::Navy();
	RenderTarget->InitCustomFormat(RenderSize, RenderSize, PF_B8G8R8A8, false);
	RenderTarget->TargetGamma = 1.f; // the texture itself stores sRGB. Without this the picture is brightened twice and grey paint looks white.
	RenderTarget->UpdateResourceImmediate(true);
	Capture->TextureTarget = RenderTarget;

	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UI/Materials/M_TldmBackdrop.M_TldmBackdrop")))
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), BackdropColor);
		Backdrop->SetMaterial(0, M);
	}
	Capture->ShowOnlyComponents.Add(Backdrop.Get());
}

void ATldmPreviewStudio::ShowExhibit(const FTldmExhibit& Exhibit, const FTldmSkin* Skin)
{
	const FString Key = Exhibit.Id + TEXT("|") + (Skin ? Skin->Id : FString());
	if (Model && CurrentId == Key)
	{
		return;
	}
	if (Model)
	{
		Capture->ShowOnlyActors.Remove(Model.Get());
		Model->Destroy();
		Model = nullptr;
	}

	FActorSpawnParameters Params;
	Params.Owner = this;
	Model = GetWorld()->SpawnActor<ATldmExhibitActor>(ATldmExhibitActor::StaticClass(), GetActorTransform(), Params);
	if (!Model)
	{
		return;
	}
	Model->Build(Exhibit, true, Skin);
	Model->SetUserYaw(Yaw);
	CurrentId = Key;

	Capture->ShowOnlyActors.Add(Model.Get());
	FrameCamera(Exhibit.GetKind());
}

void ATldmPreviewStudio::FrameCamera(ETldmModelKind Kind)
{
	// Three-quarter view from slightly above. Longer or wider models need the camera further back.
	const bool bShip = Kind == ETldmModelKind::Ship;
	const bool bPlane = Kind == ETldmModelKind::Plane;
	const FVector Target(0.f, 0.f, bShip ? 9.f : (bPlane ? 9.f : 10.f));
	const float Distance = bShip ? 148.f : (bPlane ? 160.f : 142.f);
	const FVector ViewDir = FVector(-1.f, 0.f, 0.42f).GetSafeNormal();
	const FVector CameraLocation = Target + ViewDir * Distance;
	const FRotator LookAt = (Target - CameraLocation).Rotation();
	Capture->SetRelativeLocationAndRotation(CameraLocation, LookAt);

	// Backdrop: a large flat panel behind the model, square to the camera.
	Backdrop->SetRelativeLocationAndRotation(Target - ViewDir * 160.f, LookAt);
	Backdrop->SetRelativeScale3D(FVector(0.02f, 4.f, 4.f));
}

void ATldmPreviewStudio::SetCaptureEnabled(bool bEnabled)
{
	Capture->bCaptureEveryFrame = bEnabled;
	SetActorTickEnabled(bEnabled);
	if (Model)
	{
		Model->SetActorTickEnabled(bEnabled);
	}
}

void ATldmPreviewStudio::AddYaw(float Delta)
{
	Yaw = FRotator::ClampAxis(Yaw + Delta);
	if (Model)
	{
		Model->SetUserYaw(Yaw);
	}
}

void ATldmPreviewStudio::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bAutoRotate)
	{
		AddYaw(AutoRotateSpeed * DeltaSeconds);
	}
}
