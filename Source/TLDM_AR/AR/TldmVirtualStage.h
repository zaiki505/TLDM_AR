#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/TldmTypes.h"
#include "TldmVirtualStage.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * Themed scene used when the camera is off.
 *   Ship:       open sea and a sky backdrop. The sea sits at the waterline, so the hull floats.
 *   Helicopter: a frigate's flight deck with helipad markings, over the sea.
 *   Plane:      a grass airstrip with a short runway, like the jungle strips the Twin Pioneer used.
 *
 * Built from engine shapes, like the placeholder vehicles, so it costs no assets and
 * stays cheap enough for mobile. The camera in this mode is fixed, so a single backdrop
 * square to the view is enough to read as a horizon.
 */
UCLASS()
class TLDM_AR_API ATldmVirtualStage : public AActor
{
	GENERATED_BODY()

public:
	ATldmVirtualStage();

	/** ModelYaw is the world yaw the vehicle faces, so the runway can line up with its take-off run. */
	void Build(ETldmModelKind Kind, float ModelYaw);
	void SetStageVisible(bool bVisible);

	/** Where the pawn should stand to frame the model. */
	FTransform GetViewpoint() const { return Viewpoint; }

private:
	UStaticMeshComponent* AddBlock(UStaticMesh* Mesh, const FVector& Location, const FVector& Scale, const FLinearColor& Color,
		const FRotator& Rotation = FRotator::ZeroRotator);
	void Clear();

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Blocks;

	FTransform Viewpoint = FTransform::Identity;
};
