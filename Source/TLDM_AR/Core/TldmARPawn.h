#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "TldmARPawn.generated.h"

class UCameraComponent;

/**
 * The phone itself. On device the camera is driven by ARCore tracking (bLockToHmd).
 * In the editor the AR manager moves this pawn to a fixed viewpoint instead.
 */
UCLASS()
class TLDM_AR_API ATldmARPawn : public APawn
{
	GENERATED_BODY()

public:
	ATldmARPawn();

	UCameraComponent* GetCamera() const { return Camera; }

	/**
	 * true: the camera follows the phone's tracked pose (camera AR).
	 * false: the camera stays where the pawn is placed (virtual scene).
	 */
	void SetTrackedCamera(bool bTracked);

protected:
	UPROPERTY(VisibleAnywhere, Category = "AR")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "AR")
	TObjectPtr<UCameraComponent> Camera;
};
