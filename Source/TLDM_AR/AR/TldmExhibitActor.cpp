#include "AR/TldmExhibitActor.h"
#include "AR/TldmColors.h"
#include "Core/TldmGameInstance.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// All values are in model space (cm at table scale, before the user's pinch scale).
	constexpr float MaxSpeed = 35.f;          // cm/s
	constexpr float TurnRate = 70.f;          // deg/s at full rudder
	constexpr float BoundaryRadius = 110.f;   // fallback edge when there is no camera view (exhibit page preview)
	// Command boundary with the camera on: how far the middle of the vehicle may pass an edge, as a share of the screen width.
	constexpr float ViewSoftMargin = 0.f;     // past this the vehicle turns back
	constexpr float ViewHardMargin = 0.08f;   // past this it cannot move further out
	// Command boundary in the virtual scene, where the camera follows the vehicle: a circle around the start point.
	// It holds every mission marker and ends before the trees of the airstrip and the edge of the deck.
	constexpr float SceneRadius = 145.f;
	constexpr float DeckRadius = 92.f;
	constexpr float SceneTurnRoom = 22.f;     // the turn back starts this far before the limit
	constexpr float DeckHangarX = 62.f;       // the hangar face is at 94 cm, and the rotor needs 30 of that
	constexpr float DeckYaw = 150.f;          // how the helicopter is parked on the deck (VirtualModelYaw)
	constexpr float MaxRangeCm = 300.f;       // real-world cm from the start, so it never shrinks into the distance
	constexpr float RangeTurnShare = 0.85f;   // the turn back starts here, well before the hard range stops it
	// Free water of the virtual harbour (Tools/Scenes/harbour.py), in model space around the start point. The quay lies
	// along Y = -133. Two small boats lie at it from X = 33 to 100, and two warships further out along X. The limits are
	// for the middle of the hull, which is 36 cm from the bow, so the ship can turn on any of them without touching.
	constexpr float HarbourRadius = 235.f;    // the breakwater starts beyond this
	constexpr float HarbourQuayY = -94.f;
	constexpr float HarbourBoatsY = -80.f;
	constexpr float HarbourBoatsX = 5.f;      // from here to the warship
	constexpr float HarbourMooringY = -66.f;
	constexpr float HarbourMooringX = 125.f;  // on both sides
	constexpr float HarbourTurnRoom = 18.f;   // the turn back starts this far before a limit

	// The fence that shows when the vehicle meets one of these limits.
	constexpr int32 BarrierPostCount = 17;
	constexpr float BarrierSpacing = 5.f;
	constexpr float BarrierHeight = 13.f;
	constexpr float BarrierDepth = 2.f;       // thick enough to see from the side, along the fence
	constexpr float BarrierWidth = 2.6f;
	constexpr float BarrierSeconds = 1.4f;
	constexpr float BarrierRipple = 0.05f;    // seconds until the next post follows

	/** How far the point is past the free water after that shrinks by Room on every side. Zero or less is free. */
	float PastHarbour(const FVector2D& Pos, float Room)
	{
		const float QuayY = FMath::Abs(Pos.X) > HarbourMooringX - Room ? HarbourMooringY
			: (Pos.X > HarbourBoatsX - Room ? HarbourBoatsY : HarbourQuayY);
		return static_cast<float>(FMath::Max(QuayY + Room - Pos.Y, Pos.Size() - (HarbourRadius - Room)));
	}

	constexpr float ReturnMaxSeconds = 2.f;   // drive back to the start point: never longer than this
	constexpr float ReturnMinSeconds = 0.4f;
	constexpr float ReturnCmPerSecond = 150.f; // model-space cm; long trips are capped by ReturnMaxSeconds
	constexpr float HoverAltitude = 28.f;
	constexpr float SonarDuration = 1.8f;
	constexpr int32 SonarDashCount = 48;
	const FVector SonarOrigin(25.f, 0.f, 4.8f); // the bow, a little above the sea of the harbour
	constexpr float PartAnimSeconds = 4.f;    // how long a Discover part animation runs
	constexpr float MarkerAltitude = 32.f;    // default height of an aerial marker
	// Engine loops are quiet enough to leave the cues and the text cards in front.
	constexpr float EngineIdleVolume = 0.55f;
	constexpr float EngineFullVolume = 1.f;
	constexpr float EngineReadingShare = 0.5f; // softer outside Command, where the visitor reads
	const FName KeepColorTag(TEXT("TldmKeepColor"));
	const FName MarkerShadeTag(TEXT("TldmMarkerShade")); // a darker part of a marker, so its shape shows without light
	constexpr float MarkerShade = 0.6f;

	/** Value an unlit material needs so that the screen shows X. The same curve as Tools/Scenes/SceneTone.hlsl. */
	float ScreenToUnlit(float X)
	{
		X = FMath::Clamp(X, 0.f, 0.93f);
		return 1.06f * X * (0.353f + 0.0277f / (X + 0.0158f) + 0.4906f * X * X * X + 1.5409f * FMath::Pow(X, 8.f));
	}

	// Twin Pioneer (STOL). Lift-off speed as a fraction of MaxSpeed: flaps cut it sharply,
	// which is what let the real aircraft use short jungle strips.
	constexpr float PlaneLiftOffClean = 0.70f;
	constexpr float PlaneLiftOffFlaps = 0.40f;
	constexpr float PlaneMinAirSpeed = 0.45f;   // below this a real aircraft would stall
	constexpr float PlaneAltitude = 32.f;
	constexpr float FlapDownAngle = 35.f;
	constexpr float PlaneAttitudeEase = 5.f;    // how quickly the nose and wings follow, higher is quicker

	FLinearColor C(uint8 R, uint8 G, uint8 B) { return FLinearColor(FColor(R, G, B)); }
}

ATldmExhibitActor::ATldmExhibitActor()
{
	PrimaryActorTick.bCanEverTick = true;

	// ConstructorHelpers create hard references, so the packager cooks these engine assets.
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

	AnchorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("AnchorRoot"));
	AnchorRoot->SetMobility(EComponentMobility::Movable);
	RootComponent = AnchorRoot;

	ModelPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ModelPivot"));
	ModelPivot->SetupAttachment(AnchorRoot);

	SimRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SimRoot"));
	SimRoot->SetupAttachment(ModelPivot);

	// Soft contact shadow, so the model does not look like it floats over the table.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ShadowFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	Shadow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shadow"));
	Shadow->SetupAttachment(ModelPivot);
	Shadow->SetStaticMesh(ShadowFinder.Object);
	Shadow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shadow->SetCastShadow(false);
	Shadow->SetRelativeLocation(FVector(0.f, 0.f, 0.1f));
}

// ---------------------------------------------------------------------------
// Building
// ---------------------------------------------------------------------------

void ATldmExhibitActor::Build(const FTldmExhibit& InData, bool bInPreview, const FTldmSkin* InSkin)
{
	ClearModel();
	Data = InData;
	bPreview = bInPreview;
	Skin = InSkin ? *InSkin : FTldmSkin();
	bSkinPrimary = Skin.GetPrimary(SkinPrimary);
	bSkinSecondary = Skin.GetSecondary(SkinSecondary);

	if (!BuildCustomMesh())
	{
		if (Data.IsShip())
		{
			BuildShip();
		}
		else if (Data.IsPlane())
		{
			BuildPlane();
		}
		else
		{
			BuildHelicopter(Data.Variant.Equals(TEXT("Lynx"), ESearchCase::IgnoreCase));
		}
	}

	if (Data.IsShip())
	{
		// Sonar ring is shared by placeholder and custom ships. A thin circle that expands from the bow, just above the waterline, so the sea stays visible inside it.
		// Flat strips, because the unlit side of a box shows as a black line under the circle.
		SonarRing = AddPivot(SimRoot, SonarOrigin);
		for (int32 i = 0; i < SonarDashCount; ++i)
		{
			SonarDashes.Add(AddPart(SonarRing, PlaneMesh, FVector::ZeroVector, FVector(0.001f), FRotator(0.f, 360.f / SonarDashCount * i, 0.f), TldmColors::White()));
		}
		SonarRing->SetVisibility(false, true);
	}

	// The shadow fades out towards its edge, so it is larger than the vehicle's footprint. X is the nose.
	Shadow->SetRelativeScale3D(Data.IsShip() ? FVector(1.f, 0.4f, 1.f) : (Data.IsPlane() ? FVector(0.95f, 1.1f, 1.f) : FVector(0.8f, 0.5f, 1.f)));
	UMaterialInterface* ShadowMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UI/Materials/M_TldmShadow.M_TldmShadow"));
	Shadow->SetMaterial(0, ShadowMaterial);
	Shadow->SetVisibility(ShadowMaterial != nullptr);

	if (!bPreview)
	{
		UTldmGameInstance* GI = GetGameInstance<UTldmGameInstance>();
		USoundBase* EngineLoop = GI ? GI->LoadSound(IsShip() ? TEXT("ENG_Ship") : (IsPlane() ? TEXT("ENG_Plane") : TEXT("ENG_Helicopter"))) : nullptr;
		if (EngineLoop && !EngineAudio)
		{
			EngineAudio = NewObject<UAudioComponent>(this);
			EngineAudio->bAutoActivate = false;
			EngineAudio->bAllowSpatialization = false; // same loudness wherever the phone is
			EngineAudio->SetupAttachment(SimRoot);
			EngineAudio->RegisterComponent();
		}
		if (EngineAudio && EngineAudio->Sound != EngineLoop)
		{
			EngineAudio->SetSound(EngineLoop);
		}
	}
	RevealedHotspots.Init(false, Data.Hotspots.Num());
	ComputePivotHeight();
	MeasureOutline();
	if (!bPreview)
	{
		BuildBarrier();
	}
	PlanePitch = Data.GroundPitch; // parked on its tail wheel from the first frame
	PlaneRoll = 0.f;
}

void ATldmExhibitActor::ComputePivotHeight()
{
	// Measured once after building, while the user rotation is still upright.
	FBox Box(ForceInit);
	TArray<USceneComponent*> Below;
	SimRoot->GetChildrenComponents(true, Below);
	const FTransform PivotToWorld = ModelPivot->GetComponentTransform();
	for (USceneComponent* Child : Below)
	{
		UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Child);
		if (!Prim || !Prim->IsVisible())
		{
			continue;
		}
		const FBox WorldBox = Prim->CalcBounds(Prim->GetComponentTransform()).GetBox();
		Box += PivotToWorld.InverseTransformPosition(WorldBox.Min);
		Box += PivotToWorld.InverseTransformPosition(WorldBox.Max);
	}
	PivotHeight = Box.IsValid ? FMath::Clamp(static_cast<float>(Box.GetCenter().Z), 0.f, 80.f) : 15.f;
}

