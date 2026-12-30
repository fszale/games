#include "RFELane.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFESoldier.h"
#include "RFETargets.h"
#include "RFETuning.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

// Interactables

ARFEInteractable::ARFEInteractable()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

bool ARFEInteractable::LookedAt(const FVector& From, const FVector& Direction, float MaxDistance, float& OutDistance) const
{
	const FTransform& T = GetActorTransform();
	const FVector A = T.InverseTransformPosition(From);
	const FVector B = T.InverseTransformPosition(From + Direction * MaxDistance);
	const FBox Box(-HalfSize, HalfSize);
	FVector At = A, Normal;
	float Time = 0.f;
	if (!Box.IsInside(A) && !FMath::LineExtentBoxIntersection(Box, A, B, FVector::ZeroVector, At, Normal, Time)) { return false; }
	OutDistance = FVector::Dist(A, At);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFELook), false, this);
	Params.AddIgnoredActor(GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr);
	const FVector Point = T.TransformPosition(At);
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, Point - Direction * 4.f, ECC_Visibility, Params);
}

void ARFERack::Setup(ERFEKit InKit)
{
	Kit = InKit;
	UMaterialInstanceDynamic* Dark = RFEParts::Material(this, RFEColor::Suit());
	UMaterialInstanceDynamic* Teal = RFEParts::Material(this, RFEColor::Petrol());
	UMaterialInstanceDynamic* Copper = RFEParts::Material(this, RFEColor::Copper(), 0.3f);
	UMaterialInstanceDynamic* Bone = RFEParts::Material(this, RFEColor::Bone());
	auto Add = [&](ERFEShape S, FVector L, FVector Size, UMaterialInstanceDynamic* M, FRotator R = FRotator::ZeroRotator)
	{
		RFEParts::Add(this, RootComponent, S, L, Size, R, M);
	};
	Add(ERFEShape::Cube, FVector(-4, 0, 0), FVector(6, 84, 90), Dark);
	Add(ERFEShape::Cube, FVector(0, 0, 48), FVector(8, 84, 5), RFEParts::Material(this, RFEColor::Saffron(), 0.6f));
	switch (Kit)
	{
	case ERFEKit::Tine:
		Add(ERFEShape::Cube, FVector(8, 0, 0), FVector(7, 40, 10), Teal);
		Add(ERFEShape::Cube, FVector(8, 28, 1), FVector(5, 26, 5), Dark);
		Add(ERFEShape::Cube, FVector(8, 4, -11), FVector(5, 8, 14), Dark);
		Add(ERFEShape::Cube, FVector(8, 32, 8), FVector(3, 2, 8), Copper);
		break;
	case ERFEKit::Kiln:
		Add(ERFEShape::Cylinder, FVector(10, 0, 4), FVector(13, 13, 54), Teal, FRotator(0, 0, 90));
		Add(ERFEShape::Cone, FVector(10, 33, 4), FVector(15, 15, 15), Copper, FRotator(0, 0, 90));
		Add(ERFEShape::Sphere, FVector(12, -10, -14), FVector(22), Bone);
		break;
	default:
		Add(ERFEShape::Cube, FVector(10, -8, 0), FVector(15, 34, 18), Teal);
		Add(ERFEShape::Cube, FVector(10, 22, 5), FVector(4, 28, 4), Copper);
		Add(ERFEShape::Cube, FVector(10, 18, -5), FVector(4, 20, 4), Copper);
		break;
	}
}

float ARFERack::HoldTime() const { return URFETuning::Get().RackExchangeTime; }

FString ARFERack::Prompt(const ARFESoldier& Soldier) const
{
	const TCHAR* Verb = Soldier.Kit->GetKind() == Kit ? TEXT("Restock") : TEXT("Take");
	return FString::Printf(TEXT("Hold E   %s %s"), Verb, URFEKit::Name(Kit));
}

void ARFERack::Use(ARFESoldier& Soldier)
{
	Soldier.Kit->Equip(Kit);
	ARFEFx::Play2D(this, TEXT("S_Equip"), 0.8f);
}

