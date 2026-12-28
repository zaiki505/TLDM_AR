#include "AR/TldmVirtualStage.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	FLinearColor StageColor(uint8 R, uint8 G, uint8 B) { return FLinearColor(FColor(R, G, B)); }

	// How squarely a tall prop faces the camera (cosine of the angle between the two, seen from the vehicle):
	// at full height up to the first value, folded flat from the second.
	constexpr float PropFoldStart = -0.1f;
	constexpr float PropFoldEnd = 0.4f;

	/**
	 * Colours for AddPlain. The main view brightens an unlit colour and bends it through the film curve,
	 * so these are worked back from the screen colour in the comment. Check them on screen after a change.
	 */
	namespace PlainColors
	{
		const FLinearColor LowSky(0.390f, 0.700f, 1.270f);      // (196, 222, 238)
		const FLinearColor HighSky(0.113f, 0.257f, 0.555f);     // (120, 172, 214)
		const FLinearColor Island(0.122f, 0.199f, 0.226f);      // (128, 160, 170), hazy, as it is far away
		const FLinearColor HangarSide(0.137f, 0.149f, 0.137f);  // (150, 156, 150)
		const FLinearColor HangarEnd(0.100f, 0.109f, 0.103f);   // (126, 132, 128)
		const FLinearColor HangarRoof(0.237f, 0.257f, 0.238f);  // (188, 192, 188)
		const FLinearColor HangarDoor(0.040f, 0.045f, 0.051f);  // (66, 72, 78)
		const FLinearColor Pole(0.579f, 0.628f, 0.681f);        // (226, 228, 230)
		const FLinearColor Windsock(0.510f, 0.084f, 0.014f);    // (236, 120, 40)
		const FLinearColor FaceFront(0.163f, 0.180f, 0.206f);   // (164, 170, 178)
		const FLinearColor FaceSide(0.113f, 0.124f, 0.139f);    // (136, 142, 150)
		const FLinearColor FaceTop(0.321f, 0.356f, 0.396f);     // (204, 208, 212)
		const FLinearColor HullSide(0.118f, 0.131f, 0.148f);    // (116, 122, 130)
		const FLinearColor HullEnd(0.088f, 0.098f, 0.110f);     // (98, 104, 112)
	}
}

ATldmVirtualStage::ATldmVirtualStage()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMesh = CubeFinder.Object;
	PlaneMesh = PlaneFinder.Object;
	CylinderMesh = CylinderFinder.Object;
	SphereMesh = SphereFinder.Object;
	BaseMaterial = MaterialFinder.Object;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Turntable = CreateDefaultSubobject<USceneComponent>(TEXT("Turntable"));
	Turntable->SetupAttachment(Root);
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
	Block->SetupAttachment(Turntable);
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

UStaticMeshComponent* ATldmVirtualStage::AddPlain(UStaticMesh* Mesh, const FVector& Location, const FVector& Scale, const FLinearColor& Color,
	const FRotator& Rotation)
{
	UStaticMeshComponent* Block = AddBlock(Mesh, Location, Scale, Color, Rotation);
	if (PlainMaterial)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(PlainMaterial, this);
		M->SetVectorParameterValue(TEXT("Color"), Color);
		Block->SetMaterial(0, M);
	}
	return Block;
}

TArray<UStaticMeshComponent*> ATldmVirtualStage::AddShadedBox(const FVector& Center, const FVector& Size, const FRotator& Rotation,
	const FLinearColor& SideColor, const FLinearColor& EndColor, const FLinearColor& TopColor)
{
	// A core with a thin plate on each end and one on top. Together they fill exactly Size, so no two faces overlap.
	constexpr float Plate = 1.f;
	const FVector Core(Size.X - 2.f * Plate, Size.Y, Size.Z - Plate);
	const float CoreZ = -0.5f * Plate;
	const float EndX = 0.5f * (Size.X - Plate);
	auto At = [&Center, &Rotation](float X, float Z) { return Center + Rotation.RotateVector(FVector(X, 0.f, Z)); };

	TArray<UStaticMeshComponent*> Parts;
	Parts.Add(AddPlain(CubeMesh, At(0.f, CoreZ), Core / 100.f, SideColor, Rotation));
	Parts.Add(AddPlain(CubeMesh, At(EndX, CoreZ), FVector(Plate, Size.Y, Core.Z) / 100.f, EndColor, Rotation));
	Parts.Add(AddPlain(CubeMesh, At(-EndX, CoreZ), FVector(Plate, Size.Y, Core.Z) / 100.f, EndColor, Rotation));
	Parts.Add(AddPlain(CubeMesh, At(0.f, 0.5f * (Size.Z - Plate)), FVector(Size.X, Size.Y, Plate) / 100.f, TopColor, Rotation));
	return Parts;
}