void ATldmExhibitActor::MeasureOutline()
{
	Outline.Reset();
	FBox Body(ForceInit);
	const FTransform SimToWorld = SimRoot->GetComponentTransform();
	for (const TObjectPtr<UStaticMeshComponent>& Part : Parts)
	{
		if (!Part || !Part->GetStaticMesh() || !Part->IsVisible())
		{
			continue;
		}
		const FBox Box = Part->GetStaticMesh()->GetBoundingBox().TransformBy(Part->GetComponentTransform().GetRelativeTransform(SimToWorld));
		if (RotorPivot && Part->IsAttachedTo(RotorPivot))
		{
			// The blades sweep a full circle, wherever they stand now.
			const FVector Hub = SimToWorld.InverseTransformPosition(RotorPivot->GetComponentLocation());
			// The box is too small a measure when the blades stand at an angle, and its corners too large, so the sphere around the part counts too.
			const double Corner = FVector2D(FMath::Max(Box.Max.X - Hub.X, Hub.X - Box.Min.X), FMath::Max(Box.Max.Y - Hub.Y, Hub.Y - Box.Min.Y)).Size();
			const FBoxSphereBounds Sphere = Part->GetStaticMesh()->GetBounds().TransformBy(Part->GetComponentTransform().GetRelativeTransform(SimToWorld));
			const double Radius = FMath::Min(Corner, FVector2D(Sphere.Origin - Hub).Size() + Sphere.SphereRadius);
			for (int32 i = 0; i < 16; ++i)
			{
				const double Angle = 2.0 * UE_DOUBLE_PI * i / 16.0;
				Outline.Add(Hub + FVector(Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle), 0.0));
			}
			continue;
		}
		Body += Box;
	}
	if (!Body.IsValid)
	{
		return;
	}
	const double MidZ = Body.GetCenter().Z;
	const double MidX = Body.GetCenter().X;
	const double MidY = Body.GetCenter().Y;
	const double HalfY = Body.GetExtent().Y;
	if (IsPlane())
	{
		// The corners of the box are empty air. Measured on the Twin Pioneer: the wing tips lie a little ahead of the middle,
		// and the tail is a third as wide, with fins up to the top. The flaps hang on the wing, so they tell its height.
		const double Length = Body.GetSize().X;
		const double WingZ = FlapPivot ? SimToWorld.InverseTransformPosition(FlapPivot->GetComponentLocation()).Z : MidZ;
		for (const double Side : { -1.0, 1.0 })
		{
			Outline.Add(FVector(MidX + 0.02 * Length, MidY + Side * HalfY, WingZ));
			Outline.Add(FVector(MidX + 0.19 * Length, MidY + Side * HalfY, WingZ));
			Outline.Add(FVector(Body.Min.X, MidY + Side * 0.34 * HalfY, MidZ));
			Outline.Add(FVector(Body.Min.X, MidY + Side * 0.34 * HalfY, Body.Max.Z));
		}
		Outline.Add(FVector(Body.Max.X, MidY, 0.5 * MidZ));
	}
	else
	{
		for (const double X : { Body.Min.X, Body.Max.X })
		{
			for (const double Side : { -1.0, 1.0 })
			{
				Outline.Add(FVector(X, MidY + Side * HalfY, MidZ));
			}
		}
		if (IsShip())
		{
			// The foot of the stern and of the bow come lowest on screen when that end is near the camera.
			Outline.Add(FVector(Body.Min.X, MidY - HalfY, Body.Min.Z));
			Outline.Add(FVector(Body.Min.X, MidY + HalfY, Body.Min.Z));
			Outline.Add(FVector(Body.Max.X, MidY, Body.Min.Z));
		}
		else
		{
			Outline.Add(FVector(Body.Min.X, MidY, Body.Max.Z)); // the tail rotor
		}
	}
	Outline.Add(FVector(MidX, MidY, Body.Min.Z));
	Outline.Add(FVector(MidX, MidY, Body.Max.Z));
}

void ATldmExhibitActor::GetOutline(TArray<FVector>& OutPoints) const
{
	OutPoints.Reset(Outline.Num());
	const FTransform Pose = SimRoot->GetRelativeTransform();
	for (const FVector& Point : Outline)
	{
		OutPoints.Add(Pose.TransformPosition(Point));
	}
}

FLinearColor ATldmExhibitActor::Skinned(const FLinearColor& Default, bool bPrimary) const
{
	if (bPrimary && bSkinPrimary)
	{
		return SkinPrimary;
	}
	if (!bPrimary && bSkinSecondary)
	{
		return SkinSecondary;
	}
	return Default;
}

void ATldmExhibitActor::ApplySkinToCustomMesh(const TArray<UStaticMeshComponent*>& Meshes)
{
	// 1. A material made for this skin and exhibit in Unreal.
	UMaterialInterface* Override = nullptr;
	if (const FString* Path = Skin.Materials.Find(Data.Id))
	{
		Override = LoadObject<UMaterialInterface>(nullptr, **Path);
		if (!Override)
		{
			UE_LOG(LogTemp, Warning, TEXT("TLDM: could not load skin material %s"), **Path);
		}
	}
	// 2. Otherwise the skin parameters of M_TldmVehicle. Materials without them keep their own look.
	TMap<UMaterialInterface*, UMaterialInstanceDynamic*> Painted; // one instance, shared by the body and its moving parts
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
		{
			if (Override)
			{
				Mesh->SetMaterial(i, Override);
				continue;
			}
			UMaterialInterface* Material = Mesh->GetMaterial(i);
			if (!Material)
			{
				continue;
			}
			UMaterialInstanceDynamic*& M = Painted.FindOrAdd(Material);
			if (!M)
			{
				M = UMaterialInstanceDynamic::Create(Material, this);
				if (bSkinPrimary) { M->SetVectorParameterValue(TEXT("SkinPrimary"), SkinPrimary); }
				if (bSkinSecondary) { M->SetVectorParameterValue(TEXT("SkinSecondary"), SkinSecondary); }
				M->SetScalarParameterValue(TEXT("SkinCamouflage"), FMath::Clamp(Skin.Camouflage, 0.f, 1.f));
				M->SetScalarParameterValue(TEXT("SkinMetallic"), FMath::Clamp(Skin.Metallic, 0.f, 1.f));
			}
			Mesh->SetMaterial(i, M);
		}
	}
}

void ATldmExhibitActor::ClearModel()
{
	for (UStaticMeshComponent* Part : Parts)
	{
		if (Part) { Part->DestroyComponent(); }
	}
	for (USceneComponent* Pivot : Pivots)
	{
		if (Pivot) { Pivot->DestroyComponent(); }
	}
	Parts.Reset();
	Pivots.Reset();
	RotorPivot = nullptr;
	TailRotorPivot = nullptr;
	RadarPivot = nullptr;
	SonarRing = nullptr;
	SonarDashes.Reset();
	SonarTime = -1.f; // a pulse ends with the model it belongs to
	for (UStaticMeshComponent* Post : BarrierPosts)
	{
		if (Post) { Post->DestroyComponent(); }
	}
	BarrierPosts.Reset();
	BarrierTime = -1.f;
	PropPivots.Reset();
	FlapPivot = nullptr;
	GunPivot = nullptr;
	ClearMissionMarkers();
}

UStaticMeshComponent* ATldmExhibitActor::AddPart(USceneComponent* Parent, UStaticMesh* Mesh, const FVector& Location,
	const FVector& Scale, const FRotator& Rotation, const FLinearColor& Color, bool bApplyColor)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCastShadow(false);
	Part->SetRelativeLocation(Location);
	Part->SetRelativeRotation(Rotation);
	Part->SetRelativeScale3D(Scale);
	Part->SetupAttachment(Parent);
	Part->RegisterComponent();
	AddInstanceComponent(Part);

	if (bApplyColor)
	{
		if (UMaterialInstanceDynamic* M = GetColorMaterial(Color))
		{
			Part->SetMaterial(0, M);
		}
	}
	Parts.Add(Part);
	return Part;
}

USceneComponent* ATldmExhibitActor::AddPivot(USceneComponent* Parent, const FVector& Location)
{
	USceneComponent* Pivot = NewObject<USceneComponent>(this);
	Pivot->SetMobility(EComponentMobility::Movable);
	Pivot->SetRelativeLocation(Location);
	Pivot->SetupAttachment(Parent);
	Pivot->RegisterComponent();
	AddInstanceComponent(Pivot);
	Pivots.Add(Pivot);
	return Pivot;
}

UMaterialInstanceDynamic* ATldmExhibitActor::GetColorMaterial(const FLinearColor& Color)
{
	if (!BaseMaterial)
	{
		return nullptr;
	}
	// One material instance per colour, shared by every part that uses it.
	const uint32 Key = Color.ToFColor(true).ToPackedARGB();
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = MaterialCache.Find(Key))
	{
		return *Found;
	}
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	M->SetVectorParameterValue(TEXT("Color"), Color);
	MaterialCache.Add(Key, M);
	return M;
}

UMaterialInstanceDynamic* ATldmExhibitActor::GetMarkerMaterial(const FLinearColor& Color)
{
	if (!MarkerMaterial)
	{
		MarkerMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UI/Materials/M_TldmBackdrop.M_TldmBackdrop"));
		if (!MarkerMaterial)
		{
			return GetColorMaterial(Color);
		}
	}
	const uint32 Key = Color.ToFColor(true).ToPackedARGB();
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = MarkerMaterialCache.Find(Key))
	{
		return *Found;
	}
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MarkerMaterial, this);
	M->SetVectorParameterValue(TEXT("Color"), FLinearColor(ScreenToUnlit(Color.R), ScreenToUnlit(Color.G), ScreenToUnlit(Color.B)));
	MarkerMaterialCache.Add(Key, M);
	return M;
}

bool ATldmExhibitActor::BuildCustomMesh()
{
	if (Data.MeshPath.IsEmpty())
	{
		return false;
	}
	UStaticMesh* Body = LoadObject<UStaticMesh>(nullptr, *Data.MeshPath);
	if (!Body)
	{
		UE_LOG(LogTemp, Warning, TEXT("TLDM: could not load mesh %s, using placeholder shapes."), *Data.MeshPath);
		return false;
	}

	TArray<UStaticMeshComponent*> Meshes;
	Meshes.Add(AddPart(SimRoot, Body, Data.MeshOffset, FVector(Data.MeshScale), Data.MeshRotation, FLinearColor::White, false));

	// Parts that move turn around their own pivot, which sits where the part is mounted on the body.
	for (const FTldmModelPart& Part : Data.MovingParts)
	{
		UStaticMesh* PartMesh = LoadObject<UStaticMesh>(nullptr, *Part.MeshPath);
		if (!PartMesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("TLDM: could not load moving part %s"), *Part.MeshPath);
			continue;
		}
		const FVector Mount = Data.MeshOffset + Data.MeshRotation.RotateVector(Part.Pivot * Data.MeshScale);
		USceneComponent* Pivot = AddPivot(SimRoot, Mount);
		Meshes.Add(AddPart(Pivot, PartMesh, FVector::ZeroVector, FVector(Data.MeshScale), Data.MeshRotation, FLinearColor::White, false));

		if (Part.Role.Equals(TEXT("Rotor"), ESearchCase::IgnoreCase)) { RotorPivot = Pivot; }
		else if (Part.Role.Equals(TEXT("TailRotor"), ESearchCase::IgnoreCase)) { TailRotorPivot = Pivot; }
		else if (Part.Role.Equals(TEXT("Propeller"), ESearchCase::IgnoreCase)) { PropPivots.Add(Pivot); }
		else if (Part.Role.Equals(TEXT("Flaps"), ESearchCase::IgnoreCase)) { FlapPivot = Pivot; }
		else if (Part.Role.Equals(TEXT("Radar"), ESearchCase::IgnoreCase)) { RadarPivot = Pivot; }
		else if (Part.Role.Equals(TEXT("Gun"), ESearchCase::IgnoreCase)) { GunPivot = Pivot; }
		else { UE_LOG(LogTemp, Warning, TEXT("TLDM: unknown moving part role %s"), *Part.Role); }
	}
	ApplySkinToCustomMesh(Meshes);
	return true;
}