void ARFEDrillSwitch::BeginPlay()
{
	Super::BeginPlay();
	HalfSize = FVector(16, 24, 28);
	Lamp = RFEParts::Material(this, RFEColor::Coral(), 3.f);
	RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector::ZeroVector, FVector(10, 40, 50), FRotator::ZeroRotator, RFEParts::Material(this, RFEColor::Petrol()));
	RFEParts::Add(this, RootComponent, ERFEShape::Sphere, FVector(8, 0, 10), FVector(14), FRotator::ZeroRotator, Lamp);
}

void ARFEDrillSwitch::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	if (Lamp && Game) { Lamp->SetScalarParameterValue(TEXT("Glow"), Game->IsIncomingFireOn() ? 5.f : 0.f); }
}

FString ARFEDrillSwitch::Prompt(const ARFESoldier&) const
{
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	return FString::Printf(TEXT("E   Turn practice fire %s"), Game && Game->IsIncomingFireOn() ? TEXT("off") : TEXT("on"));
}

void ARFEDrillSwitch::Use(ARFESoldier&)
{
	if (ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>()) { Game->SetIncomingFire(!Game->IsIncomingFireOn()); }
	ARFEFx::Play2D(this, TEXT("S_Equip"), 0.6f, 1.4f);
}

// Seam. Local X points out of the bunker. The breach is 70 wide and 70 high.

void ARFESeam::BeginPlay()
{
	Super::BeginPlay();
	HalfSize = FVector(22, 42, 42);
	Edge = RFEParts::Material(this, RFEColor::Copper(), 0.5f);
	UMaterialInstanceDynamic* Bone = RFEParts::Material(this, RFEColor::Bone());
	for (const float Side : { -1.f, 1.f })
	{
		RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(0, Side * 37, 0), FVector(36, 5, 80), FRotator(0, 0, Side * 4), Edge);
		RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(0, 0, Side * 37), FVector(36, 76, 5), FRotator(0, 0, Side * 3), Edge);
	}
	for (int32 i = 0; i < Slats; ++i)
	{
		const float Z = -35.f + (i + 0.5f) * 70.f / Slats;
		Strips.Add(RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(0, 0, Z), FVector(16, 70, 70.f / Slats), FRotator::ZeroRotator, Bone, true));
	}
	Plate = RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(24, 0, 0), FVector(7, 96, 96), FRotator(0, 0, 3), RFEParts::Material(this, RFEColor::Saffron(), 0.1f), true);
	Refresh();
}

