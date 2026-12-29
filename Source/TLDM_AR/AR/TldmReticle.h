#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TldmReticle.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * 3D placement ring projected onto detected surfaces.
 * White = searching or invalid surface. Gold = valid plane, ready to place.
 */
UCLASS()
class TLDM_AR_API ATldmReticle : public AActor
{
	GENERATED_BODY()

public:
	ATldmReticle();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void SetValid(bool bInValid);
	bool IsValidSurface() const { return bValid; }

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<USceneComponent> Spinner;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Dashes;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Dot;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RingMaterial;

	bool bValid = false;
	float Time = 0.f;
};