void ATldmExhibitActor::BuildHelicopter(bool bLynx)
{
	// Nose points +X. Roughly 45 cm long at table scale.
	const FLinearColor Body = Skinned(bLynx ? C(84, 92, 102) : C(58, 72, 92), true);
	const FLinearColor Dark = C(28, 30, 34);
	const FLinearColor Glass = C(110, 162, 192);
	const FLinearColor Store = Skinned(bLynx ? C(214, 214, 218) : C(92, 100, 72), false);
	const float L = bLynx ? 1.1f : 1.f;

	// Fuselage
	AddPart(SimRoot, SphereMesh, FVector(4.f, 0.f, 16.f), FVector(0.25f * L, 0.15f, 0.15f), FRotator::ZeroRotator, Body);
	AddPart(SimRoot, CubeMesh, FVector(2.f, 0.f, 11.f), FVector(0.20f * L, 0.12f, 0.05f), FRotator::ZeroRotator, Body);
	AddPart(SimRoot, SphereMesh, FVector(12.f * L, 0.f, 19.f), FVector(0.13f, 0.12f, 0.10f), FRotator::ZeroRotator, Glass);
	AddPart(SimRoot, CubeMesh, FVector(-5.f, 0.f, 23.5f), FVector(0.15f, 0.09f, 0.06f), FRotator::ZeroRotator, Body);
	AddPart(SimRoot, CylinderMesh, FVector(-13.f, 0.f, 24.f), FVector(0.04f, 0.04f, 0.04f), FRotator(90.f, 0.f, 0.f), Dark);

	// Tail
	AddPart(SimRoot, CylinderMesh, FVector(-21.f, 0.f, 19.f), FVector(0.035f, 0.035f, 0.26f), FRotator(90.f, 0.f, 0.f), Body);
	AddPart(SimRoot, CubeMesh, FVector(-33.f, 0.f, 25.f), FVector(0.06f, 0.012f, 0.12f), FRotator::ZeroRotator, Body);
	AddPart(SimRoot, CubeMesh, FVector(-29.f, 0.f, 20.f), FVector(0.03f, 0.13f, 0.006f), FRotator::ZeroRotator, Body);

	TailRotorPivot = AddPivot(SimRoot, FVector(-33.f, 2.5f, 27.f));
	AddPart(TailRotorPivot, CubeMesh, FVector::ZeroVector, FVector(0.11f, 0.004f, 0.014f), FRotator::ZeroRotator, Dark);
	AddPart(TailRotorPivot, CubeMesh, FVector::ZeroVector, FVector(0.11f, 0.004f, 0.014f), FRotator(90.f, 0.f, 0.f), Dark);

	// Main rotor
	AddPart(SimRoot, CylinderMesh, FVector(2.f, 0.f, 28.5f), FVector(0.02f, 0.02f, 0.06f), FRotator::ZeroRotator, Dark);
	RotorPivot = AddPivot(SimRoot, FVector(2.f, 0.f, 32.f));
	AddPart(RotorPivot, CylinderMesh, FVector::ZeroVector, FVector(0.045f, 0.045f, 0.018f), FRotator::ZeroRotator, Dark);
	const float BladeLength = bLynx ? 34.f : 30.f;
	for (int32 i = 0; i < 4; ++i)
	{
		const float Yaw = 90.f * i;
		const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
		AddPart(RotorPivot, CubeMesh, Dir * (BladeLength * 0.5f), FVector(BladeLength / 100.f, 0.024f, 0.004f), FRotator(0.f, Yaw, 0.f), Dark);
	}

	// Four-wheel undercarriage
	for (const float SX : { 1.f, -1.f })
	{
		for (const float SY : { 1.f, -1.f })
		{
			AddPart(SimRoot, CylinderMesh, FVector(SX * 10.f, SY * 9.f, 3.f), FVector(0.055f, 0.055f, 0.022f), FRotator(0.f, 0.f, 90.f), Dark);
			AddPart(SimRoot, CubeMesh, FVector(SX * 10.f, SY * 7.5f, 7.5f), FVector(0.012f, 0.012f, 0.08f), FRotator::ZeroRotator, Dark);
		}
	}

	if (bLynx)
	{
		AddPart(SimRoot, SphereMesh, FVector(23.f, 0.f, 15.f), FVector(0.08f, 0.09f, 0.07f), FRotator::ZeroRotator, Dark);
		AddPart(SimRoot, CylinderMesh, FVector(2.f, 13.f, 11.f), FVector(0.022f, 0.022f, 0.17f), FRotator(90.f, 0.f, 0.f), Store);
		AddPart(SimRoot, CylinderMesh, FVector(2.f, -13.f, 11.f), FVector(0.022f, 0.022f, 0.17f), FRotator(90.f, 0.f, 0.f), Store);
	}
	else
	{
		AddPart(SimRoot, CylinderMesh, FVector(2.f, -12.f, 10.f), FVector(0.028f, 0.028f, 0.16f), FRotator(90.f, 0.f, 0.f), Store);
	}
}

UStaticMeshComponent* ATldmExhibitActor::AddBeam(USceneComponent* Parent, const FVector& From, const FVector& To, float Thickness,
	const FLinearColor& Color)
{
	// Engine cube is 100 cm, so the Z scale equals the length in metres.
	const FVector Delta = To - From;
	const FRotator Rotation = FRotationMatrix::MakeFromZ(Delta.GetSafeNormal()).Rotator();
	return AddPart(Parent, CubeMesh, (From + To) * 0.5f, FVector(Thickness, Thickness, Delta.Size() / 100.f), Rotation, Color);
}

void ATldmExhibitActor::BuildPlane()
{
	// Scottish Aviation Twin Pioneer. Nose points +X, about 60 cm long and 84 cm span at table scale.
	// Key shapes: boxy cabin, high wing on struts, two radial engines, triple fins, fixed tailwheel gear.
	const FLinearColor Body = Skinned(C(196, 200, 204), true);   // natural metal
	const FLinearColor Dark = C(38, 40, 44);
	const FLinearColor Glass = C(110, 162, 192);
	const FLinearColor Stripe = Skinned(C(34, 58, 120), false);  // cheatline
	const FLinearColor Cowl = C(70, 74, 80);
	const FLinearColor Flap = C(176, 180, 186);

	// Fuselage: cabin box, rounded nose, rear section tapering up to the tail.
	AddPart(SimRoot, CubeMesh, FVector(-2.f, 0.f, 15.f), FVector(0.40f, 0.11f, 0.13f), FRotator::ZeroRotator, Body);
	AddPart(SimRoot, SphereMesh, FVector(18.f, 0.f, 15.f), FVector(0.14f, 0.11f, 0.13f), FRotator::ZeroRotator, Body);
	AddPart(SimRoot, SphereMesh, FVector(19.f, 0.f, 18.5f), FVector(0.09f, 0.10f, 0.06f), FRotator::ZeroRotator, Glass);
	AddPart(SimRoot, CubeMesh, FVector(-30.f, 0.f, 17.5f), FVector(0.18f, 0.08f, 0.08f), FRotator::ZeroRotator, Body);
	AddPart(SimRoot, CubeMesh, FVector(-38.f, 0.f, 19.f), FVector(0.06f, 0.05f, 0.05f), FRotator::ZeroRotator, Body);
	AddPart(SimRoot, CubeMesh, FVector(-6.f, 0.f, 13.f), FVector(0.62f, 0.113f, 0.012f), FRotator::ZeroRotator, Stripe);

	// Cabin windows, both sides.
	for (const float SY : { 1.f, -1.f })
	{
		for (int32 i = 0; i < 5; ++i)
		{
			AddPart(SimRoot, CubeMesh, FVector(-14.f + 5.5f * i, SY * 5.6f, 17.5f), FVector(0.03f, 0.004f, 0.03f), FRotator::ZeroRotator, Dark);
		}
	}

	// High wing with leading-edge slats.
	AddPart(SimRoot, CubeMesh, FVector(2.f, 0.f, 24.f), FVector(0.12f, 0.84f, 0.016f), FRotator::ZeroRotator, Body);
	AddPart(SimRoot, CubeMesh, FVector(8.6f, 0.f, 24.2f), FVector(0.012f, 0.84f, 0.01f), FRotator::ZeroRotator, Cowl);

	// Fowler flaps hinge at the trailing edge and swing down (positive pitch drops the -X edge).
	FlapPivot = AddPivot(SimRoot, FVector(-4.f, 0.f, 24.f));
	for (const float SY : { 1.f, -1.f })
	{
		AddPart(FlapPivot, CubeMesh, FVector(-2.5f, SY * 19.f, 0.f), FVector(0.05f, 0.22f, 0.01f), FRotator::ZeroRotator, Flap);
	}

	// Struts from the lower fuselage to the wing.
	for (const float SY : { 1.f, -1.f })
	{
		AddBeam(SimRoot, FVector(2.f, SY * 5.f, 10.f), FVector(2.f, SY * 22.f, 23.f), 0.012f, Dark);
	}

	// Two Alvis Leonides radial engines with three-blade propellers.
	for (const float SY : { 1.f, -1.f })
	{
		AddPart(SimRoot, CylinderMesh, FVector(10.f, SY * 14.f, 21.5f), FVector(0.07f, 0.07f, 0.17f), FRotator(90.f, 0.f, 0.f), Body);
		AddPart(SimRoot, CylinderMesh, FVector(18.5f, SY * 14.f, 21.5f), FVector(0.085f, 0.085f, 0.03f), FRotator(90.f, 0.f, 0.f), Cowl);

		USceneComponent* Prop = AddPivot(SimRoot, FVector(20.5f, SY * 14.f, 21.5f));
		AddPart(Prop, SphereMesh, FVector::ZeroVector, FVector(0.035f), FRotator::ZeroRotator, Dark);
		for (int32 i = 0; i < 3; ++i)
		{
			const FRotator BladeRot(0.f, 0.f, 120.f * i);
			AddPart(Prop, CubeMesh, BladeRot.RotateVector(FVector(0.f, 0.f, 4.5f)), FVector(0.006f, 0.022f, 0.09f), BladeRot, Dark);
		}
		PropPivots.Add(Prop);
	}

	// Tailplane and the three fins that give the type its look.
	AddPart(SimRoot, CubeMesh, FVector(-37.f, 0.f, 22.f), FVector(0.08f, 0.34f, 0.01f), FRotator::ZeroRotator, Body);
	for (const float FinY : { 0.f, 16.f, -16.f })
	{
		AddPart(SimRoot, CubeMesh, FVector(-38.f, FinY, 27.f), FVector(0.07f, 0.01f, 0.11f), FRotator::ZeroRotator, Body);
	}

	// Fixed main gear under the engines and a tail wheel.
	for (const float SY : { 1.f, -1.f })
	{
		AddPart(SimRoot, CylinderMesh, FVector(6.f, SY * 13.f, 4.f), FVector(0.08f, 0.08f, 0.03f), FRotator(0.f, 0.f, 90.f), Dark);
		AddBeam(SimRoot, FVector(6.f, SY * 13.f, 5.f), FVector(8.f, SY * 14.f, 18.f), 0.014f, Dark);
		AddBeam(SimRoot, FVector(6.f, SY * 13.f, 5.f), FVector(3.f, SY * 5.f, 9.f), 0.01f, Dark);
	}
	AddPart(SimRoot, CylinderMesh, FVector(-37.f, 0.f, 4.5f), FVector(0.04f, 0.04f, 0.015f), FRotator(0.f, 0.f, 90.f), Dark);
	AddBeam(SimRoot, FVector(-37.f, 0.f, 5.f), FVector(-35.f, 0.f, 14.f), 0.01f, Dark);
}