void ARFESeam::Refresh()
{
	// Each closed strip is real cover. Integrity 40 leaves the breach fully open.
	const int32 Closed = FMath::FloorToInt32((Integrity - Start) / (100.f - Start) * Slats + 0.001f);
	for (int32 i = 0; i < Strips.Num(); ++i)
	{
		const bool bOn = i < Closed;
		Strips[i]->SetVisibility(bOn);
		Strips[i]->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	Plate->SetVisibility(HasPlate());
	Plate->SetCollisionEnabled(HasPlate() ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

FVector ARFESeam::WeldPoint() const
{
	const float Done = FMath::Clamp((Integrity - Start) / (100.f - Start), 0.f, 1.f);
	const float Across = FMath::Sin(GetWorld()->GetTimeSeconds() * 2.4f) * 30.f;
	return GetActorTransform().TransformPosition(FVector(0, Across, -35.f + 70.f * Done));
}

void ARFESeam::Weld(float Amount)
{
	const float Before = Integrity;
	Integrity = FMath::Min(100.f, Integrity + Amount);
	Heat = 1.f;
	if (Before < 100.f && Integrity >= 100.f) { ARFEFx::Play(this, TEXT("S_Seal"), GetActorLocation(), 1.f); }
	Refresh();
}

void ARFESeam::Brace(float Seconds)
{
	PlateLeft = Seconds;
	ARFEFx::Play(this, TEXT("S_Brace"), GetActorLocation(), 1.f);
	Refresh();
}

void ARFESeam::Break()
{
	Integrity = Start;
	PlateLeft = 0.f;
	Refresh();
}

void ARFESeam::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Heat = FMath::Max(0.f, Heat - DeltaSeconds * 0.7f);
	Edge->SetScalarParameterValue(TEXT("Glow"), Integrity >= 100.f ? Heat : 0.4f + Heat * 1.6f);
	if (PlateLeft > 0.f)
	{
		PlateLeft -= DeltaSeconds;
		if (PlateLeft <= 0.f)
		{
			PlateLeft = 0.f;
			ARFEFx::Play(this, TEXT("S_Impact"), GetActorLocation(), 1.f, 0.6f);
			Refresh();
		}
	}
}

// Map

ARFESingingCut::ARFESingingCut()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-23.f, 62.f, 0.f));
	Sun->SetIntensity(5.f);
	Sun->SetLightColor(FLinearColor(0.80f, 0.88f, 1.f));
	Sun->SetAtmosphereSunLight(true);

	Sky = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);

	SkyFill = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyFill"));
	SkyFill->SetupAttachment(RootComponent);
	SkyFill->SetMobility(EComponentMobility::Movable);
	SkyFill->bRealTimeCapture = true;
	SkyFill->SetIntensity(1.8f);

	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent);
	Haze->SetFogDensity(0.012f);
	Haze->SetFogHeightFalloff(0.12f);
	Haze->SetFogInscatteringColor(FLinearColor(0.20f, 0.27f, 0.36f));

	Grade = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Grade"));
	Grade->SetupAttachment(RootComponent);
	Grade->bUnbound = true;
	FPostProcessSettings& P = Grade->Settings;
	P.bOverride_MotionBlurAmount = true;
	P.MotionBlurAmount = 0.f;
	P.bOverride_BloomIntensity = true;
	P.BloomIntensity = 0.45f;
	P.bOverride_VignetteIntensity = true;
	P.VignetteIntensity = 0.3f;
	// A narrow exposure range keeps the salt readable from inside a dark bunker.
	P.bOverride_AutoExposureMinBrightness = true;
	P.bOverride_AutoExposureMaxBrightness = true;
	P.AutoExposureMinBrightness = 0.35f;
	P.AutoExposureMaxBrightness = 1.6f;
	P.bOverride_AutoExposureSpeedUp = true;
	P.bOverride_AutoExposureSpeedDown = true;
	P.AutoExposureSpeedUp = 6.f;
	P.AutoExposureSpeedDown = 4.f;
}

void ARFESingingCut::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build();
}

void ARFESingingCut::Block(const FVector& Min, const FVector& Max, UMaterialInstanceDynamic* Mat, bool bSolid)
{
	Built.Add(RFEParts::Add(this, RootComponent, ERFEShape::Cube, (Min + Max) * 0.5f, Max - Min, FRotator::ZeroRotator, Mat, bSolid));
}

void ARFESingingCut::Tilted(const FVector& Center, const FVector& Size, const FRotator& Rotation, UMaterialInstanceDynamic* Mat, bool bSolid)
{
	Built.Add(RFEParts::Add(this, RootComponent, ERFEShape::Cube, Center, Size, Rotation, Mat, bSolid));
}

/** From and To are the ends of the walking surface. */
void ARFESingingCut::Slab(const FVector& From, const FVector& To, float Width, float Thick, UMaterialInstanceDynamic* Mat)
{
	const FMatrix Axes = FRotationMatrix::MakeFromXZ(To - From, FVector::UpVector);
	Tilted((From + To) * 0.5f - Axes.GetUnitAxis(EAxis::Z) * Thick * 0.5f, FVector(FVector::Dist(From, To), Width, Thick), Axes.Rotator(), Mat);
}

