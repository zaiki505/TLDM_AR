#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/TldmTypes.h"
#include "TldmPreviewStudio.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class ATldmExhibitActor;

/**
 * Offscreen turntable studio, parked one kilometre below the AR scene.
 * A scene capture renders only the preview model, in front of a sky picture, into a texture
 * that the exhibit page shows in a UMG Image.
 */
UCLASS()
class TLDM_AR_API ATldmPreviewStudio : public AActor
{
	GENERATED_BODY()

public:
	ATldmPreviewStudio();

	/** Runs during spawn, before BeginPlay, so the render target exists as soon as the UI asks for it. */
	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Rebuilds the turntable model when the exhibit or its skin changes. */
	void ShowExhibit(const FTldmExhibit& Exhibit, const FTldmSkin* Skin = nullptr);
	void SetCaptureEnabled(bool bEnabled);
	/** How much wider the camera sees than the model needs. */
	static constexpr float ViewMargin = 1.12f;
	UTextureRenderTarget2D* GetRenderTarget() const { return RenderTarget; }

	void AddYaw(float Delta);
	float GetYaw() const { return Yaw; }
	void SetAutoRotate(bool bEnable) { bAutoRotate = bEnable; }

private:
	void FrameCamera(ETldmModelKind Kind);

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Backdrop;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BackdropMaterial;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> RenderTarget;
	UPROPERTY() TObjectPtr<ATldmExhibitActor> Model;

	FString CurrentId;
	float Yaw = 115.f; // side view, nose to the right and a little towards the visitor
	bool bAutoRotate = true;
};