void ATldmExhibitActor::BuildShip()
{
	// Bow points +X. Roughly 70 cm long at table scale.
	const FLinearColor Hull = Skinned(C(118, 126, 134), true);
	const FLinearColor Deck = C(86, 92, 100);
	const FLinearColor AntiFoul = C(140, 42, 40);
	const FLinearColor Super = Skinned(C(204, 208, 212), false);
	const FLinearColor Dark = C(36, 40, 46);
	const FLinearColor Glass = C(40, 70, 96);
	const FLinearColor Orange = C(232, 116, 40);

	// Hull
	AddPart(SimRoot, CubeMesh, FVector(0.f, 0.f, 2.f), FVector(0.62f, 0.13f, 0.04f), FRotator::ZeroRotator, AntiFoul);
	AddPart(SimRoot, CubeMesh, FVector(0.f, 0.f, 7.f), FVector(0.62f, 0.14f, 0.07f), FRotator::ZeroRotator, Hull);
	AddPart(SimRoot, CubeMesh, FVector(31.f, 0.f, 7.f), FVector(0.099f, 0.099f, 0.07f), FRotator(0.f, 45.f, 0.f), Hull);
	AddPart(SimRoot, CubeMesh, FVector(2.f, 0.f, 10.8f), FVector(0.60f, 0.13f, 0.008f), FRotator::ZeroRotator, Deck);

	// Superstructure and bridge
	AddPart(SimRoot, CubeMesh, FVector(-4.f, 0.f, 15.f), FVector(0.22f, 0.11f, 0.08f), FRotator::ZeroRotator, Super);
	AddPart(SimRoot, CubeMesh, FVector(4.f, 0.f, 21.f), FVector(0.10f, 0.12f, 0.05f), FRotator::ZeroRotator, Super);
	AddPart(SimRoot, CubeMesh, FVector(9.2f, 0.f, 22.f), FVector(0.006f, 0.11f, 0.015f), FRotator::ZeroRotator, Glass);
	AddPart(SimRoot, CubeMesh, FVector(-14.f, 0.f, 20.f), FVector(0.07f, 0.06f, 0.07f), FRotator::ZeroRotator, Dark);

	// Mast and rotating radar
	AddPart(SimRoot, CylinderMesh, FVector(-2.f, 0.f, 28.f), FVector(0.015f, 0.015f, 0.16f), FRotator::ZeroRotator, Dark);
	RadarPivot = AddPivot(SimRoot, FVector(-2.f, 0.f, 35.5f));
	AddPart(RadarPivot, CubeMesh, FVector::ZeroVector, FVector(0.03f, 0.14f, 0.02f), FRotator::ZeroRotator, Dark);
	AddPart(RadarPivot, CubeMesh, FVector(0.f, 0.f, -1.5f), FVector(0.02f, 0.02f, 0.02f), FRotator::ZeroRotator, Super);

	// Weapons. The forward gun sits on a pivot so it can train left and right (Discover animation).
	GunPivot = AddPivot(SimRoot, FVector(20.f, 0.f, 13.f));
	AddPart(GunPivot, CylinderMesh, FVector::ZeroVector, FVector(0.07f, 0.07f, 0.035f), FRotator::ZeroRotator, Super);
	AddPart(GunPivot, CylinderMesh, FVector(6.f, 0.f, 1.f), FVector(0.012f, 0.012f, 0.14f), FRotator(90.f, 0.f, 0.f), Dark);
	AddPart(SimRoot, CylinderMesh, FVector(-26.f, 0.f, 12.5f), FVector(0.04f, 0.04f, 0.025f), FRotator::ZeroRotator, Super);

	// Lifeboats
	AddPart(SimRoot, CubeMesh, FVector(-6.f, 7.f, 17.f), FVector(0.06f, 0.025f, 0.02f), FRotator::ZeroRotator, Orange);
	AddPart(SimRoot, CubeMesh, FVector(-6.f, -7.f, 17.f), FVector(0.06f, 0.025f, 0.02f), FRotator::ZeroRotator, Orange);
}

// ---------------------------------------------------------------------------
// User transform
// ---------------------------------------------------------------------------

void ATldmExhibitActor::SetUserScale(float InScale)
{
	UserScale = FMath::Clamp(InScale, 0.25f, 4.f);
	ModelPivot->SetRelativeScale3D(FVector(UserScale));
	ApplyUserRotation(); // the pivot point moves with the scale
}

void ATldmExhibitActor::ResizeInPlace(float InScale)
{
	const float Before = UserScale;
	SetUserScale(InScale);
	if (!bLiftWithScene)
	{
		// With the camera on, a vehicle that was driven away keeps its place in the room. It would slide out of view otherwise.
		// In a virtual scene everything grows together, and the camera follows.
		const float Share = Before / UserScale;
		SimPosition *= Share;
		ReturnFrom *= Share;
	}
}

void ATldmExhibitActor::SetUserLift(float InLift)
{
	UserLift = FMath::Clamp(InLift, 0.f, 60.f);
}

void ATldmExhibitActor::ResetView()
{
	SetUserScale(1.f);
	SetUserYaw(0.f);
	SetUserLift(0.f);
	CenterVehicle();
}

void ATldmExhibitActor::SetShadowVisible(bool bVisible)
{
	Shadow->SetVisibility(bVisible);
}

void ATldmExhibitActor::SetUserYaw(float InYaw)
{
	UserYaw = FRotator::NormalizeAxis(InYaw);
	UserRotation = FRotator(0.f, UserYaw, 0.f).Quaternion();
	ApplyUserRotation();
}

void ATldmExhibitActor::RotateUserWorld(const FQuat& WorldDelta)
{
	// Apply the turn in world space, then store it relative to the anchor, which ARCore keeps moving.
	const FQuat ParentWorld = AnchorRoot->GetComponentQuat();
	const FQuat NewWorld = WorldDelta * ParentWorld * UserRotation;
	UserRotation = (ParentWorld.Inverse() * NewWorld).GetNormalized();
	UserYaw = static_cast<float>(UserRotation.Rotator().Yaw);
	ApplyUserRotation();
}

void ATldmExhibitActor::ApplyUserRotation()
{
	// Turn around the middle of the model, so tipping it forward does not swing it into the table.
	// Upright, the offset is zero, so Command and the base disc are unchanged.
	const FVector Middle(0.f, 0.f, PivotHeight * UserScale);
	ModelPivot->SetRelativeLocationAndRotation(Middle - UserRotation.RotateVector(Middle), UserRotation);
}

void ATldmExhibitActor::LevelUserRotation()
{
	SetUserYaw(static_cast<float>(UserRotation.Rotator().Yaw));
}

// ---------------------------------------------------------------------------
// Hotspots
// ---------------------------------------------------------------------------

int32 ATldmExhibitActor::FindHotspotAtScreen(const APlayerController* PC, const FVector2D& ScreenPos, float MaxDistancePx, bool bIncludeHidden) const
{
	// Screen-space distance instead of a physics ray: "the nearest part within a thumb's width" always feels right.
	if (!PC || !bHotspotsVisible)
	{
		return INDEX_NONE;
	}
	int32 Best = INDEX_NONE;
	float BestDist = MaxDistancePx;
	for (int32 i = 0; i < Data.Hotspots.Num(); ++i)
	{
		if (bDiscoveryMode && !bIncludeHidden && !IsHotspotRevealed(i))
		{
			continue;
		}
		FVector2D Projected;
		FVector World;
		if (GetHotspotWorldLocation(i, World) && PC->ProjectWorldLocationToScreen(World, Projected, false))
		{
			const float Dist = static_cast<float>(FVector2D::Distance(Projected, ScreenPos));
			if (Dist < BestDist)
			{
				BestDist = Dist;
				Best = i;
			}
		}
	}
	return Best;
}

void ATldmExhibitActor::SetHotspotRevealed(int32 Index, bool bRevealed)
{
	if (RevealedHotspots.IsValidIndex(Index))
	{
		RevealedHotspots[Index] = bRevealed;
	}
}

void ATldmExhibitActor::PlayPartAnimation(const FString& Animation)
{
	StopPartAnimation();
	PartAnim = Animation.IsEmpty() ? FString(TEXT("Pulse")) : Animation;
	PartAnimTime = 0.f;
	PartAnimDuration = PartAnimSeconds;

	if (PartAnim.Equals(TEXT("Rotor"), ESearchCase::IgnoreCase))
	{
		bPartAnimRestore = bRotorOn;
		bRotorOn = true;
	}
	else if (PartAnim.Equals(TEXT("Radar"), ESearchCase::IgnoreCase))
	{
		bPartAnimRestore = bRadarOn;
		bRadarOn = true;
	}
	else if (PartAnim.Equals(TEXT("Flaps"), ESearchCase::IgnoreCase))
	{
		bPartAnimRestore = bFlapsDown;
		bFlapsDown = !bFlapsDown;
	}
	else if (PartAnim.Equals(TEXT("Sonar"), ESearchCase::IgnoreCase))
	{
		TriggerAction(ETldmAction::Sonar);
		PartAnimDuration = SonarDuration;
	}
	else if (PartAnim.Equals(TEXT("Gun"), ESearchCase::IgnoreCase))
	{
		PartAnimDuration = 3.f;
	}
	else
	{
		PartAnimDuration = 2.f; // Pulse: no part moves.
	}
}

void ATldmExhibitActor::StopPartAnimation()
{
	if (PartAnimTime < 0.f)
	{
		return;
	}
	if (PartAnim.Equals(TEXT("Rotor"), ESearchCase::IgnoreCase))
	{
		bRotorOn = bPartAnimRestore;
	}
	else if (PartAnim.Equals(TEXT("Radar"), ESearchCase::IgnoreCase))
	{
		bRadarOn = bPartAnimRestore;
	}
	else if (PartAnim.Equals(TEXT("Flaps"), ESearchCase::IgnoreCase))
	{
		bFlapsDown = bPartAnimRestore;
	}
	PartAnimTime = -1.f;
	PartAnim.Reset();
	GunYaw = 0.f;
	if (GunPivot)
	{
		GunPivot->SetRelativeRotation(FRotator::ZeroRotator);
	}
}

void ATldmExhibitActor::TickPartAnimation(float DeltaSeconds)
{
	if (PartAnimTime < 0.f)
	{
		return;
	}
	PartAnimTime += DeltaSeconds;
	if (GunPivot && PartAnim.Equals(TEXT("Gun"), ESearchCase::IgnoreCase))
	{
		// Train to port, then starboard, then back to the bow.
		GunYaw = 40.f * FMath::Sin(PartAnimTime / PartAnimDuration * 2.f * PI);
		GunPivot->SetRelativeRotation(FRotator(0.f, GunYaw, 0.f));
	}
	if (PartAnimTime >= PartAnimDuration)
	{
		StopPartAnimation();
	}
}