void ARFESingingCut::Lamp(const FVector& At, float Intensity, float Radius, bool bShadow, const FLinearColor& Tint)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
	Light->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(At);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensity(Intensity);
	Light->SetLightColor(Tint);
	Light->SetAttenuationRadius(Radius);
	Light->SetSpecularScale(Tint == RFEColor::Amber() ? 1.f : 0.f);
	Light->SetCastShadows(bShadow);
	Light->RegisterComponent();
	Built.Add(Light);
	// Tinted fills have no visible fitting.
	if (Tint != RFEColor::Amber()) { return; }
	UStaticMeshComponent* Bulb = RFEParts::Add(this, RootComponent, ERFEShape::Sphere, At, FVector(13), FRotator::ZeroRotator, Glow);
	Bulb->SetCastShadow(false);
	Built.Add(Bulb);
}

void ARFESingingCut::Sign(const FVector& At, float Yaw, const FString& Text, float Size, const FColor& Color)
{
	UTextRenderComponent* T = NewObject<UTextRenderComponent>(this, NAME_None, RF_Transient);
	T->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	T->SetupAttachment(RootComponent);
	T->SetRelativeLocationAndRotation(At, FRotator(0, Yaw, 0));
	T->SetText(FText::FromString(Text));
	T->SetWorldSize(Size);
	T->SetTextRenderColor(Color);
	T->SetHorizontalAlignment(EHTA_Center);
	T->SetVerticalAlignment(EVRTA_TextCenter);
	T->RegisterComponent();
	Built.Add(T);
}

void ARFESingingCut::Build()
{
	for (UActorComponent* C : Built) { if (IsValid(C)) { C->DestroyComponent(); } }
	Built.Reset();
	Salt = RFEParts::Material(this, RFEColor::Salt() * 0.8f, 0.f, 0.35f, 0.75f);
	Rock = RFEParts::Material(this, RFEColor::Basalt() * 2.6f, 0.f, 0.5f, 0.6f);
	Bone = RFEParts::Material(this, RFEColor::Bone() * 0.85f, 0.f, 0.22f, 0.7f);
	Teal = RFEParts::Material(this, RFEColor::Petrol(), 0.f, 0.35f, 0.6f);
	Deck = RFEParts::Material(this, FLinearColor(0.10f, 0.12f, 0.13f), 0.f, 0.4f, 0.55f);
	Saffron = RFEParts::Material(this, RFEColor::Saffron(), 0.08f);
	Glow = RFEParts::Material(this, RFEColor::Amber(), 12.f);
	BuildGround();
	BuildBunker(Reed(), TEXT("REED"));
	BuildBunker(Bell(), TEXT("BELL"));
	BuildCauseway();
	BuildTrench();
	BuildCover();
	BuildRock();
}

namespace
{
	constexpr float Far = 40000.f;
	constexpr float TrenchY = 1700.f;     // Centre line of each leg, either side of the middle.
	constexpr float TrenchHalf = 110.f;
	constexpr float TrenchTop = -420.f;   // Where each ramp leaves the surface.
	constexpr float TrenchDepth = 240.f;
	constexpr float RampRun = 600.f;
}

void ARFESingingCut::BuildGround()
{
	const float South = -(TrenchSouth + TrenchHalf);
	Block(FVector(TrenchTop, -Far, -300), FVector(Far, Far, 0), Salt);
	Block(FVector(-Far, -Far, -300), FVector(South, Far, 0), Salt);
	Block(FVector(South, -Far, -300), FVector(TrenchTop, -TrenchY - TrenchHalf, 0), Salt);
	Block(FVector(South, TrenchY + TrenchHalf, -300), FVector(TrenchTop, Far, 0), Salt);
	Block(FVector(South + TrenchHalf * 2, -TrenchY + TrenchHalf, -300), FVector(TrenchTop, TrenchY - TrenchHalf, 0), Salt);
}

