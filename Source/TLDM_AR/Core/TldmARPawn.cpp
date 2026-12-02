#include "Core/TldmARPawn.h"
#include "Camera/CameraComponent.h"

ATldmARPawn::ATldmARPawn()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->bLockToHmd = true; // Pose comes from the AR tracking system on device.
	Camera->SetFieldOfView(60.f);

	// The controller must never rotate the pawn, or it would fight the tracked pose.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
}

void ATldmARPawn::SetTrackedCamera(bool bTracked)
{
	Camera->bLockToHmd = bTracked;
	if (!bTracked)
	{
		// Drop any pose left over from the last AR session.
		Camera->SetRelativeTransform(FTransform::Identity);
	}
}