bool ATldmExhibitActor::GetHotspotWorldLocation(int32 Index, FVector& OutLocation) const
{
	if (!Data.Hotspots.IsValidIndex(Index) || !SimRoot)
	{
		return false;
	}
	OutLocation = SimRoot->GetComponentTransform().TransformPosition(Data.Hotspots[Index].Offset);
	return true;
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

TArray<ETldmAction> ATldmExhibitActor::GetAvailableActions() const
{
	if (IsShip())
	{
		return { ETldmAction::Radar, ETldmAction::Sonar, ETldmAction::Patrol };
	}
	if (IsPlane())
	{
		return { ETldmAction::Rotor, ETldmAction::Flaps, ETldmAction::TakeOff, ETldmAction::Patrol };
	}
	return { ETldmAction::Rotor, ETldmAction::TakeOff, ETldmAction::Patrol };
}

void ATldmExhibitActor::TriggerAction(ETldmAction Action)
{
	switch (Action)
	{
	case ETldmAction::Rotor:
		bRotorOn = !bRotorOn;
		if (!bRotorOn)
		{
			bAirborne = false;
			bAutoPatrol = false;
		}
		break;
	case ETldmAction::TakeOff:
		if (!bAirborne)
		{
			bRotorOn = true; // Spool up first; altitude only rises once the rotor is at speed.
			bAirborne = true;
		}
		else
		{
			bAirborne = false;
			bAutoPatrol = false;
		}
		break;
	case ETldmAction::Radar:
		bRadarOn = !bRadarOn;
		break;
	case ETldmAction::Sonar:
		if (SonarRing)
		{
			SonarTime = 0.f;
			SonarRing->SetVisibility(true, true);
			if (UTldmGameInstance* GI = GetGameInstance<UTldmGameInstance>())
			{
				GI->PlaySound(ETldmSound::Sonar);
			}
		}
		break;
	case ETldmAction::Patrol:
		SetAutoPatrol(!bAutoPatrol);
		if (bAutoPatrol && IsPlane())
		{
			bRotorOn = true; // A circuit starts with a take-off run.
		}
		break;
	case ETldmAction::Flaps:
		bFlapsDown = !bFlapsDown;
		break;
	}
}

bool ATldmExhibitActor::IsActionActive(ETldmAction Action) const
{
	switch (Action)
	{
	case ETldmAction::Rotor:   return bRotorOn;
	case ETldmAction::TakeOff: return bAirborne;
	case ETldmAction::Radar:   return bRadarOn;
	case ETldmAction::Sonar:   return SonarTime >= 0.f;
	case ETldmAction::Patrol:  return bAutoPatrol;
	case ETldmAction::Flaps:   return bFlapsDown;
	}
	return false;
}

FString ATldmExhibitActor::GetActionLabel(ETldmAction Action, bool bActive) const
{
	switch (Action)
	{
	case ETldmAction::Rotor:   return IsPlane() ? TEXT("Engines") : TEXT("Rotor");
	case ETldmAction::TakeOff: return bActive ? TEXT("Land") : TEXT("Take off");
	case ETldmAction::Radar:   return TEXT("Radar");
	case ETldmAction::Sonar:   return TEXT("Sonar");
	case ETldmAction::Patrol:  return IsPlane() ? TEXT("Circuit") : TEXT("Patrol");
	case ETldmAction::Flaps:   return TEXT("Flaps");
	}
	return FString();
}

// ---------------------------------------------------------------------------
// Simulation
// ---------------------------------------------------------------------------

void ATldmExhibitActor::SetSimulationActive(bool bActive)
{
	bSimActive = bActive;
	if (!bActive)
	{
		Throttle = 0.f;
		Rudder = 0.f;
	}
}

void ATldmExhibitActor::SetSimInput(float InThrottle, float InRudder)
{
	Throttle = FMath::Clamp(InThrottle, 0.f, 1.f);
	Rudder = FMath::Clamp(InRudder, -1.f, 1.f);
}

void ATldmExhibitActor::SetAutoPatrol(bool bEnable)
{
	bAutoPatrol = bEnable;
}

void ATldmExhibitActor::CenterVehicle()
{
	bReturning = false;
	SimPosition = FVector2D::ZeroVector;
	Heading = 0.f;
	Speed = 0.f;
	Throttle = 0.f;
	Rudder = 0.f;
	bAutoPatrol = false;
	if (IsPlane())
	{
		// A plane cannot hover, so re-centring puts it back on the ground.
		bAirborne = false;
		Altitude = 0.f;
	}
}

float ATldmExhibitActor::GetSpeedKnots() const
{
	// Display scale only, close to each type's real top speed:
	// patrol vessel about 28 kn, Wasp about 104 kn, Twin Pioneer about 143 kn (165 mph).
	const float TopKnots = IsShip() ? 28.f : (IsPlane() ? 143.f : 104.f);
	return (Speed / MaxSpeed) * TopKnots;
}

float ATldmExhibitActor::GetHeadingDegrees() const
{
	return FRotator::ClampAxis(Heading);
}

float ATldmExhibitActor::GetSpeedFraction() const
{
	return FMath::Clamp(Speed / MaxSpeed, 0.f, 1.f);
}

// ---------------------------------------------------------------------------
// Mission markers
// ---------------------------------------------------------------------------

UStaticMeshComponent* ATldmExhibitActor::AddMarkerPart(USceneComponent* Parent, UStaticMesh* Mesh, const FVector& Location,
	const FVector& Scale, const FLinearColor& Color, const FRotator& Rotation)
{
	UStaticMeshComponent* Part = AddPart(Parent, Mesh, Location, Scale, Rotation, Color);
	Parts.Remove(Part); // markers have their own life cycle, separate from the model
	MarkerParts.Add(Part);
	Part->SetMaterial(0, GetMarkerMaterial(Color));
	return Part;
}

void ATldmExhibitActor::ShowMissionMarkers(const FTldmMission& Mission)
{
	ClearMissionMarkers();
	if (bPreview)
	{
		return;
	}
	const FLinearColor Buoy = C(232, 116, 40);
	const FLinearColor Aerial = TldmColors::GlassMute(); // gold is for the next step
	const FLinearColor Pad = C(220, 224, 228);
	const FLinearColor Target = C(196, 204, 212);

	FVector2D Previous = FVector2D::ZeroVector;
	for (const FTldmMissionStep& Step : Mission.Steps)
	{
		// Markers hang off ModelPivot, not SimRoot: they stay put while the vehicle moves among them,
		// and follow the visitor's pinch scale and rotation like the rest of the scene.
		const FVector2D Here(Step.Location.X, Step.Location.Y);
		USceneComponent* Root = AddPivot(ModelPivot, FVector(Step.Location.X, Step.Location.Y, 0.f));
		Pivots.Remove(Root);
		MarkerRoots.Add(Root);

		FLinearColor Color = Pad;
		if (Step.Type.Equals(TEXT("Reach"), ESearchCase::IgnoreCase) && Step.MinAltitude > 0.f)
		{
			// Aerial marker: a hoop of beads facing along the flight path, on a thin pole for depth.
			Color = Aerial;
			const float Z = Step.Location.Z > 0.0 ? static_cast<float>(Step.Location.Z) : MarkerAltitude;
			const float R = FMath::Max(6.f, Step.Radius * 0.6f);
			const FVector2D Dir = (Here - Previous).GetSafeNormal();
			const float Yaw = Dir.IsNearlyZero() ? 0.f : static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)));
			USceneComponent* Hoop = AddPivot(Root, FVector(0.f, 0.f, Z));
			Pivots.Remove(Hoop);
			MarkerRoots.Add(Hoop);
			Hoop->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
			for (int32 i = 0; i < 12; ++i)
			{
				const float A = 2.f * PI * i / 12.f;
				AddMarkerPart(Hoop, SphereMesh, FVector(0.f, R * FMath::Cos(A), R * FMath::Sin(A)), FVector(0.034f), Color);
			}
			AddMarkerPart(Root, CylinderMesh, FVector(0.f, 0.f, (Z - R) * 0.5f), FVector(0.009f, 0.009f, FMath::Max(0.01f, (Z - R) / 100.f)), Color)->ComponentTags.Add(MarkerShadeTag);
		}
		else if (Step.Type.Equals(TEXT("Reach"), ESearchCase::IgnoreCase))
		{
			// Channel buoy.
			Color = Buoy;
			AddMarkerPart(Root, CylinderMesh, FVector(0.f, 0.f, 5.f), FVector(0.05f, 0.05f, 0.10f), Color)->ComponentTags.Add(MarkerShadeTag);
			AddMarkerPart(Root, SphereMesh, FVector(0.f, 0.f, 11.f), FVector(0.045f), Color);
		}
		else if (Step.Type.Equals(TEXT("Radar"), ESearchCase::IgnoreCase))
		{
			// Target ship to find on radar.
			Color = Target;
			AddMarkerPart(Root, CubeMesh, FVector(0.f, 0.f, 3.f), FVector(0.26f, 0.07f, 0.06f), Color)->ComponentTags.Add(MarkerShadeTag);
			AddMarkerPart(Root, CubeMesh, FVector(-3.f, 0.f, 8.f), FVector(0.08f, 0.05f, 0.05f), Color);
		}
		else if (Step.Type.Equals(TEXT("Hover"), ESearchCase::IgnoreCase) || Step.Type.Equals(TEXT("Land"), ESearchCase::IgnoreCase))
		{
			// Flat pad the size of the target area, with a centre spot.
			const float D = FMath::Max(10.f, Step.Radius * 2.f) / 100.f;
			// Low for a plane, so its wheels do not sink in. Higher for a helicopter, to cover the "H" on the deck.
			const float PadZ = IsPlane() ? 0.f : 0.6f;
			AddMarkerPart(Root, CylinderMesh, FVector(0.f, 0.f, PadZ), FVector(D, D, 0.004f), Color);
			UStaticMeshComponent* Spot = AddMarkerPart(Root, CylinderMesh, FVector(0.f, 0.f, PadZ + (IsPlane() ? 0.05f : 0.3f)), FVector(D * 0.3f, D * 0.3f, 0.004f), C(36, 40, 46));
			Spot->ComponentTags.Add(KeepColorTag);
		}
		// TakeOff has no marker.
		MarkerColors.Add(Color);
		Previous = Here;
	}
	SetMissionStep(INDEX_NONE);
}

void ATldmExhibitActor::SetMissionStep(int32 ActiveStep)
{
	// MarkerRoots may hold extra hoop pivots; step roots are the ones attached to ModelPivot.
	int32 StepIndex = 0;
	for (USceneComponent* Root : MarkerRoots)
	{
		if (!Root || Root->GetAttachParent() != ModelPivot)
		{
			continue;
		}
		const bool bDone = ActiveStep != INDEX_NONE && StepIndex < ActiveStep;
		const bool bActive = StepIndex == ActiveStep;
		Root->SetVisibility(!bDone, true);
		TArray<USceneComponent*> MarkerChildren;
		Root->GetChildrenComponents(true, MarkerChildren);
		const FLinearColor Color = bActive ? C(250, 196, 72) : (MarkerColors.IsValidIndex(StepIndex) ? MarkerColors[StepIndex] : TldmColors::Brass());
		UMaterialInstanceDynamic* Bright = GetMarkerMaterial(Color);
		UMaterialInstanceDynamic* Dark = GetMarkerMaterial(FLinearColor(Color.R * MarkerShade, Color.G * MarkerShade, Color.B * MarkerShade));
		for (USceneComponent* Child : MarkerChildren)
		{
			// Keep the dark centre spot of pads; recolour everything else.
			UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Child);
			if (Mesh && !Mesh->ComponentHasTag(KeepColorTag))
			{
				Mesh->SetMaterial(0, Mesh->ComponentHasTag(MarkerShadeTag) ? Dark : Bright);
			}
		}
		++StepIndex;
	}
}