void ARFESingingCut::BuildTrench()
{
	const float South = -(TrenchSouth + TrenchHalf);
	Block(FVector(South, -TrenchY - TrenchHalf, -300), FVector(TrenchTop, TrenchY + TrenchHalf, -TrenchDepth), Deck);
	for (const float Side : { -1.f, 1.f })
	{
		const float Y = Side * TrenchY;
		Slab(FVector(TrenchTop - RampRun, Y, -TrenchDepth), FVector(TrenchTop, Y, 0), TrenchHalf * 2, 30, Deck);
		// Lids sit flush with the salt. Gaps between them let daylight in.
		for (float X = TrenchTop - RampRun + 30.f; X > South + 60.f; X -= 330.f)
		{
			Block(FVector(FMath::Max(South, X - 270.f), Y - TrenchHalf, -18), FVector(X, Y + TrenchHalf, 0), Bone);
		}
		Lamp(FVector(-TrenchSouth, Y, -45), 2600, 700);
	}
	for (float Y = -TrenchY + TrenchHalf + 40.f; Y < TrenchY - TrenchHalf - 60.f; Y += 330.f)
	{
		Block(FVector(South, Y, -18), FVector(South + TrenchHalf * 2, FMath::Min(Y + 270.f, TrenchY - TrenchHalf), 0), Bone);
	}
	for (float Y = -900.f; Y <= 900.f; Y += 900.f) { Lamp(FVector(-TrenchSouth, Y, -45), 2600, 700); }
}

void ARFESingingCut::BuildCauseway()
{
	const float End = SiteSpacing * 0.5f - 450.f;
	const float DeckEnd = End - 600.f;
	const float West = -300.f, East = -60.f, Mid = (West + East) * 0.5f, Width = East - West;
	Slab(FVector(Mid, -End, 0), FVector(Mid, -DeckEnd, DeckHeight), Width, 22, Deck);
	Slab(FVector(Mid, End, 0), FVector(Mid, DeckEnd, DeckHeight), Width, 22, Deck);
	Block(FVector(West, -DeckEnd, DeckHeight - 22), FVector(East, DeckEnd, DeckHeight), Deck);
	for (float Y = -DeckEnd + 60.f; Y <= DeckEnd; Y += (DeckEnd * 2 - 120.f) / 4.f)
	{
		Block(FVector(Mid - 35, Y - 30, 0), FVector(Mid + 35, Y + 30, DeckHeight - 22), Teal);
		Block(FVector(West, Y - 14, DeckHeight), FVector(West + 8, Y + 14, DeckHeight + 100), Teal, false);
		Lamp(FVector(West + 4, Y, DeckHeight + 108), 1500, 500);
	}
	// The south edge has a kick rail. North is open except for three broken ribs.
	Block(FVector(West - 8, -DeckEnd, DeckHeight), FVector(West, DeckEnd, DeckHeight + 22), Saffron);
	for (const float Y : { -760.f, 40.f, 700.f })
	{
		Block(FVector(East - 14, Y - 85, DeckHeight), FVector(East, Y + 85, DeckHeight + 112), Bone);
	}
}