void ATldmVirtualStage::AddProp(UStaticMeshComponent* Block, const FVector& Anchor)
{
	FProp Prop;
	Prop.Block = Block;
	Prop.Location = Block->GetRelativeLocation();
	Prop.Scale = Block->GetRelativeScale3D();
	Prop.Direction = FVector2D(Anchor.X, Anchor.Y).GetSafeNormal();
	Props.Add(Prop);
}

void ATldmVirtualStage::Clear()
{
	Props.Reset();
	for (UStaticMeshComponent* Block : Blocks)
	{
		if (Block) { Block->DestroyComponent(); }
	}
	Blocks.Reset();
}

void ATldmVirtualStage::Build(ETldmModelKind Kind, float ModelYaw)
{
	Clear();
	FVector Eye(-192.f, -54.f, 84.f); // over the flight deck
	float AimHeight = 36.f;
	if (Kind == ETldmModelKind::Plane)
	{
		Eye = FVector(-220.f, -70.f, 100.f);
		AimHeight = 40.f;
	}
	else if (Kind == ETldmModelKind::Ship)
	{
		Eye = FVector(-195.f, -55.f, 82.f);
		AimHeight = 34.f;
	}
	Viewpoint = FTransform((FVector(0.f, 0.f, AimHeight) - Eye).Rotation(), Eye);

	if (!BuildModels(Kind, ModelYaw))
	{
		BuildShapes(Kind, ModelYaw);
	}
	SetTurn(0.f);
}

bool ATldmVirtualStage::BuildModels(ETldmModelKind Kind, float ModelYaw)
{
	const bool bDeck = Kind != ETldmModelKind::Plane && Kind != ETldmModelKind::Ship;
	const TCHAR* Scene = bDeck ? TEXT("FlightDeck") : (Kind == ETldmModelKind::Plane ? TEXT("Airstrip") : TEXT("Harbour"));
	TArray<FString> Names = { TEXT("SM_SceneSky") };
	const TCHAR* DeckParts[] = { TEXT("Ground"), TEXT("Far"), TEXT("Props"), TEXT("Super"), TEXT("Sea") };
	const TCHAR* StripParts[] = { TEXT("Ground"), TEXT("Far"), TEXT("Props"), TEXT("Trees") };
	const TCHAR* HarbourParts[] = { TEXT("Ground"), TEXT("Far"), TEXT("Props"), TEXT("Trees"), TEXT("Sea") };
	const TArrayView<const TCHAR* const> Parts = bDeck ? MakeArrayView(DeckParts)
		: (Kind == ETldmModelKind::Plane ? MakeArrayView(StripParts) : MakeArrayView(HarbourParts));
	for (const TCHAR* Part : Parts)
	{
		Names.Add(FString::Printf(TEXT("SM_%s_%s"), Scene, Part));
	}

	// Load everything first, so a missing part never leaves half a scene.
	TArray<UStaticMesh*> Meshes;
	for (const FString& Name : Names)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Scenes/%s.%s"), *Name, *Name));
		if (!Mesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("TLDM: could not load scene part %s, using basic shapes"), *Name);
			return false;
		}
		Meshes.Add(Mesh);
	}

	// The harbour and the airstrip are modelled around the vehicle's nose. The deck keeps its own heading:
	// its hangar stands straight ahead of the camera and the helicopter is parked at an angle on it.
	const FRotator Heading(0.f, bDeck ? 0.f : ModelYaw, 0.f);
	for (int32 i = 0; i < Meshes.Num(); ++i)
	{
		UStaticMeshComponent* Block = NewObject<UStaticMeshComponent>(this);
		Block->SetMobility(EComponentMobility::Movable);
		Block->SetStaticMesh(Meshes[i]); // the materials come with the mesh
		Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Block->SetCastShadow(false);
		Block->SetRelativeRotation(Heading);
		Block->SetupAttachment(Turntable);
		Block->RegisterComponent();
		AddInstanceComponent(Block);
		Blocks.Add(Block);
		if (Names[i].EndsWith(TEXT("_Super")))
		{
			AddProp(Block, Heading.RotateVector(FVector(100.f, 0.f, 0.f))); // the hangar and bridge, forward of the deck
		}
	}
	return true;
}