void ATldmExhibitActor::ClearMissionMarkers()
{
	for (UStaticMeshComponent* Part : MarkerParts)
	{
		if (Part) { Part->DestroyComponent(); }
	}
	for (USceneComponent* Root : MarkerRoots)
	{
		if (Root) { Root->DestroyComponent(); }
	}
	MarkerParts.Reset();
	MarkerRoots.Reset();
	MarkerColors.Reset();
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void ATldmExhibitActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;

	TickAnimations(DeltaSeconds);
	TickPartAnimation(DeltaSeconds);
	TickMovement(DeltaSeconds);
	TickEngineSound(DeltaSeconds);
}

void ATldmExhibitActor::TickEngineSound(float DeltaSeconds)
{
	if (!EngineAudio || !EngineAudio->Sound)
	{
		return;
	}
	// A ship's engines run while it is under command. Aircraft are heard whenever the rotor or propellers turn.
	const float Running = IsShip() ? ((bSimActive || bAutoPatrol || bReturning) ? 1.f : 0.f) : RotorSpeed;
	const float Effort = FMath::Max(bSimActive ? Throttle : 0.f, GetSpeedFraction());
	EngineEffort = FMath::FInterpTo(EngineEffort, Effort, DeltaSeconds, 2.5f);

	const UTldmGameInstance* GI = GetGameInstance<UTldmGameInstance>();
	float TargetVolume = 0.f;
	if (GI && GI->IsSoundEnabled())
	{
		TargetVolume = Running * FMath::Lerp(EngineIdleVolume, EngineFullVolume, EngineEffort)
			* ((bSimActive || bAutoPatrol) ? 1.f : EngineReadingShare) * GI->GetVolumeGain(ETldmVolume::Vehicles);
	}
	EngineVolume = FMath::FInterpTo(EngineVolume, TargetVolume, DeltaSeconds, 4.f);

	if (EngineVolume < 0.005f)
	{
		if (EngineAudio->IsPlaying())
		{
			EngineAudio->Stop();
		}
		return;
	}
	// A helicopter's rotor holds a nearly steady speed in flight, so its pitch changes least.
	float Pitch = 1.f;
	if (IsShip())
	{
		Pitch = FMath::Lerp(0.75f, 1.15f, EngineEffort);
	}
	else if (IsPlane())
	{
		Pitch = FMath::Lerp(0.65f, 1.1f, EngineEffort) * FMath::Lerp(0.65f, 1.f, RotorSpeed);
	}
	else
	{
		Pitch = FMath::Lerp(0.94f, 1.06f, EngineEffort) * FMath::Lerp(0.45f, 1.f, RotorSpeed);
	}
	EngineAudio->SetVolumeMultiplier(EngineVolume);
	EngineAudio->SetPitchMultiplier(Pitch);
	if (!EngineAudio->IsPlaying())
	{
		EngineAudio->Play();
	}
}

void ATldmExhibitActor::TickAnimations(float DeltaSeconds)
{
	// Rotor spools up and down over two seconds instead of snapping.
	RotorSpeed = FMath::FInterpConstantTo(RotorSpeed, bRotorOn ? 1.f : 0.f, DeltaSeconds, 0.5f);
	if (RotorPivot)
	{
		RotorPivot->AddLocalRotation(FRotator(0.f, RotorSpeed * 1080.f * DeltaSeconds, 0.f));
	}
	if (TailRotorPivot)
	{
		TailRotorPivot->AddLocalRotation(FRotator(RotorSpeed * 1600.f * DeltaSeconds, 0.f, 0.f));
	}

	for (USceneComponent* Prop : PropPivots)
	{
		if (Prop)
		{
			Prop->AddLocalRotation(FRotator(0.f, 0.f, RotorSpeed * 1500.f * DeltaSeconds));
		}
	}
	FlapAngle = FMath::FInterpConstantTo(FlapAngle, bFlapsDown ? FlapDownAngle : 0.f, DeltaSeconds, 30.f);
	if (FlapPivot)
	{
		FlapPivot->SetRelativeRotation(FRotator(FlapAngle, 0.f, 0.f));
	}

	if (IsPlane())
	{
		// Altitude for a plane is driven by airspeed in TickMovement.
	}
	else
	{
		const float TargetAltitude = (bAirborne && RotorSpeed > 0.8f) ? HoverAltitude : 0.f;
		Altitude = FMath::FInterpTo(Altitude, TargetAltitude, DeltaSeconds, 1.2f);
	}

	if (RadarPivot && bRadarOn)
	{
		RadarPivot->AddLocalRotation(FRotator(0.f, 120.f * DeltaSeconds, 0.f));
	}

	if (SonarRing && SonarTime >= 0.f)
	{
		SonarTime += DeltaSeconds;
		const float Alpha = SonarTime / SonarDuration;
		if (Alpha >= 1.f)
		{
			SonarTime = -1.f;
			SonarRing->SetVisibility(false, true);
		}
		else
		{
			// The circle lies on the water. The hull rolls and pitches, which would push one side of a wide circle under the sea.
			const FTransform Hull = SimRoot->GetRelativeTransform();
			FVector Bow = Hull.TransformPosition(SonarOrigin);
			Bow.Z = GetModelLift() + SonarOrigin.Z;
			SonarRing->SetRelativeTransform(FTransform(FRotator(0.f, Heading, 0.f), Bow).GetRelativeTransform(Hull));

			// The circle gets thinner on its way out, until it is gone.
			const float Radius = FMath::Lerp(5.f, 110.f, FMath::Sqrt(Alpha));
			const float Width = 2.f * (1.f - Alpha * Alpha); // stays wide for a while: thinner than a pixel it breaks up into dots
			const float Length = 2.f * (Radius + Width * 0.5f) * FMath::Tan(UE_PI / SonarDashCount);
			for (UStaticMeshComponent* Dash : SonarDashes)
			{
				Dash->SetRelativeLocation(Dash->GetRelativeRotation().Vector() * Radius);
				Dash->SetRelativeScale3D(FVector(Width / 100.f, Length / 100.f, 1.f));
			}
		}
	}
}

void ATldmExhibitActor::ReturnToStart()
{
	Throttle = 0.f;
	Rudder = 0.f;
	bAutoPatrol = false;
	const float Distance = static_cast<float>(SimPosition.Size());
	if (Distance < 1.f)
	{
		CenterVehicle();
		return;
	}
	bReturning = true;
	ReturnTime = 0.f;
	ReturnDuration = FMath::Clamp(Distance / ReturnCmPerSecond, ReturnMinSeconds, ReturnMaxSeconds);
	ReturnFrom = SimPosition;
	ReturnFromAltitude = Altitude;
}

void ATldmExhibitActor::TickReturnToStart(float DeltaSeconds)
{
	ReturnTime += DeltaSeconds;
	const float Share = FMath::Clamp(ReturnTime / ReturnDuration, 0.f, 1.f);
	const float Eased = FMath::SmoothStep(0.f, 1.f, Share); // gentle start and stop
	const FVector2D Previous = SimPosition;
	SimPosition = ReturnFrom * (1.f - Eased);

	// Face the way it travels, then swing round to face ahead for the next run.
	const FVector2D Travel = -ReturnFrom;
	const float TravelHeading = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Travel.Y, Travel.X)));
	Heading = FRotator::NormalizeAxis(FMath::FixedTurn(Heading, Share < 0.7f ? TravelHeading : 0.f, 540.f * DeltaSeconds));
	// Shown on the HUD as knots, so keep it within the vehicle's real top speed even on a fast return.
	Speed = FMath::Min(static_cast<float>(FVector2D::Distance(Previous, SimPosition)) / FMath::Max(DeltaSeconds, 0.001f), MaxSpeed);
	if (IsPlane())
	{
		Altitude = ReturnFromAltitude * (1.f - Eased); // glide down: a plane waits on the ground
	}

	if (IsPlane())
	{
		PosePlane(DeltaSeconds, 0.f, 0.f);
	}
	else
	{
		LastSimZ = Altitude + GetModelLift();
		SimRoot->SetRelativeLocationAndRotation(FVector(SimPosition.X, SimPosition.Y, LastSimZ), FRotator(0.f, Heading, 0.f));
	}
	if (Share >= 1.f)
	{
		CenterVehicle(); // exact start point; a helicopter keeps its height (only a plane is put down)
	}
}

void ATldmExhibitActor::TickMovement(float DeltaSeconds)
{
	if (bReturning)
	{
		if (Throttle > 0.05f || FMath::Abs(Rudder) > 0.05f || bAutoPatrol)
		{
			bReturning = false; // the visitor took the controls
		}
		else
		{
			TickBarrier(DeltaSeconds, false);
			TickReturnToStart(DeltaSeconds);
			return;
		}
	}
	if (IsPlane())
	{
		TickPlaneMovement(DeltaSeconds);
		return;
	}
	const bool bHeli = !IsShip();

	float EffThrottle = 0.f;
	float EffRudder = 0.f;
	if (bAutoPatrol)
	{
		// A steady throttle and rudder produce a calm circular patrol.
		EffThrottle = 0.55f;
		EffRudder = 0.45f;
	}
	else if (bSimActive)
	{
		EffThrottle = Throttle;
		EffRudder = Rudder;
	}

	if (bHeli && EffThrottle > 0.05f)
	{
		bRotorOn = true;
		bAirborne = true;
	}

	// Helicopters only move once they have lifted off.
	const float Lift = bHeli ? FMath::Clamp(Altitude / 20.f, 0.f, 1.f) : 1.f;
	Speed = FMath::FInterpTo(Speed, EffThrottle * MaxSpeed * Lift, DeltaSeconds, 1.5f);
	const float SpeedFactor = FMath::Clamp(Speed / MaxSpeed, 0.f, 1.f);

	// Ships need way on to turn. Helicopters can turn on the spot.
	const float TurnScale = bHeli ? 1.f : (0.25f + 0.75f * SpeedFactor);
	const bool bLeavingWater = IsInHarbour() && PastHarbour(SimPosition, HarbourTurnRoom) > 0.f;
	const bool bLeavingScene = bLiftWithScene && PastSceneLimit(SimPosition, SceneTurnRoom) > 0.f;
	if (!bLeavingWater && !bLeavingScene) // the helm cannot hold the vehicle against the quay or the limit of the scene
	{
		Heading += EffRudder * TurnRate * TurnScale * DeltaSeconds;
	}

	// Soft boundary keeps the vehicle in view: at the edge of the screen, or of its space in the virtual scene,
	// it turns back towards the middle. In the harbour it also turns back before the edge of the water.
	const FVector2D Home = bLeavingWater ? FVector2D::ZeroVector : GetViewHome();
	const bool bAtEdge = bLeavingWater || IsPastSoftBoundary(SimPosition, LastSimZ);
	TickBarrier(DeltaSeconds, bAtEdge);
	if (bAtEdge)
	{
		const FVector2D ToHome = Home - SimPosition;
		const float HomeHeading = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(ToHome.Y, ToHome.X)));
		Heading = FMath::FixedTurn(Heading, HomeHeading, 90.f * DeltaSeconds);
	}
	Heading = FRotator::NormalizeAxis(Heading);

	const float HeadingRad = FMath::DegreesToRadians(Heading);
	const FVector2D OldPos = SimPosition;
	SimPosition += FVector2D(FMath::Cos(HeadingRad), FMath::Sin(HeadingRad)) * Speed * DeltaSeconds;
	ApplyHardBoundary(OldPos, LastSimZ, Home);

	float Z = 0.f;
	float Pitch = 0.f;
	float Roll = 0.f;
	if (bHeli)
	{
		const float HoverBlend = Altitude / HoverAltitude;
		Z = Altitude + HoverBlend * 1.2f * FMath::Sin(Time * 2.f);
		Pitch = -8.f * SpeedFactor;              // Nose down when flying forward.
		Roll = 10.f * EffRudder * SpeedFactor;   // Bank into turns.
	}
	else
	{
		Z = 0.6f * FMath::Sin(Time * 1.6f);      // Gentle swell.
		Pitch = 0.8f * FMath::Sin(Time * 0.9f);
		Roll = 1.5f * FMath::Sin(Time * 1.1f) - 6.f * EffRudder * SpeedFactor; // Heel out of turns.
	}

	LastSimZ = Z + GetModelLift();
	SimRoot->SetRelativeLocationAndRotation(FVector(SimPosition.X, SimPosition.Y, LastSimZ), FRotator(Pitch, Heading, Roll));
}