void ARFESingingCut::BuildBunker(const FVector& C, const TCHAR* Label)
{
	const bool bReed = C.Y < 0.f;
	auto Wall = [&](float X0, float X1, float Y0, float Y1, float Z0, float Z1, UMaterialInstanceDynamic* M)
	{
		Block(C + FVector(X0, Y0, Z0), C + FVector(X1, Y1, Z1), M);
	};
	const float Top = 250.f;
	Wall(-300, 300, -380, 380, 0, 2, Deck);
	// North face: one long slit, and a breach low on the right.
	Wall(270, 300, -380, 205, 0, SillZ - 3, Teal);
	Wall(270, 300, -380, -310, SillZ - 3, SillZ, Teal);
	Wall(270, 300, 170, 205, SillZ - 3, SillZ, Teal);
	Wall(270, 300, 205, 275, 0, 50, Teal);
	Wall(270, 300, 205, 275, 120, SillZ, Teal);
	Wall(270, 300, 275, 380, 0, SillZ, Teal);
	Wall(270, 300, -380, -310, SillZ, LintelZ, Teal);
	Wall(270, 300, 170, 380, SillZ, LintelZ, Teal);
	Wall(270, 300, -380, 380, LintelZ + 1, Top, Teal);
	// Chipped ceramic sill and a dark lintel edge.
	Wall(264, 306, -310, 170, SillZ - 7, SillZ, Bone);
	Wall(266, 304, -310, 170, LintelZ, LintelZ + 6, Deck);
	for (const float Side : { -1.f, 1.f })
	{
		const float Y0 = Side < 0 ? -380.f : 350.f, Y1 = Y0 + 30.f;
		Wall(-300, 270, Y0, Y1, 0, SillZ, Teal);
		Wall(-300, -40, Y0, Y1, SillZ, LintelZ, Teal);
		Wall(210, 270, Y0, Y1, SillZ, LintelZ, Teal);
		Wall(-300, 270, Y0, Y1, LintelZ, Top, Teal);
		// South wall, either side of the hatch.
		Wall(-300, -270, FMath::Min(Side * 75.f, Side * 350.f), FMath::Max(Side * 75.f, Side * 350.f), 0, Top, Teal);
		// Saffron service stripes beside the hatch and on the flank.
		for (int32 i = 0; i < 3; ++i)
		{
			Tilted(C + FVector(-302, Side * (140.f + i * 46.f), 130), FVector(4, 16, 120), FRotator(0, 0, 28), Saffron, false);
			Tilted(C + FVector(-190.f + i * 46.f, Side * 382.f, 100), FVector(16, 4, 120), FRotator(28, 0, 0), Saffron, false);
		}
	}
	Wall(-300, -270, -75, 75, 215, Top, Teal);
	Wall(-330, 330, -410, 410, Top, Top + 24, Deck);
	// Overlapping ceramic roof plates. They stop above the lintel so the view stays clear.
	for (int32 Row = 0; Row < 4; ++Row)
	{
		for (int32 Col = 0; Col < 7; ++Col)
		{
			for (const float Side : { -1.f, 1.f })
			{
				const float Y = -372.f + Col * 124.f + (Row % 2 ? 26.f : -10.f);
				Tilted(C + FVector(Side * (285.f - Row * 78.f), Y, 292.f + Row * 24.f), FVector(104, 118, 9), FRotator(Side * -19.f, 0, (Col * 7 + Row * 3) % 5 - 2.f), Bone, false);
			}
		}
	}
	// Sloped skirt under the slit, left open around the breach.
	Tilted(C + FVector(330, -92, 74), FVector(14, 570, 176), FRotator(20, 0, 0), Bone);
	Tilted(C + FVector(330, 335, 74), FVector(14, 86, 176), FRotator(20, 0, 0), Bone);

	Lamp(C + FVector(170, -225, 228), 2600, 650);
	Lamp(C + FVector(170, 110, 228), 2600, 650);
	Lamp(C + FVector(-335, 0, 238), 4200, 800, true);
	// A soft neutral fill, so the racks and walls read without washing out the slit.
	for (const float Y : { -190.f, 190.f }) { Lamp(C + FVector(-60, Y, 150), 2400, 900, false, FLinearColor(1.f, 0.93f, 0.82f)); }
	const FColor Ink = RFEColor::Bone().ToFColor(true);
	Sign(C + FVector(267, -230, 235), 180, Label, 13, Ink);
	Sign(C + FVector(-304, 0, 236), 180, Label, 26, Ink);
	Sign(C + FVector(-262, -290, 196), 0, TEXT("TINE"), 16, Ink);
	Sign(C + FVector(-262, -185, 196), 0, TEXT("KILN"), 16, Ink);
	Sign(C + FVector(-262, 135, 196), 0, TEXT("SPINDLE"), 16, Ink);
	Sign(C + FVector(-262, 250, 196), 0, TEXT("PRACTICE FIRE"), 12, Ink);
}

