#include "AR/TldmVirtualStage.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	FLinearColor StageColor(uint8 R, uint8 G, uint8 B) { return FLinearColor(FColor(R, G, B)); }
}

ATldmVirtualStage::ATldmVirtualStage()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMesh = CubeFinder.Object;
	PlaneMesh = PlaneFinder.Object;
	CylinderMesh = CylinderFinder.Object;
	BaseMaterial = MaterialFinder.Object;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

UStaticMeshComponent* ATldmVirtualStage::AddBlock(UStaticMesh* Mesh, const FVector& Location, const FVector& Scale, const FLinearColor& Color,
	const FRotator& Rotation)
{
	UStaticMeshComponent* Block = NewObject<UStaticMeshComponent>(this);
	Block->SetMobility(EComponentMobility::Movable);
	Block->SetStaticMesh(Mesh);
	Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Block->SetCastShadow(false);
	Block->SetRelativeLocation(Location);
	Block->SetRelativeRotation(Rotation);
	Block->SetRelativeScale3D(Scale);
	Block->SetupAttachment(Root);
	Block->RegisterComponent();
	AddInstanceComponent(Block);
	if (BaseMaterial)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		M->SetVectorParameterValue(TEXT("Color"), Color);
		Block->SetMaterial(0, M);
	}
	Blocks.Add(Block);
	return Block;
}

void ATldmVirtualStage::Clear()
{
	for (UStaticMeshComponent* Block : Blocks)
	{
		if (Block) { Block->DestroyComponent(); }
	}
	Blocks.Reset();
}

void ATldmVirtualStage::Build(ETldmModelKind Kind, float ModelYaw)
{
	Clear();

	// Sky backdrop far behind the model, square to the fixed camera (which looks along +X).
	// Two bands give a soft horizon: pale near the sea, deeper blue above.
	AddBlock(CubeMesh, FVector(3000.f, 0.f, 400.f), FVector(0.2f, 120.f, 14.f), StageColor(196, 222, 238));
	AddBlock(CubeMesh, FVector(3010.f, 0.f, 2600.f), FVector(0.2f, 120.f, 30.f), StageColor(120, 172, 214));

	if (Kind == ETldmModelKind::Plane)
	{
		// Grass airstrip. The runway runs along the aircraft's nose, so the take-off run stays on it.
		const FLinearColor Grass = StageColor(92, 132, 70);
		const FLinearColor Strip = StageColor(70, 72, 76);
		const FLinearColor White = StageColor(236, 238, 240);
		const FRotator Along(0.f, ModelYaw, 0.f);
		auto OnRunway = [&Along](float X, float Y, float Z) { return Along.RotateVector(FVector(X, Y, Z)); };

		AddBlock(PlaneMesh, FVector(0.f, 0.f, -0.2f), FVector(120.f, 120.f, 1.f), Grass);
		AddBlock(CubeMesh, OnRunway(60.f, 0.f, -0.5f), FVector(4.2f, 0.62f, 0.01f), Strip, Along);   // runway, top at z = 0
		for (int32 i = 0; i < 9; ++i)
		{
			AddBlock(CubeMesh, OnRunway(-110.f + 40.f * i, 0.f, 0.05f), FVector(0.18f, 0.025f, 0.002f), White, Along); // centreline
		}
		for (int32 i = 0; i < 4; ++i)
		{
			const float Y = -22.f + 14.6f * i;
			AddBlock(CubeMesh, OnRunway(-140.f, Y, 0.05f), FVector(0.2f, 0.05f, 0.002f), White, Along);             // threshold bars
		}
		// Hangar and a windsock beside the strip.
		AddBlock(CubeMesh, OnRunway(60.f, -140.f, 22.f), FVector(1.2f, 0.7f, 0.44f), StageColor(150, 156, 150), Along);
		AddBlock(CubeMesh, OnRunway(60.f, -104.5f, 16.f), FVector(0.6f, 0.01f, 0.3f), StageColor(52, 56, 60), Along);
		AddBlock(CylinderMesh, OnRunway(10.f, -70.f, 20.f), FVector(0.02f, 0.02f, 0.4f), White);
		AddBlock(CubeMesh, OnRunway(14.f, -70.f, 38.f), FVector(0.1f, 0.03f, 0.03f), StageColor(236, 120, 40), Along);
		Viewpoint = FTransform((FVector(0.f, 0.f, 18.f) - FVector(-220.f, -70.f, 100.f)).Rotation(), FVector(-220.f, -70.f, 100.f));
	}
	else if (Kind == ETldmModelKind::Ship)
	{
		// The sea sits at the waterline so the red anti-fouling band is hidden, like a real hull.
		AddBlock(PlaneMesh, FVector(0.f, 0.f, 3.5f), FVector(120.f, 120.f, 1.f), StageColor(30, 84, 122));
		Viewpoint = FTransform((FVector(0.f, 0.f, 14.f) - FVector(-195.f, -55.f, 82.f)).Rotation(), FVector(-195.f, -55.f, 82.f));
	}
	else
	{
		// Frigate flight deck: grey deck, safety edge, yellow landing circle and a white "H".
		const FLinearColor Deck = StageColor(92, 98, 106);
		const FLinearColor Yellow = StageColor(236, 192, 52);
		const FLinearColor White = StageColor(236, 238, 240);
		AddBlock(PlaneMesh, FVector(0.f, 0.f, -70.f), FVector(120.f, 120.f, 1.f), StageColor(30, 84, 122));      // sea below the deck
		AddBlock(CubeMesh, FVector(-20.f, 0.f, -35.f), FVector(2.6f, 2.0f, 0.7f), StageColor(120, 126, 134));   // hull sides
		AddBlock(CubeMesh, FVector(-20.f, 0.f, -0.6f), FVector(2.6f, 2.0f, 0.012f), Deck);             // deck surface (top at z = 0)
		AddBlock(CylinderMesh, FVector(0.f, 0.f, 0.15f), FVector(0.95f, 0.95f, 0.002f), Yellow);       // landing circle
		AddBlock(CylinderMesh, FVector(0.f, 0.f, 0.2f), FVector(0.85f, 0.85f, 0.002f), Deck);          // inner deck, leaves a ring
		AddBlock(CubeMesh, FVector(0.f, -14.f, 0.3f), FVector(0.36f, 0.05f, 0.002f), White);           // H left bar
		AddBlock(CubeMesh, FVector(0.f, 14.f, 0.3f), FVector(0.36f, 0.05f, 0.002f), White);            // H right bar
		AddBlock(CubeMesh, FVector(0.f, 0.f, 0.3f), FVector(0.05f, 0.28f, 0.002f), White);             // H cross bar
		AddBlock(CubeMesh, FVector(110.f, 0.f, 20.f), FVector(0.1f, 2.0f, 0.4f), StageColor(176, 182, 188));     // hangar face at the far end of the deck
		Viewpoint = FTransform((FVector(0.f, 0.f, 18.f) - FVector(-160.f, -45.f, 72.f)).Rotation(), FVector(-160.f, -45.f, 72.f));
	}
}

void ATldmVirtualStage::SetStageVisible(bool bVisible)
{
	SetActorHiddenInGame(!bVisible);
}