void ATldmExhibitActor::TickPlaneMovement(float DeltaSeconds)
{
	// A fixed-wing aircraft needs airspeed to fly. On the ground it rolls along its heading;
	// it lifts off once speed passes the lift-off speed, which is much lower with flaps down.
	float EffThrottle = 0.f;
	float EffRudder = 0.f;
	if (bAutoPatrol)
	{
		EffThrottle = 0.75f;
		EffRudder = bAirborne ? 0.4f : 0.f; // straight take-off run, then a left-hand circuit
		bRotorOn = true;
	}
	else if (bSimActive)
	{
		EffThrottle = Throttle;
		EffRudder = Rudder;
		if (EffThrottle > 0.05f)
		{
			bRotorOn = true;
		}
	}
	else if (bAirborne)
	{
		// Explore mode: hold a gentle orbit at a speed that keeps it flying, which is higher with the flaps up.
		EffThrottle = FMath::Max(PlaneMinAirSpeed, bFlapsDown ? PlaneLiftOffFlaps : PlaneLiftOffClean) + 0.1f;
		EffRudder = 0.35f;
	}

	// The Take off button sets bAirborne as a request. Treat it as full power until the wheels leave.
	const bool bOnGround = Altitude < 1.f;
	if (bAirborne && bOnGround)
	{
		EffThrottle = FMath::Max(EffThrottle, 0.9f);
	}
	if (RotorSpeed < 0.6f)
	{
		EffThrottle = 0.f; // engines still spooling up
	}

	const float LiftOff = bFlapsDown ? PlaneLiftOffFlaps : PlaneLiftOffClean;
	float TargetSpeed = EffThrottle * MaxSpeed;
	if (bAirborne && !bOnGround)
	{
		// Never slower than it can fly with these flaps, so it stays up until the visitor lands it.
		TargetSpeed = FMath::Max(TargetSpeed, FMath::Max(PlaneMinAirSpeed, LiftOff + 0.05f) * MaxSpeed);
	}
	Speed = FMath::FInterpTo(Speed, TargetSpeed, DeltaSeconds, bOnGround ? 0.9f : 1.5f);
	const float SpeedFactor = FMath::Clamp(Speed / MaxSpeed, 0.f, 1.f);

	// Wheels leave the ground automatically once there is enough speed.
	if (!bAirborne && bOnGround && SpeedFactor >= LiftOff && EffThrottle > 0.5f)
	{
		bAirborne = true;
	}
	const bool bClimbing = bAirborne && SpeedFactor >= LiftOff * 0.95f;
	const float TargetAltitude = bClimbing ? PlaneAltitude : 0.f;
	const float PrevAltitude = Altitude;
	Altitude = FMath::FInterpConstantTo(Altitude, TargetAltitude, DeltaSeconds, bClimbing ? 9.f : 7.f);
	const float ClimbRate = (Altitude - PrevAltitude) / FMath::Max(DeltaSeconds, 0.001f);

	// Planes turn with airspeed. On the ground, steering is limited to taxi turns.
	const float TurnScale = bOnGround ? 0.5f * SpeedFactor : (0.4f + 0.6f * SpeedFactor);
	if (!bLiftWithScene || PastSceneLimit(SimPosition, SceneTurnRoom) <= 0.f) // as above: the helm cannot hold it at the limit
	{
		Heading += EffRudder * TurnRate * TurnScale * DeltaSeconds;
	}

	const FVector2D Home = GetViewHome();
	const bool bAtEdge = IsPastSoftBoundary(SimPosition, LastSimZ);
	TickBarrier(DeltaSeconds, bAtEdge);
	if (bAtEdge)
	{
		const FVector2D ToHome = Home - SimPosition;
		const float HomeHeading = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(ToHome.Y, ToHome.X)));
		Heading = FMath::FixedTurn(Heading, HomeHeading, (bOnGround ? 60.f : 90.f) * DeltaSeconds);
	}
	Heading = FRotator::NormalizeAxis(Heading);

	const float HeadingRad = FMath::DegreesToRadians(Heading);
	const FVector2D OldPos = SimPosition;
	SimPosition += FVector2D(FMath::Cos(HeadingRad), FMath::Sin(HeadingRad)) * Speed * DeltaSeconds;
	ApplyHardBoundary(OldPos, LastSimZ, Home);

	PosePlane(DeltaSeconds, ClimbRate, EffRudder);
}

void ATldmExhibitActor::PosePlane(float DeltaSeconds, float ClimbRate, float RudderShare)
{
	// Tail down at rest, tail up as the take-off run builds speed, nose up while climbing,
	// banked in turns once flying.
	const float LiftOff = bFlapsDown ? PlaneLiftOffFlaps : PlaneLiftOffClean;
	const float SpeedFactor = FMath::Clamp(Speed / MaxSpeed, 0.f, 1.f);
	const float AirBlend = FMath::Clamp(Altitude / 6.f, 0.f, 1.f);
	const float TailUp = FMath::Clamp(SpeedFactor / LiftOff, 0.f, 1.f);
	const float TargetPitch = Data.GroundPitch * (1.f - TailUp) * (1.f - AirBlend)
		+ FMath::Clamp(ClimbRate * 0.6f, -6.f, 8.f) * AirBlend;
	const float TargetRoll = 22.f * RudderShare * SpeedFactor * AirBlend;
	PlanePitch = FMath::FInterpTo(PlanePitch, TargetPitch, DeltaSeconds, PlaneAttitudeEase);
	PlaneRoll = FMath::FInterpTo(PlaneRoll, TargetRoll, DeltaSeconds, PlaneAttitudeEase);

	LastSimZ = Altitude + AirBlend * 0.8f * FMath::Sin(Time * 1.3f) + GetModelLift();
	// The model turns around its middle, so lower it to keep the main wheels on the ground while the tail is down.
	const float WheelLift = Data.GroundWheelX * FMath::Sin(FMath::DegreesToRadians(PlanePitch)) * (1.f - AirBlend);
	SimRoot->SetRelativeLocationAndRotation(FVector(SimPosition.X, SimPosition.Y, LastSimZ - WheelLift), FRotator(PlanePitch, Heading, PlaneRoll));
}

// ---------------------------------------------------------------------------
// View boundary and mission zoom
// ---------------------------------------------------------------------------

float ATldmExhibitActor::GetViewOverflow(const FVector& ModelPoint) const
{
	const APlayerController* PC = bPreview ? nullptr : UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return -1.f;
	}
	int32 SizeX = 0;
	int32 SizeY = 0;
	PC->GetViewportSize(SizeX, SizeY);
	if (SizeX <= 0 || SizeY <= 0)
	{
		return -1.f;
	}
	FVector2D Screen;
	const FVector World = ModelPivot->GetComponentTransform().TransformPosition(ModelPoint);
	if (!PC->ProjectWorldLocationToScreen(World, Screen, false))
	{
		return 100.f; // behind the camera
	}
	// One measure for both axes (share of the width), so the margin is the same width on every edge.
	const double Dx = FMath::Max3(0.0, -Screen.X, Screen.X - SizeX);
	const double Dy = FMath::Max3(0.0, -Screen.Y, Screen.Y - SizeY);
	return static_cast<float>(FMath::Max(Dx, Dy) / SizeX);
}

FVector2D ATldmExhibitActor::GetViewHome() const
{
	if (bLiftWithScene)
	{
		return FVector2D::ZeroVector;
	}
	// The start point while it is on screen. When the phone has moved away from it, the floor under
	// the middle of the screen, so the vehicle always comes back into view.
	if (GetViewOverflow(FVector::ZeroVector) <= 0.f)
	{
		return FVector2D::ZeroVector;
	}
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	int32 SizeX = 0;
	int32 SizeY = 0;
	if (PC)
	{
		PC->GetViewportSize(SizeX, SizeY);
	}
	FVector Origin;
	FVector Direction;
	if (!PC || SizeX <= 0 || SizeY <= 0 || !PC->DeprojectScreenPositionToWorld(SizeX * 0.5f, SizeY * 0.5f, Origin, Direction))
	{
		return FVector2D::ZeroVector;
	}
	// Where the line through the middle of the screen meets the model's floor.
	const FTransform Pivot = ModelPivot->GetComponentTransform();
	const FVector Up = Pivot.GetUnitAxis(EAxis::Z);
	const double Denom = FVector::DotProduct(Direction, Up);
	if (Denom > -0.05)
	{
		return FVector2D::ZeroVector; // looking level or upwards: the floor is not under the middle
	}
	const double T = FVector::DotProduct(Pivot.GetLocation() - Origin, Up) / Denom;
	if (T <= 0.0)
	{
		return FVector2D::ZeroVector;
	}
	const FVector Local = Pivot.InverseTransformPosition(Origin + Direction * T);
	FVector2D Home(Local.X, Local.Y);
	const float HalfRange = 0.5f * MaxRangeCm / FMath::Max(UserScale, 0.01f);
	if (Home.Size() > HalfRange)
	{
		Home = Home.GetSafeNormal() * HalfRange;
	}
	return Home;
}

float ATldmExhibitActor::PastSceneLimit(const FVector2D& Pos, float Room) const
{
	const bool bDeck = !IsShip() && !IsPlane();
	float Past = static_cast<float>(Pos.Size()) - ((bDeck ? DeckRadius : SceneRadius) - Room);
	if (bDeck)
	{
		// The hangar stands at the front of the deck, which lies at an angle to the helicopter's own axes.
		Past = FMath::Max(Past, static_cast<float>(Pos.GetRotated(DeckYaw).X) - (DeckHangarX - Room));
	}
	return Past;
}