void ARFESingingCut::BuildCover()
{
	const FVector R = Reed(), B = Bell();
	auto Low = [&](const FVector& At, float Depth, float Wide, float High, UMaterialInstanceDynamic* M)
	{
		Block(At - FVector(Depth, Wide, 0) * 0.5f, At + FVector(Depth * 0.5f, Wide * 0.5f, High), M);
	};
	// Broken ribs to vault, and taller sills to slide behind and peek over.
	Low(R + FVector(820, -330, 0), 34, 260, 92, Bone);
	Low(R + FVector(820, 60, 0), 34, 200, 78, Bone);
	Low(R + FVector(1250, -120, 0), 40, 300, 116, Teal);
	Low(R + FVector(1250, 420, 0), 40, 200, 116, Teal);
	Low(R + FVector(-760, -150, 0), 34, 300, 92, Bone);
	Low(R + FVector(-1080, -150, 0), 40, 300, 116, Teal);
	Low(B + FVector(620, 420, 0), 34, 240, 92, Bone);
	Low(B + FVector(760, 0, 0), 40, 260, 116, Teal);
	// Distance posts on the salt fan.
	for (const int32 Metres : { 15, 30, 50, 75 })
	{
		const FVector At = R + FVector(300.f + Metres * 100.f, -760.f, 0);
		Block(At + FVector(-6, -6, 0), At + FVector(6, 6, 190), Saffron, false);
		Sign(At + FVector(-10, 0, 215), 180, FString::Printf(TEXT("%d m"), Metres), 30.f + Metres * 0.9f, RFEColor::Saffron().ToFColor(true));
	}
}

void ARFESingingCut::BuildRock()
{
	auto Fin = [&](float X, float Y, float SX, float SY, float H, float Pitch, float Yaw, float RollBy)
	{
		Tilted(FVector(X, Y, H * 0.5f - 90.f), FVector(SX, SY, H), FRotator(Pitch, Yaw, RollBy), Rock);
	};
	// Rock screen in front of Bell. The only way round is past its east end.
	Fin(1000, 1330, 260, 470, 760, 9, 14, 7);
	Fin(1150, 1710, 240, 460, 880, 11, 8, -6);
	Fin(1250, 2080, 260, 460, 1020, 8, 4, 9);
	Fin(1310, 2440, 240, 440, 860, 13, -4, 6);
	Fin(1330, 2790, 230, 400, 700, 10, -10, 12);
	// East wall of the bend.
	Fin(300, 3950, 700, 320, 900, 0, 12, -10);
	Fin(1100, 4230, 800, 360, 1100, 4, -6, -9);
	Fin(2100, 4400, 900, 380, 950, 0, -14, -12);
	// Split ridge between the two approaches.
	Fin(1900, 620, 900, 300, 640, 6, 18, 8);
	Fin(2900, 900, 1000, 340, 820, -5, 8, -10);
	Fin(4100, 1250, 1100, 380, 700, 7, 14, 9);
	Fin(1500, -20, 260, 220, 330, 10, 32, 14);
	// Scattered fins at the edges of the salt fan.
	FRandomStream Rand(808);
	for (int32 i = 0; i < 26; ++i)
	{
		const float X = Rand.FRandRange(5200.f, 20000.f);
		const float Y = (Rand.FRand() < 0.5f ? -1.f : 1.f) * Rand.FRandRange(3200.f, 13000.f) - 1200.f;
		Fin(X, Y, Rand.FRandRange(200, 700), Rand.FRandRange(140, 300), Rand.FRandRange(300, 1100), Rand.FRandRange(-22, 22), Rand.FRandRange(0, 180), Rand.FRandRange(-22, 22));
	}
	for (int32 i = 0; i < 9; ++i)
	{
		Fin(Rand.FRandRange(-6000.f, -2800.f), Rand.FRandRange(-6000.f, 6000.f), 300, 200, Rand.FRandRange(260, 560), Rand.FRandRange(-20, 20), Rand.FRandRange(0, 180), Rand.FRandRange(-20, 20));
	}
	// The split needle, far to the north.
	UMaterialInstanceDynamic* Needle = RFEParts::Material(this, FLinearColor(0.14f, 0.18f, 0.24f));
	Built.Add(RFEParts::Add(this, RootComponent, ERFEShape::Cone, FVector(36000, -3400, 2900), FVector(4200, 4200, 7600), FRotator(0, 0, -5), Needle));
	Built.Add(RFEParts::Add(this, RootComponent, ERFEShape::Cone, FVector(36400, -700, 2300), FVector(3800, 3800, 6400), FRotator(0, 0, 6), Needle));
	Built.Add(RFEParts::Add(this, RootComponent, ERFEShape::Cone, FVector(38000, -2100, 300), FVector(17000, 17000, 3600), FRotator::ZeroRotator, Needle));
}

