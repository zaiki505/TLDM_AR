#include "AR/TldmReticle.h"
#include "AR/TldmColors.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 DashCount = 12;
	constexpr float RingRadius = 9.f; // cm
}

ATldmReticle::ATldmReticle()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	BaseMaterial = MaterialFinder.Object;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Spinner = CreateDefaultSubobject<USceneComponent>(TEXT("Spinner"));
	Spinner->SetupAttachment(Root);

	auto SetupMesh = [](UStaticMeshComponent* Comp)
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetGenerateOverlapEvents(false);
	};

	// A dashed ring reads well on busy real-world surfaces and costs almost nothing.
	for (int32 i = 0; i < DashCount; ++i)
	{
		const FName Name(*FString::Printf(TEXT("Dash%d"), i));
		UStaticMeshComponent* Dash = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Dash->SetupAttachment(Spinner);
		Dash->SetStaticMesh(CubeFinder.Object);
		const float Angle = (360.f / DashCount) * i;
		const FVector Dir = FRotator(0.f, Angle, 0.f).Vector();
		Dash->SetRelativeLocation(Dir * RingRadius);
		Dash->SetRelativeRotation(FRotator(0.f, Angle + 90.f, 0.f));
		Dash->SetRelativeScale3D(FVector(0.035f, 0.012f, 0.004f));
		SetupMesh(Dash);
		Dashes.Add(Dash);
	}

	Dot = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Dot"));
	Dot->SetupAttachment(Root);
	Dot->SetStaticMesh(CylinderFinder.Object);
	Dot->SetRelativeScale3D(FVector(0.025f, 0.025f, 0.003f));
	SetupMesh(Dot);
}

void ATldmReticle::BeginPlay()
{
	Super::BeginPlay();

	if (BaseMaterial)
	{
		RingMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		for (UStaticMeshComponent* Dash : Dashes)
		{
			Dash->SetMaterial(0, RingMaterial);
		}
		Dot->SetMaterial(0, RingMaterial);
	}
	bValid = true;     // Force the first SetValid call to apply a colour.
	SetValid(false);
}

void ATldmReticle::SetValid(bool bInValid)
{
	if (bValid == bInValid)
	{
		return;
	}
	bValid = bInValid;
	if (RingMaterial)
	{
		RingMaterial->SetVectorParameterValue(TEXT("Color"), bValid ? TldmColors::Brass() : TldmColors::White());
	}
}

void ATldmReticle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;

	// Slow spin while searching, gentle breathing pulse once locked.
	Spinner->AddLocalRotation(FRotator(0.f, (bValid ? 25.f : 70.f) * DeltaSeconds, 0.f));
	const float Pulse = bValid ? 1.f + 0.08f * FMath::Sin(Time * 4.f) : 1.f;
	Spinner->SetRelativeScale3D(FVector(Pulse, Pulse, 1.f));
}