bool ATldmExhibitActor::IsPastSoftBoundary(const FVector2D& Pos, float Z) const
{
	if (bLiftWithScene)
	{
		return PastSceneLimit(Pos, SceneTurnRoom) > 0.f; // the camera follows, so the edge of the screen does not matter
	}
	// The turn must start before the hard range, or a vehicle held at the range never turns and stays stuck.
	if (Pos.Size() > RangeTurnShare * MaxRangeCm / FMath::Max(UserScale, 0.01f))
	{
		return true;
	}
	const float Overflow = GetViewOverflow(FVector(Pos.X, Pos.Y, Z));
	if (Overflow < 0.f)
	{
		return Pos.Size() > BoundaryRadius; // no camera view: the fixed circle
	}
	return Overflow > ViewSoftMargin;
}

void ATldmExhibitActor::ApplyHardBoundary(const FVector2D& OldPos, float Z, const FVector2D& Home)
{
	const float Overflow = bLiftWithScene ? 0.f : GetViewOverflow(FVector(SimPosition.X, SimPosition.Y, Z));
	const bool bPastHard = bLiftWithScene ? PastSceneLimit(SimPosition, 0.f) > 0.f
		: Overflow < 0.f
		? SimPosition.Size() > BoundaryRadius * 1.25f
		: (Overflow > ViewHardMargin || SimPosition.Size() > MaxRangeCm / FMath::Max(UserScale, 0.01f));
	// Moving back towards the view is always allowed, so moving the phone never traps the vehicle.
	if (bPastHard && FVector2D::DistSquared(SimPosition, Home) > FVector2D::DistSquared(OldPos, Home))
	{
		SimPosition = OldPos; // holds at the edge until the soft boundary has turned it back
	}
	// The quay and the ships do not give way, not even on the way back to the start.
	if (IsInHarbour() && PastHarbour(SimPosition, 0.f) > FMath::Max(0.f, PastHarbour(OldPos, 0.f)))
	{
		SimPosition = OldPos;
	}
}

FVector2D ATldmExhibitActor::FindBarrier(float& OutRoom) const
{
	const FVector2D Outward = SimPosition.GetSafeNormal();
	if (IsInHarbour() && PastHarbour(SimPosition, HarbourTurnRoom) > 0.f)
	{
		OutRoom = HarbourTurnRoom;
		return SimPosition.Size() > HarbourRadius - HarbourTurnRoom ? Outward : FVector2D(0.0, -1.0); // the quay lies along X
	}
	if (bLiftWithScene)
	{
		OutRoom = SceneTurnRoom;
		if (!IsShip() && !IsPlane())
		{
			const double ToHangar = SimPosition.GetRotated(DeckYaw).X - DeckHangarX;
			if (ToHangar > SimPosition.Size() - DeckRadius)
			{
				return FVector2D(1.0, 0.0).GetRotated(-DeckYaw);
			}
		}
		return Outward;
	}
	OutRoom = 8.f;
	const FVector2D FromHome = SimPosition - GetViewHome();
	return FromHome.GetSafeNormal();
}

float ATldmExhibitActor::AddBarrierPoints(TArray<FVector>& OutPoints) const
{
	if (BarrierTime < 0.f || BarrierPosts.Num() == 0)
	{
		return 0.f;
	}
	const int32 Middle = BarrierPosts.Num() / 2;
	for (const int32 i : { Middle - 2, Middle, Middle + 2 })
	{
		FVector Post = BarrierPosts[i]->GetRelativeLocation();
		Post.Z = i == Middle ? BarrierTop : LastSimZ;
		OutPoints.Add(Post);
	}
	return FMath::SmoothStep(0.f, 0.45f, BarrierTime) * (1.f - FMath::SmoothStep(0.45f, BarrierSeconds, BarrierTime));
}

void ATldmExhibitActor::BuildBarrier()
{
	// Made with the vehicle and hidden, so their material is ready before the first meeting with an edge.
	for (int32 i = 0; i < BarrierPostCount; ++i)
	{
		UStaticMeshComponent* Post = AddPart(ModelPivot, CubeMesh, FVector::ZeroVector, FVector(0.01f), FRotator::ZeroRotator, TldmColors::Barrier(), false);
		Parts.Remove(Post); // not a part of the vehicle
		Post->SetVisibility(false);
		Post->SetMaterial(0, GetMarkerMaterial(TldmColors::Barrier()));
		BarrierPosts.Add(Post);
	}
	// A material is only prepared once something is drawn with it, and until then it is black. So one post, far too small
	// to see, stands over the vehicle until it has been drawn (TickBarrier hides it).
	BarrierPosts[0]->SetRelativeLocation(FVector(0.f, 0.f, 2.f * PivotHeight + 2.f));
	BarrierPosts[0]->SetRelativeScale3D(FVector(0.00002f));
	BarrierPosts[0]->SetVisibility(true);
	bBarrierDrawn = false;
}

void ATldmExhibitActor::TickBarrier(float DeltaSeconds, bool bAtEdge)
{
	if (bAtEdge && BarrierTime < 0.f && bSimActive && !bAutoPatrol && !bPreview && Speed > 1.f)
	{
		float Room = 0.f;
		const FVector2D Out = FindBarrier(Room);
		const float HeadingRad = FMath::DegreesToRadians(Heading);
		if (FVector2D::DotProduct(Out, FVector2D(FMath::Cos(HeadingRad), FMath::Sin(HeadingRad))) > 0.1) // not while it is already leaving the edge
		{
			++BarrierHits;
			BarrierTime = 0.f;

			// The fence stands just ahead of the hull, along the edge.
			double Reach = 0.0;
			for (const FVector& Point : Outline)
			{
				Reach = FMath::Max(Reach, FVector2D(Point.X, Point.Y).Size());
			}
			const FVector2D Middle = SimPosition + Out * (Reach + Room * 0.6f);
			const FVector2D Along(-Out.Y, Out.X);
			const bool bRound = FVector2D::DotProduct(Out, SimPosition.GetSafeNormal()) > 0.999;
			const double Radius = FMath::Max(Middle.Size(), 1.0);
			const float Foot = GetModelLift() + (IsShip() ? 4.5f : FMath::Max(Altitude - 4.f, 0.f));
			BarrierTop = Foot + BarrierHeight;
			for (int32 i = 0; i < BarrierPosts.Num(); ++i)
			{
				const double Step = (i - (BarrierPosts.Num() - 1) * 0.5) * BarrierSpacing;
				FVector2D At = Middle + Along * Step;
				FVector2D Facing = Out;
				if (bRound)
				{
					Facing = Out.GetRotated(FMath::RadiansToDegrees(Step / Radius));
					At = Facing * Radius;
				}
				BarrierPosts[i]->SetRelativeScale3D(FVector(BarrierDepth / 100.f, BarrierWidth / 100.f, 0.f)); // grows from its foot below
				BarrierPosts[i]->SetRelativeLocationAndRotation(FVector(At.X, At.Y, Foot), FRotator(0.f, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X))), 0.f));
			}

			// For the glow at the edge of the screen (UTldmARScreen).
			if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
			{
				const FTransform Pivot = ModelPivot->GetComponentTransform();
				const FVector2D Ahead = SimPosition + Out * 10.0;
				FVector2D From;
				FVector2D To;
				if (PC->ProjectWorldLocationToScreen(Pivot.TransformPosition(FVector(SimPosition.X, SimPosition.Y, LastSimZ)), From, false)
					&& PC->ProjectWorldLocationToScreen(Pivot.TransformPosition(FVector(Ahead.X, Ahead.Y, LastSimZ)), To, false))
				{
					const FVector2D Way = To - From;
					BarrierSide = FMath::Abs(Way.X) >= FMath::Abs(Way.Y) ? (Way.X < 0.0 ? 0 : 1) : (Way.Y < 0.0 ? 2 : 3);
				}
			}
		}
	}
	if (BarrierTime < 0.f)
	{
		if (!bBarrierDrawn && BarrierPosts.Num() > 0 && BarrierPosts[0]->WasRecentlyRendered(0.1f))
		{
			bBarrierDrawn = true;
			BarrierPosts[0]->SetVisibility(false);
		}
		return;
	}

	BarrierTime += DeltaSeconds;
	const float Middle = (BarrierPosts.Num() - 1) * 0.5f;
	for (int32 i = 0; i < BarrierPosts.Num(); ++i)
	{
		// It springs up where the vehicle meets it and runs outwards along the edge, lower and lower.
		const float Out = FMath::Abs(i - Middle);
		const float Age = BarrierTime - Out * BarrierRipple;
		const float Life = BarrierSeconds - Middle * BarrierRipple;
		const float Rise = FMath::SmoothStep(0.f, 0.12f, Age) * (1.f - FMath::SmoothStep(Life * 0.45f, Life, Age));
		const float Height = BarrierHeight * (1.f - 0.75f * Out / FMath::Max(Middle, 1.f)) * Rise;
		UStaticMeshComponent* Post = BarrierPosts[i];
		Post->SetVisibility(Height > 0.1f);
		FVector At = Post->GetRelativeLocation();
		// The mesh is centred, so the foot is kept by moving it up half its height.
		At.Z += 0.5f * (Height - static_cast<float>(Post->GetRelativeScale3D().Z) * 100.f);
		Post->SetRelativeLocation(At);
		Post->SetRelativeScale3D(FVector(BarrierDepth / 100.f, BarrierWidth / 100.f, Height / 100.f));
	}
	if (BarrierTime >= BarrierSeconds)
	{
		BarrierTime = -1.f;
		for (UStaticMeshComponent* Post : BarrierPosts)
		{
			Post->SetVisibility(false);
		}
	}
}

bool ATldmExhibitActor::ArePointsOnScreen(const TArray<FVector>& ModelPoints, const FBox2D& ScreenRect) const
{
	const APlayerController* PC = bPreview ? nullptr : UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return true;
	}
	const FTransform Pivot = ModelPivot->GetComponentTransform();
	for (const FVector& Point : ModelPoints)
	{
		FVector2D Screen;
		if (!PC->ProjectWorldLocationToScreen(Pivot.TransformPosition(Point), Screen, false) || !ScreenRect.IsInside(Screen))
		{
			return false;
		}
	}
	return true;
}

bool ATldmExhibitActor::FitPointsToScreen(const TArray<FVector>& ModelPoints, const FBox2D& ScreenRect, float& OutScale)
{
	OutScale = UserScale;
	const APlayerController* PC = bPreview ? nullptr : UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || ModelPoints.Num() == 0)
	{
		return true;
	}
	const float Original = UserScale;
	auto Fits = [this, &ModelPoints, &ScreenRect](float Scale)
	{
		SetUserScale(Scale);
		return ArePointsOnScreen(ModelPoints, ScreenRect);
	};

	bool bAllFit = true;
	if (!Fits(Original))
	{
		constexpr float MinScale = 0.25f;
		if (!Fits(MinScale))
		{
			OutScale = MinScale;
			bAllFit = false;
		}
		else
		{
			// Shrinking pulls every point towards the model's base, so a binary search finds the largest fit.
			float Lo = MinScale;
			float Hi = Original;
			for (int32 i = 0; i < 10; ++i)
			{
				const float Mid = 0.5f * (Lo + Hi);
				if (Fits(Mid))
				{
					Lo = Mid;
				}
				else
				{
					Hi = Mid;
				}
			}
			OutScale = Lo;
		}
	}
	SetUserScale(Original);
	return bAllFit;
}