void ATldmVirtualStage::BuildShapes(ETldmModelKind Kind, float ModelYaw)
{
	if (!PlainMaterial)
	{
		PlainMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UI/Materials/M_TldmBackdrop.M_TldmBackdrop"));
	}

	// Sky backdrop far behind the model, square to the fixed camera (which looks along +X).
	// Two bands give a soft horizon: pale near the sea, deeper blue above.
	// The bands are plain, so they stay facing the camera while the rest of the scene turns.
	UStaticMeshComponent* LowSky = AddPlain(CubeMesh, FVector(3000.f, 0.f, 400.f), FVector(0.2f, 120.f, 14.f), PlainColors::LowSky);
	UStaticMeshComponent* HighSky = AddPlain(CubeMesh, FVector(3010.f, 0.f, 2600.f), FVector(0.2f, 120.f, 30.f), PlainColors::HighSky);
	LowSky->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
	HighSky->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);

	if (Kind == ETldmModelKind::Plane)
	{
		// Grass airstrip. The runway runs along the aircraft's nose, so the take-off run stays on it.
		const FLinearColor Grass = StageColor(92, 132, 70);
		const FLinearColor Strip = StageColor(70, 72, 76);
		const FLinearColor White = StageColor(236, 238, 240);
		const FRotator Along(0.f, ModelYaw, 0.f);
		auto OnRunway = [&Along](float X, float Y, float Z) { return Along.RotateVector(FVector(X, Y, Z)); };

		AddBlock(PlaneMesh, FVector(0.f, 0.f, -0.2f), FVector(120.f, 120.f, 1.f), Grass);
		AddBlock(PlaneMesh, OnRunway(60.f, 0.f, 0.f), FVector(4.2f, 0.62f, 1.f), Strip, Along);      // runway, flat so that it has no black edge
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
		const FVector Hangar = OnRunway(60.f, -140.f, 22.f);
		for (UStaticMeshComponent* Part : AddShadedBox(Hangar, FVector(120.f, 70.f, 44.f), Along,
			PlainColors::HangarSide, PlainColors::HangarEnd, PlainColors::HangarRoof))
		{
			AddProp(Part, Hangar);
		}
		AddProp(AddPlain(CubeMesh, OnRunway(60.f, -104.5f, 16.f), FVector(0.6f, 0.01f, 0.3f), PlainColors::HangarDoor, Along), Hangar);
		const FVector Windsock = OnRunway(10.f, -70.f, 20.f);
		AddProp(AddPlain(CylinderMesh, Windsock, FVector(0.02f, 0.02f, 0.4f), PlainColors::Pole), Windsock);
		AddProp(AddPlain(CubeMesh, OnRunway(14.f, -70.f, 38.f), FVector(0.1f, 0.03f, 0.03f), PlainColors::Windsock, Along), Windsock);
	}
	else if (Kind == ETldmModelKind::Ship)
	{
		// The sea sits at the waterline so the red anti-fouling band is hidden, like a real hull.
		AddBlock(PlaneMesh, FVector(0.f, 0.f, 4.2f), FVector(120.f, 120.f, 1.f), StageColor(30, 84, 122));
		// A plain sea looks the same from every side, so wave streaks and far islands show that the scene turns.
		const FLinearColor Wave = StageColor(62, 118, 154);
		for (int32 i = 0; i < 24; ++i)
		{
			// An even spread out from the ship: each streak is a golden angle on from the last.
			// Flat, because the unlit side of a box shows as a flickering black line beside the streak.
			// Wide enough, and wider farther out, so a far streak does not break up into dots.
			const FVector Spot = FRotator(0.f, 137.5f * i, 0.f).RotateVector(FVector(70.f * FMath::Sqrt(i + 1.f), 0.f, 4.35f));
			AddBlock(PlaneMesh, Spot, FVector(0.14f + 0.05f * (i % 4), 0.016f + 0.001f * i, 1.f), Wave, FRotator(0.f, 60.f + 6.f * (i % 3), 0.f));
		}
		const float IslandYaws[] = { 35.f, 88.f, 160.f, 232.f, 305.f };
		for (int32 i = 0; i < UE_ARRAY_COUNT(IslandYaws); ++i)
		{
			const FVector Spot = FRotator(0.f, IslandYaws[i], 0.f).RotateVector(FVector(2200.f, 0.f, 0.f));
			const float Size = 1.f + 0.25f * (i % 3);
			AddPlain(SphereMesh, Spot, FVector(3.f, 5.5f * Size, 2.2f * Size), PlainColors::Island, FRotator(0.f, IslandYaws[i], 0.f));
		}
	}
	else
	{
		// Frigate flight deck: grey deck, safety edge, yellow landing circle and a white "H".
		const FLinearColor Deck = StageColor(92, 98, 106);
		const FLinearColor Yellow = StageColor(236, 192, 52);
		const FLinearColor White = StageColor(236, 238, 240);
		AddBlock(PlaneMesh, FVector(0.f, 0.f, -70.f), FVector(120.f, 120.f, 1.f), StageColor(30, 84, 122));      // sea below the deck
		AddShadedBox(FVector(-20.f, 0.f, -35.3f), FVector(260.f, 200.f, 70.f), FRotator::ZeroRotator,
			PlainColors::HullSide, PlainColors::HullEnd, PlainColors::HullSide);                       // hull, its top just under the deck
		AddBlock(PlaneMesh, FVector(-20.f, 0.f, 0.f), FVector(2.6f, 2.0f, 1.f), Deck);                 // deck surface at z = 0
		AddBlock(CylinderMesh, FVector(0.f, 0.f, 0.15f), FVector(0.95f, 0.95f, 0.002f), Yellow);       // landing circle
		AddBlock(CylinderMesh, FVector(0.f, 0.f, 0.2f), FVector(0.85f, 0.85f, 0.002f), Deck);          // inner deck, leaves a ring
		AddBlock(CubeMesh, FVector(0.f, -14.f, 0.3f), FVector(0.36f, 0.05f, 0.002f), White);           // H left bar
		AddBlock(CubeMesh, FVector(0.f, 14.f, 0.3f), FVector(0.36f, 0.05f, 0.002f), White);            // H right bar
		AddBlock(CubeMesh, FVector(0.f, 0.f, 0.3f), FVector(0.05f, 0.28f, 0.002f), White);             // H cross bar
		const FVector HangarFace(110.f, 0.f, 20.f);                                                               // at the far end of the deck
		for (UStaticMeshComponent* Part : AddShadedBox(HangarFace, FVector(10.f, 200.f, 40.f), FRotator::ZeroRotator,
			PlainColors::FaceSide, PlainColors::FaceFront, PlainColors::FaceTop))
		{
			AddProp(Part, HangarFace);
		}
	}
}

void ATldmVirtualStage::SetTurn(float YawDegrees)
{
	Turntable->SetRelativeRotation(FRotator(0.f, YawDegrees, 0.f));

	const FVector Camera = Viewpoint.GetLocation();
	const FVector2D ToCamera = FVector2D(Camera.X, Camera.Y).GetSafeNormal();
	for (const FProp& Prop : Props)
	{
		const float Facing = static_cast<float>(FVector2D::DotProduct(Prop.Direction.GetRotated(YawDegrees), ToCamera));
		const float Height = 1.f - FMath::SmoothStep(PropFoldStart, PropFoldEnd, Facing);
		const bool bShown = Height > 0.01f;
		Prop.Block->SetVisibility(bShown);
		if (bShown)
		{
			// The ground is at z = 0, so scaling the height and the centre together keeps the foot in place.
			Prop.Block->SetRelativeLocation(FVector(Prop.Location.X, Prop.Location.Y, Prop.Location.Z * Height));
			Prop.Block->SetRelativeScale3D(FVector(Prop.Scale.X, Prop.Scale.Y, Prop.Scale.Z * Height));
		}
	}
}

void ATldmVirtualStage::SetStageVisible(bool bVisible)
{
	SetActorHiddenInGame(!bVisible);
}
