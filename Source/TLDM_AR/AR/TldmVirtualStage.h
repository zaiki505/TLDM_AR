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
 * stays cheap enough for mobile.
 *
 * Everything on the ground sits on a turntable that follows the visitor's turn, so the vehicle and
 * its surroundings turn as one. The camera in this mode never turns, so a single plain sky backdrop
 * square to the view is enough to read as a horizon, and it stays still.
 *
 * The one directional light leaves every face that points away from it black, so the sky and all
 * upright faces use an unlit colour. Only the flat ground is lit.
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
	/**
	 * Turns the surroundings to the same yaw as the visitor's turn of the model, in degrees from the start view.
	 * Tall props fold down into the ground as they come round to the camera, so they never hide the vehicle.
	 */
	void SetTurn(float YawDegrees);

	/** Where the pawn should stand to frame the model. */
	FTransform GetViewpoint() const { return Viewpoint; }

private:
	UStaticMeshComponent* AddBlock(UStaticMesh* Mesh, const FVector& Location, const FVector& Scale, const FLinearColor& Color,
		const FRotator& Rotation = FRotator::ZeroRotator);
	/** A block in one even colour that no light changes. The colour is what the material gets, see PlainColors. */
	UStaticMeshComponent* AddPlain(UStaticMesh* Mesh, const FVector& Location, const FVector& Scale, const FLinearColor& Color,
		const FRotator& Rotation = FRotator::ZeroRotator);
	/**
	 * An unlit box with its own shade for each pair of faces, so its corners stay readable: SideColor faces along Y,
	 * EndColor along X, TopColor up. Size is in cm. Returns its parts, for AddProp.
	 */
	TArray<UStaticMeshComponent*> AddShadedBox(const FVector& Center, const FVector& Size, const FRotator& Rotation,
		const FLinearColor& SideColor, const FLinearColor& EndColor, const FLinearColor& TopColor);
	/** Marks a block as tall, so SetTurn folds it down. Blocks of one prop share an anchor and fold together. */
	void AddProp(UStaticMeshComponent* Block, const FVector& Anchor);
	void Clear();

	struct FProp
	{
		UStaticMeshComponent* Block = nullptr; // kept alive by Blocks
		FVector Location = FVector::ZeroVector;
		FVector Scale = FVector::OneVector;
		FVector2D Direction = FVector2D::ZeroVector; // from the vehicle to the prop, unit length, before any turn
	};

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<USceneComponent> Turntable;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> PlainMaterial;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Blocks;
	TArray<FProp> Props;

	FTransform Viewpoint = FTransform::Identity;
};