void ARFESingingCut::BeginPlay()
{
	Super::BeginPlay();
	if (Built.IsEmpty()) { Build(); }
	UWorld* World = GetWorld();
	const FVector R = Reed(), B = Bell();

	for (const FVector& C : { R, B })
	{
		const TPair<ERFEKit, float> Racks[] = { { ERFEKit::Tine, -290.f }, { ERFEKit::Kiln, -185.f }, { ERFEKit::Spindle, 135.f } };
		for (const TPair<ERFEKit, float>& Entry : Racks)
		{
			World->SpawnActor<ARFERack>(C + FVector(-262, Entry.Value, 125), FRotator::ZeroRotator)->Setup(Entry.Key);
		}
		World->SpawnActor<ARFEDrillSwitch>(C + FVector(-262, 250, 140), FRotator::ZeroRotator);
		Seams.Add(World->SpawnActor<ARFESeam>(C + FVector(285, 240, 85), FRotator::ZeroRotator));
	}

	auto Skirl = [&](const TArray<FVector>& Route, float Delay)
	{
		ARFESkirl* S = World->SpawnActor<ARFESkirl>(Route[0], FRotator(0, 180, 0));
		S->SetRoute(Route, Delay);
		Skirls.Add(S);
	};
	// Standing targets at 15, 30, 50 and 75 m from Reed's slit.
	Skirl({ R + FVector(1800, -420, 0) }, 0);
	Skirl({ R + FVector(3300, 330, 0) }, 0);
	Skirl({ R + FVector(5300, -120, 0) }, 0);
	Skirl({ R + FVector(7800, 200, 0) }, 0);
	// Runners down the salt fan to Reed's wall.
	Skirl({ R + FVector(8200, -900, 0), R + FVector(4600, 300, 0), R + FVector(2100, -520, 0), R + FVector(1100, -560, 0), R + FVector(470, -260, 0) }, 1.f);
	Skirl({ R + FVector(9000, 300, 0), R + FVector(5200, -700, 0), R + FVector(2300, 200, 0), R + FVector(1050, 250, 0), R + FVector(470, 60, 0) }, 3.f);
	Skirl({ R + FVector(8600, -300, 0), R + FVector(4000, -900, 0), R + FVector(1700, -900, 0), R + FVector(480, -120, 0) }, 6.f);
	// Runners round Bell's blind bend.
	Skirl({ B + FVector(4200, 1300, 0), B + FVector(2300, 1250, 0), B + FVector(1250, 1150, 0), B + FVector(700, 900, 0), B + FVector(470, 80, 0) }, 2.f);
	Skirl({ B + FVector(4800, 1300, 0), B + FVector(2300, 1050, 0), B + FVector(1150, 1000, 0), B + FVector(480, -150, 0) }, 5.f);

	auto Spitter = [&](const FVector& At)
	{
		Spitters.Add(World->SpawnActor<ARFESpitter>(At, FRotator(0, 180, 0)));
	};
	Spitter(R + FVector(4300, -850, 0));
	Spitter(R + FVector(3500, 750, 0));
	Spitter(B + FVector(1300, 1220, 0));
}
