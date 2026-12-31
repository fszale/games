#include "RFELane.h"
#include "RFEOutwork.h"
#include "RFEMusic.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFESky.h"
#include "RFESiege.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFETargets.h"
#include "RFETuning.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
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
	RFEParts::Asset(this, RootComponent, TEXT("SM_Rack"), FVector::ZeroVector);
	// The stocked tool is the same mesh the soldier carries, hung with its muzzle to the right.
	switch (Kit)
	{
	case ERFEKit::Rattler:
		RFEParts::Asset(this, RootComponent, TEXT("SM_Tine"), FVector(9, -4, 2), FRotator(0, 90, 0), FVector(0.82f));
		RFEParts::Asset(this, RootComponent, TEXT("SM_TineMagazine"), FVector(9, -0.7f, -5.4f), FRotator(0, 90, 0), FVector(0.82f));
		break;
	case ERFEKit::Scorcher: RFEParts::Asset(this, RootComponent, TEXT("SM_Kiln"), FVector(11, -10, 4), FRotator(0, 90, 0), FVector(0.88f)); break;
	default: RFEParts::Asset(this, RootComponent, TEXT("SM_Spindle"), FVector(11, -6, 4), FRotator(0, 90, 0), FVector(0.95f)); break;
	}
}

float ARFERack::HoldTime() const { return URFETuning::Get().RackExchangeTime; }

bool ARFERack::CanUse(const ARFESoldier& Soldier) const { return Soldier.IsSupplied(); }

FString ARFERack::Refusal(const ARFESoldier& Soldier) const
{
	return Soldier.Kit->GetKind() == Kit ? FString::Printf(TEXT("%s already in hand"), URFEKit::Name(Kit)) : FString();
}

FString ARFERack::Prompt(const ARFESoldier& Soldier) const
{
	const FString No = Refusal(Soldier);
	return No.Len() > 0 ? No : FString::Printf(TEXT("Hold %s   Take %s"), *URFEProfile::Get().KeyName(ERFEAction::Interact), URFEKit::Name(Kit));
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
	RFEParts::Asset(this, RootComponent, TEXT("SM_Switch"), FVector::ZeroVector);
	Lamp = RFEParts::Material(this, RFEColor::Saffron(), 3.f, 0.3f);
	RFEParts::Add(this, RootComponent, ERFEShape::Sphere, FVector(9, 0, 13), FVector(9), FRotator::ZeroRotator, Lamp);
}

void ARFEDrillSwitch::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	if (Lamp && Game) { Lamp->SetScalarParameterValue(TEXT("Glow"), Game->IsIncomingFireOn() ? 5.f : 0.f); }
}

bool ARFEDrillSwitch::CanUse(const ARFESoldier&) const
{
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	return Game && !(Game->GetSiege() && Game->GetSiege()->IsOn());
}

FString ARFEDrillSwitch::Prompt(const ARFESoldier&) const
{
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	return FString::Printf(TEXT("%s   Turn practice fire %s"), *URFEProfile::Get().KeyName(ERFEAction::Interact), Game && Game->IsIncomingFireOn() ? TEXT("off") : TEXT("on"));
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
	Edge = RFEParts::Asset(this, RootComponent, TEXT("SM_Breach"), FVector::ZeroVector)->CreateDynamicMaterialInstance(0);
	for (int32 i = 0; i < Slats; ++i)
	{
		const float Z = -35.f + (i + 0.5f) * 70.f / Slats;
		UStaticMeshComponent* Solid = RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(0, 0, Z), FVector(16, 70, 70.f / Slats), FRotator::ZeroRotator, nullptr, true);
		Solid->SetVisibility(false);
		Strips.Add(Solid);
		StripLooks.Add(RFEParts::Asset(this, RootComponent, TEXT("SM_BreachStrip"), FVector(0, 0, Z), FRotator(0, i % 2 ? 180.f : 0.f, (i % 3 - 1) * 1.2f)));
	}
	Plate = RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(24, 0, 0), FVector(7, 96, 96), FRotator(0, 0, 3), nullptr, true);
	Plate->SetVisibility(false);
	PlateLook = RFEParts::Asset(this, RootComponent, TEXT("SM_BracePlate"), FVector(24, 0, 0), FRotator(0, 0, 3));
	Refresh();
}

void ARFESeam::Refresh()
{
	// Each closed strip is real cover. Integrity 40 leaves the breach fully open.
	const int32 Closed = FMath::FloorToInt32((Integrity - Start) / (100.f - Start) * Slats + 0.001f);
	for (int32 i = 0; i < Strips.Num(); ++i)
	{
		const bool bOn = i < Closed;
		StripLooks[i]->SetVisibility(bOn);
		Strips[i]->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	PlateLook->SetVisibility(HasPlate());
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

void ARFESeam::WeldFor(float DeltaSeconds, bool bOutside, float Skill) { Weld(URFETuning::Get().WeldPerSecond * Skill * DeltaSeconds); }

FString ARFESeam::WeldLabel() const { return Integrity >= 100.f ? TEXT("SEALED") : HasPlate() ? FString::Printf(TEXT("PLATE %.0f s"), PlateLeft) : FString(TEXT("SEAM OPEN")); }

void ARFESeam::Close()
{
	Integrity = 100.f;
	PlateLeft = 0.f;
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
	Edge->SetScalarParameterValue(TEXT("Glow"), Integrity >= 100.f ? Heat * 2.f : 0.03f + Heat * 3.f);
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

int32 ARFESingingCut::ShelterAt(const FVector& Feet) const
{
	for (const int32 Site : { -1, 1 })
	{
		const FVector D = Feet - (Site < 0 ? Reed() : Bell());
		if (IsWorking(Site) && FMath::Abs(D.X) < 270.f && FMath::Abs(D.Y) < 350.f && D.Z > -20.f && D.Z < 200.f) { return Site; }
	}
	for (const ARFEOutpost* O : Outposts) { if (O->Holds(Feet)) { return 2; } }
	return 0;
}

int32 ARFESingingCut::WallAt(const FVector& At, float Margin) const
{
	for (const int32 Side : { -1, 1 })
	{
		const FVector D = At - Center(Side);
		if (FMath::Abs(D.X) < 330.f + Margin && FMath::Abs(D.Y) < 410.f + Margin && D.Z > -30.f && D.Z < 290.f + Margin) { return Side; }
	}
	return 0;
}

void ARFESingingCut::SetLamps(int32 Side, bool bOn)
{
	for (const TWeakObjectPtr<UPointLightComponent>& L : Lamps[Side > 0 ? 1 : 0]) { if (L.IsValid()) { L->SetVisibility(bOn); } }
}

void ARFESingingCut::SetPractice(bool bOn)
{
	for (ARFESkirl* S : Skirls) { S->SetDormant(!bOn); }
	for (ARFESpitter* S : Spitters) { S->SetDormant(!bOn); }
	for (ARFESeam* S : Seams) { if (bOn) { S->Break(); } else { S->Close(); } }
	if (bOn)
	{
		for (ARFESkirl* S : Skirls) { S->Restart(); }
		for (ARFESpitter* S : Spitters) { S->Restart(); }
	}
}

ARFESingingCut::ARFESingingCut()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	// Low behind the split peak and to its right, so sails and salt are lit from behind and shadows reach for the bunkers.
	Sun->SetRelativeRotation(FRotator(-17.f, 212.f, 0.f));
	Sun->SetIntensity(6.6f);
	Sun->SetLightColor(FLinearColor(1.f, 0.86f, 0.72f));
	Sun->SetLightSourceAngle(3.2f);
	Sun->SetVolumetricScatteringIntensity(1.6f);
	Sun->SetDynamicShadowDistanceMovableLight(16000.f);
	Sun->bEnableLightShaftBloom = true;
	Sun->BloomScale = 0.10f;
	Sun->BloomThreshold = 0.6f;
	Sun->BloomTint = FColor(255, 214, 168);
	Sun->ContactShadowLength = 0.03f;

	SkyFill = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyFill"));
	SkyFill->SetupAttachment(RootComponent);
	SkyFill->SetMobility(EComponentMobility::Movable);
	SkyFill->bRealTimeCapture = true;
	SkyFill->SetIntensity(3.0f);
	SkyFill->SetLowerHemisphereColor(FLinearColor(0.16f, 0.19f, 0.24f));

	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent);
	Haze->SetFogDensity(0.010f);
	// The dome carries its own haze. Fog on top of it would wash the painted clouds out.
	Haze->SetFogCutoffDistance(150000.f);
	Haze->SetFogHeightFalloff(0.10f);
	// A second, thin layer of blown salt that lies on the pan and fades out at about head height.
	Haze->SetSecondFogDensity(0.035f);
	Haze->SetSecondFogHeightFalloff(1.1f);
	Haze->SetSecondFogHeightOffset(0.f);
	Haze->SetFogInscatteringColor(FLinearColor(0.205f, 0.250f, 0.345f));
	Haze->SetDirectionalInscatteringColor(FLinearColor(0.20f, 0.145f, 0.09f));
	Haze->SetDirectionalInscatteringExponent(12.f);
	Haze->SetDirectionalInscatteringStartDistance(2500.f);
	Haze->SetVolumetricFog(true);
	Haze->SetVolumetricFogDistance(5000.f);
	Haze->SetVolumetricFogScatteringDistribution(0.55f);
	Haze->SetVolumetricFogExtinctionScale(1.4f);

	Grade = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Grade"));
	Grade->SetupAttachment(RootComponent);
	Grade->bUnbound = true;
	FPostProcessSettings& P = Grade->Settings;
	P.bOverride_MotionBlurAmount = true;
	P.MotionBlurAmount = 0.f;
	P.bOverride_BloomIntensity = true;
	P.BloomIntensity = 0.85f;
	P.bOverride_VignetteIntensity = true;
	P.VignetteIntensity = 0.42f;
	// Cool shadows against warm lamps, a little more contrast, no letterbox tricks.
	P.bOverride_ColorContrast = true;
	P.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.12f);
	P.bOverride_ColorSaturation = true;
	P.ColorSaturation = FVector4(1.f, 1.f, 1.f, 0.98f);
	P.bOverride_ColorGainHighlights = true;
	P.ColorGainHighlights = FVector4(1.05f, 1.f, 0.93f, 1.f);
	P.bOverride_ColorGainShadows = true;
	P.ColorGainShadows = FVector4(0.96f, 0.97f, 1.12f, 1.f);
	// A narrow exposure range keeps the salt readable from inside a dark bunker.
	P.bOverride_AutoExposureMinBrightness = true;
	P.bOverride_AutoExposureMaxBrightness = true;
	P.bOverride_AutoExposureBias = true;
	P.AutoExposureBias = 0.2f;
	P.AutoExposureMinBrightness = 0.35f;
	P.AutoExposureMaxBrightness = 1.6f;
	P.bOverride_AutoExposureSpeedUp = true;
	P.bOverride_AutoExposureSpeedDown = true;
	P.AutoExposureSpeedUp = 6.f;
	P.AutoExposureSpeedDown = 4.f;
}

void ARFESingingCut::SetMood(float Rain, float Fog, float Storm, float Bolt)
{
	const float Cloud = FMath::Clamp(FMath::Max3(Rain * 0.75f, Storm, Fog), 0.f, 1.f);
	// Lightning is the sun for a moment: white, hard and from high up.
	Sun->SetIntensity(FMath::Lerp(6.6f, 0.9f, Cloud) + 26.f * Bolt);
	Sun->SetLightColor(FMath::Lerp(FMath::Lerp(FLinearColor(1.f, 0.86f, 0.72f), FLinearColor(0.62f, 0.74f, 0.80f), Cloud), FLinearColor(0.72f, 0.82f, 1.f), FMath::Clamp(Bolt * 3.f, 0.f, 1.f)));
	Sun->SetRelativeRotation(FRotator(Bolt > 0.02f ? -38.f : -17.f, Bolt > 0.02f ? 196.f : 212.f, 0.f));
	SkyFill->SetIntensity(FMath::Lerp(3.0f, 1.45f, Cloud) + 5.f * Bolt);
	Haze->SetFogDensity(FMath::Lerp(0.012f, 0.34f, FMath::Clamp(Fog * Fog + Rain * 0.07f, 0.f, 1.f)));
	Haze->SetSecondFogDensity(FMath::Lerp(0.055f, 0.55f, Fog));
	Haze->SetSecondFogHeightFalloff(FMath::Lerp(0.9f, 0.42f, Fog));
	const FLinearColor Air = FMath::Lerp(FLinearColor(0.175f, 0.215f, 0.235f), FLinearColor(0.085f, 0.115f, 0.105f), Cloud);
	Haze->SetFogInscatteringColor(Air + FLinearColor(0.75f, 0.95f, 1.15f) * Bolt);
	Haze->SetDirectionalInscatteringColor(FLinearColor(0.20f, 0.145f, 0.09f) * (1.f - 0.9f * Cloud));
}

void ARFESingingCut::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build();
}

UStaticMeshComponent* ARFESingingCut::Look(const TCHAR* Name, const FVector& At, const FRotator& Turn, bool bSolid)
{
	UStaticMeshComponent* Part = RFEParts::Asset(this, RootComponent, Name, At, Turn, FVector::OneVector, bSolid);
	Part->SetReceivesDecals(true);
	Built.Add(Part);
	return Part;
}

/** Collision only. The generated meshes cover these boxes, so what stops a shot stays simple and exact. */
void ARFESingingCut::Block(const FVector& Min, const FVector& Max) { Tilted((Min + Max) * 0.5f, Max - Min, FRotator::ZeroRotator); }

void ARFESingingCut::Tilted(const FVector& Center, const FVector& Size, const FRotator& Rotation)
{
	UStaticMeshComponent* Part = RFEParts::Add(this, RootComponent, ERFEShape::Cube, Center, Size, Rotation, nullptr, true);
	Part->SetVisibility(false);
	Built.Add(Part);
}

/** From and To are the ends of the walking surface. */
void ARFESingingCut::Slab(const FVector& From, const FVector& To, float Width, float Thick)
{
	const FMatrix Axes = FRotationMatrix::MakeFromXZ(To - From, FVector::UpVector);
	Tilted((From + To) * 0.5f - Axes.GetUnitAxis(EAxis::Z) * Thick * 0.5f, FVector(FVector::Dist(From, To), Width, Thick), Axes.Rotator());
}

void ARFESingingCut::Lamp(const FVector& At, float Intensity, float Radius, bool bShadow, const FLinearColor& Tint)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
	Light->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(At);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensity(Intensity);
	// Tungsten, a little paler than the painted amber so steel and shell keep their own colours.
	Light->SetLightColor(Tint == RFEColor::Amber() ? FLinearColor(1.f, 0.60f, 0.33f) : Tint);
	Light->SetSourceRadius(7.f);
	Light->SetSoftSourceRadius(20.f);
	// The other bunker and the far end of the trench are never lit for nobody.
	Light->MaxDrawDistance = 3600.f;
	Light->MaxDistanceFadeRange = 600.f;
	Light->SetAttenuationRadius(Radius);
	Light->SetSpecularScale(Tint == RFEColor::Amber() ? 1.f : 0.f);
	Light->SetCastShadows(bShadow);
	Light->RegisterComponent();
	Built.Add(Light);
	for (const int32 Side : { -1, 1 }) { if (FVector::Dist2D(At, Center(Side)) < 400.f) { Lamps[Side > 0 ? 1 : 0].Add(Light); } }
	// Tinted fills have no visible fitting.
	if (Tint != RFEColor::Amber()) { return; }
	Look(TEXT("SM_CageLamp"), At)->SetCastShadow(false);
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
	Lamps[0].Reset();
	Lamps[1].Reset();
	BuildGround();
	BuildBunker(Reed(), TEXT("REED"));
	BuildBunker(Bell(), TEXT("BELL"));
	BuildCauseway();
	BuildTrench();
	BuildCover();
	// World-space scenery. Rock stops shots and bodies with its own triangles.
	Look(TEXT("SM_Salt"), FVector::ZeroVector);
	Look(TEXT("SM_Rock"), FVector::ZeroVector, FRotator::ZeroRotator, true);
	Look(TEXT("SM_RockFar"), FVector::ZeroVector, FRotator::ZeroRotator, true);
	Look(TEXT("SM_Dune"), FVector::ZeroVector, FRotator::ZeroRotator, true)->SetVisibility(false);
	Look(TEXT("SM_Rubble"), FVector::ZeroVector);
	Look(TEXT("SM_Causeway"), FVector::ZeroVector);
	Look(TEXT("SM_Trench"), FVector::ZeroVector);
	Look(TEXT("SM_Cover"), FVector::ZeroVector);
	// The barracks, well behind the line and midway between the bunkers.
	Look(TEXT("SM_Barracks"), FVector(-2750, 0, 0));
	Block(FVector(-3100, -500, 0), FVector(-2410, 500, 380));
	Lamp(FVector(-2350, -150, 215), 5200, 900);
	Lamp(FVector(-2350, 150, 215), 5200, 900);
	Sign(FVector(-2393, 0, 237), 0, TEXT("BARRACKS"), 17, FColor(14, 16, 18));
	Look(TEXT("SM_Peaks"), FVector::ZeroVector)->SetCastShadow(false);
	if (GetWorld() && !GetWorld()->IsGameWorld()) { Look(TEXT("SM_SkyDome"), FVector::ZeroVector)->SetCastShadow(false); }
}

namespace
{
	constexpr float Far = 40000.f;
	constexpr float TrenchY = 1700.f;     // Centre line of each leg, either side of the middle.
	constexpr float TrenchHalf = 110.f;
	constexpr float TrenchTop = -420.f;   // Where each ramp leaves the surface.
	constexpr float TrenchDepth = 240.f;
	constexpr float RampRun = 600.f;

	/** Every burrow, X and Y in centimetres. Tools/make_art.py reads this list to cut the matching holes in the salt. */
	const FVector2D Burrows[] = {
		// Standing targets, 15 to 75 m from Reed's slit.
		{ 1800, -2670 }, { 3300, -1920 }, { 5300, -2370 }, { 7600, -2050 },
		// Runners: two behind the fan ridge, two behind Bell's cleft.
		{ 10400, -3200 }, { 10500, -2300 }, { 5250, 3400 }, { 5650, 3650 },
		// Practice shooters.
		{ 4300, -3100 }, { 3500, -1500 }, { 1700, 3830 },
	};
}

void ARFESingingCut::BuildGround()
{
	const float South = -(TrenchSouth + TrenchHalf);
	Block(FVector(TrenchTop, -Far, -300), FVector(Far, Far, 0));
	Block(FVector(-Far, -Far, -300), FVector(South, Far, 0));
	Block(FVector(South, -Far, -300), FVector(TrenchTop, -TrenchY - TrenchHalf, 0));
	Block(FVector(South, TrenchY + TrenchHalf, -300), FVector(TrenchTop, Far, 0));
	Block(FVector(South + TrenchHalf * 2, -TrenchY + TrenchHalf, -300), FVector(TrenchTop, TrenchY - TrenchHalf, 0));
}

void ARFESingingCut::BuildTrench()
{
	const float South = -(TrenchSouth + TrenchHalf);
	Block(FVector(South, -TrenchY - TrenchHalf, -300), FVector(TrenchTop, TrenchY + TrenchHalf, -TrenchDepth));
	for (const float Side : { -1.f, 1.f })
	{
		const float Y = Side * TrenchY;
		Slab(FVector(TrenchTop - RampRun, Y, -TrenchDepth), FVector(TrenchTop, Y, 0), TrenchHalf * 2, 30);
		// Lids sit flush with the salt. Gaps between them let daylight in.
		for (float X = TrenchTop - RampRun + 30.f; X > South + 60.f; X -= 330.f)
		{
			Block(FVector(FMath::Max(South, X - 270.f), Y - TrenchHalf, -18), FVector(X, Y + TrenchHalf, 0));
		}
		Lamp(FVector(-TrenchSouth, Y, -45), 6500, 900);
	}
	for (float Y = -TrenchY + TrenchHalf + 40.f; Y < TrenchY - TrenchHalf - 60.f; Y += 330.f)
	{
		Block(FVector(South, Y, -18), FVector(South + TrenchHalf * 2, FMath::Min(Y + 270.f, TrenchY - TrenchHalf), 0));
	}
	for (float Y = -1350.f; Y <= 1350.f; Y += 450.f) { Lamp(FVector(-TrenchSouth, Y, -120), 2600, 520, false, FLinearColor(0.80f, 0.68f, 0.55f)); }
	for (float Y = -900.f; Y <= 900.f; Y += 900.f) { Lamp(FVector(-TrenchSouth, Y, -45), 6500, 900); }
}

void ARFESingingCut::BuildCauseway()
{
	const float End = SiteSpacing * 0.5f - 450.f;
	const float DeckEnd = End - 600.f;
	const float West = -300.f, East = -60.f, Mid = (West + East) * 0.5f, Width = East - West;
	Slab(FVector(Mid, -End, 0), FVector(Mid, -DeckEnd, DeckHeight), Width, 22);
	Slab(FVector(Mid, End, 0), FVector(Mid, DeckEnd, DeckHeight), Width, 22);
	Block(FVector(West, -DeckEnd, DeckHeight - 22), FVector(East, DeckEnd, DeckHeight));
	for (float Y = -DeckEnd + 60.f; Y <= DeckEnd; Y += (DeckEnd * 2 - 120.f) / 4.f)
	{
		Block(FVector(Mid - 35, Y - 30, 0), FVector(Mid + 35, Y + 30, DeckHeight - 22));
		Lamp(FVector(West + 4, Y, DeckHeight + 108), 1500, 500);
	}
	// The south edge has a kick rail. North is open except for three broken ribs.
	Block(FVector(West - 8, -DeckEnd, DeckHeight), FVector(West, DeckEnd, DeckHeight + 22));
	for (const float Y : { -760.f, 40.f, 700.f })
	{
		Block(FVector(East - 14, Y - 85, DeckHeight), FVector(East, Y + 85, DeckHeight + 112));
	}
}

void ARFESingingCut::BuildBunker(const FVector& C, const TCHAR* Label)
{
	auto Wall = [&](float X0, float X1, float Y0, float Y1, float Z0, float Z1) { Block(C + FVector(X0, Y0, Z0), C + FVector(X1, Y1, Z1)); };
	const float Top = 250.f;
	Wall(-300, 300, -380, 380, 0, 2);
	// North face: one long slit, and a breach low on the right.
	Wall(270, 300, -380, 205, 0, SillZ - 3);
	Wall(270, 300, -380, -310, SillZ - 3, SillZ);
	Wall(270, 300, 170, 205, SillZ - 3, SillZ);
	Wall(270, 300, 205, 275, 0, 50);
	Wall(270, 300, 205, 275, 120, SillZ);
	Wall(270, 300, 275, 380, 0, SillZ);
	Wall(270, 300, -380, -310, SillZ, LintelZ);
	Wall(270, 300, 170, 380, SillZ, LintelZ);
	Wall(270, 300, -380, 380, LintelZ + 1, Top);
	Wall(264, 306, -310, 170, SillZ - 7, SillZ);
	Wall(266, 304, -310, 170, LintelZ, LintelZ + 6);
	for (const float Side : { -1.f, 1.f })
	{
		const float Y0 = Side < 0 ? -380.f : 350.f, Y1 = Y0 + 30.f;
		Wall(-300, 270, Y0, Y1, 0, SillZ);
		Wall(-300, -40, Y0, Y1, SillZ, LintelZ);
		Wall(210, 270, Y0, Y1, SillZ, LintelZ);
		Wall(-300, 270, Y0, Y1, LintelZ, Top);
		// South wall, either side of the hatch.
		Wall(-300, -270, FMath::Min(Side * 75.f, Side * 350.f), FMath::Max(Side * 75.f, Side * 350.f), 0, Top);
	}
	Wall(-300, -270, -75, 75, 215, Top);
	Wall(-330, 330, -410, 410, Top, Top + 24);
	// Sloped skirt under the slit, left open around the breach.
	Tilted(C + FVector(330, -92, 74), FVector(14, 570, 176), FRotator(20, 0, 0));
	Tilted(C + FVector(330, 335, 74), FVector(14, 86, 176), FRotator(20, 0, 0));
	Look(TEXT("SM_Bunker"), C);

	Lamp(C + FVector(170, -225, 222), 4200, 800, true);
	Lamp(C + FVector(170, 110, 222), 4200, 800, true);
	Lamp(C + FVector(-120, 0, 222), 6500, 900);
	Lamp(C + FVector(-335, 0, 238), 5200, 900, true);
	// Outside, one lamp under each eave, so the shelter is a warm place in a cold field.
	for (const float Side : { -1.f, 1.f })
	{
		Lamp(C + FVector(352, Side * 385, 236), 9000, 820);
		Lamp(C + FVector(-150, Side * 418, 236), 7000, 700);
	}
	// Soft fill with no fitting, standing in for light bounced off the pale sill and floor.
	const FLinearColor Fill(0.86f, 0.70f, 0.55f);
	Lamp(C + FVector(60, 0, 120), 5200, 800, false, Fill);
	Lamp(C + FVector(-150, -240, 175), 3000, 420, false, Fill);
	Lamp(C + FVector(-150, 190, 175), 3000, 420, false, Fill);
	const FColor Ink = (RFEColor::Bone() * 0.75f).ToFColor(true);
	Sign(C + FVector(266, -250, 233), 180, Label, 17, Ink);
	Sign(C + FVector(-309, 0, 234), 180, Label, 24, Ink);
	Sign(C + FVector(-262, -290, 190), 0, TEXT("RATTLER"), 14, Ink);
	Sign(C + FVector(-262, -185, 190), 0, TEXT("SCORCHER"), 14, Ink);
	Sign(C + FVector(-262, 135, 190), 0, TEXT("PATCHER"), 14, Ink);
	Sign(C + FVector(-262, 250, 190), 0, TEXT("PRACTICE FIRE"), 11, Ink);
}

void ARFESingingCut::BuildCover()
{
	const FVector R = Reed(), B = Bell();
	auto Low = [&](const FVector& At, float Depth, float Wide, float High)
	{
		Block(At - FVector(Depth, Wide, 0) * 0.5f, At + FVector(Depth * 0.5f, Wide * 0.5f, High));
	};
	// Broken ribs to vault, and taller sills to slide behind and peek over.
	Low(R + FVector(820, -330, 0), 34, 260, 92);
	Low(R + FVector(820, 60, 0), 34, 200, 78);
	Low(R + FVector(1250, -120, 0), 40, 300, 116);
	Low(R + FVector(1250, 420, 0), 40, 200, 116);
	Low(R + FVector(-760, -150, 0), 34, 300, 92);
	Low(R + FVector(-1080, -150, 0), 40, 300, 116);
	Low(B + FVector(620, 420, 0), 34, 240, 92);
	Low(B + FVector(760, 0, 0), 40, 260, 116);
	// Distance posts on the salt fan.
	for (const int32 Metres : { 15, 30, 50, 75 })
	{
		Sign(R + FVector(290.f + Metres * 100.f, -760.f, 215), 180, FString::Printf(TEXT("%d"), Metres), 34.f + Metres * 0.9f, RFEColor::Saffron().ToFColor(true));
	}
}

void ARFESingingCut::BeginPlay()
{
	Super::BeginPlay();
#if WITH_EDITOR
	// Run from the editor binaries, assets may still be building. Finish first, so no placeholder shows up mid-fight.
	FAssetCompilingManager::Get().FinishAllCompilation();
#endif
	if (Built.IsEmpty()) { Build(); }
	UWorld* World = GetWorld();
	const FVector R = Reed(), B = Bell();

	for (const FVector& C : { R, B })
	{
		const TPair<ERFEKit, float> Racks[] = { { ERFEKit::Rattler, -290.f }, { ERFEKit::Scorcher, -185.f }, { ERFEKit::Patcher, 135.f } };
		for (const TPair<ERFEKit, float>& Entry : Racks)
		{
			World->SpawnActor<ARFERack>(C + FVector(-262, Entry.Value, 125), FRotator::ZeroRotator)->Setup(Entry.Key);
		}
		World->SpawnActor<ARFEDrillSwitch>(C + FVector(-262, 250, 140), FRotator::ZeroRotator);
		Seams.Add(World->SpawnActor<ARFESeam>(C + FVector(285, 240, 85), FRotator::ZeroRotator));
	}

	for (const int32 Side : { -1, 1 })
	{
		ARFESite* S = World->SpawnActor<ARFESite>(Center(Side), FRotator::ZeroRotator);
		S->Setup(this, Side);
		Sites.Add(S);
	}
	Nav.Build(*World, R, B);
	SkyActor = World->SpawnActor<ARFESky>();
	Music = World->SpawnActor<ARFEMusic>();

	for (const FVector2D& At : Burrows) { Holes.Add(World->SpawnActor<ARFEBurrow>(FVector(At, 0), FRotator(0, Holes.Num() * 37.f, 0))); }
	auto At = [&](int32 Hole) { return Holes[Hole]->GetActorLocation(); };

	auto Skirl = [&](int32 Hole, TArray<FVector> Rest, float Delay, const FVector& Cue = FVector::ZeroVector)
	{
		Rest.Insert(At(Hole), 0);
		ARFESkirl* S = World->SpawnActor<ARFESkirl>(At(Hole), FRotator(0, 180, 0));
		S->SetBurrow(Holes[Hole]);
		S->SetCue(Cue);
		S->SetRoute(Rest, Delay);
		Skirls.Add(S);
	};
	for (int32 i = 0; i < 4; ++i) { Skirl(i, {}, 0.f); }
	// Up the back of the fan ridge, over the saddle in a plume of salt and down the lane to Reed's wall.
	const FVector Saddle(8900, -2750, 270);
	Skirl(4, { FVector(8900, -2950, 0), R + FVector(4600, 300, 0), R + FVector(2100, -520, 0), R + FVector(1100, -560, 0), R + FVector(470, -260, 0) }, 1.f, Saddle);
	Skirl(5, { FVector(8900, -2550, 0), R + FVector(5200, -700, 0), R + FVector(2300, 200, 0), R + FVector(1050, 250, 0), R + FVector(470, 60, 0) }, 4.5f, Saddle);
	Skirl(4, { FVector(8900, -2700, 0), R + FVector(4000, -900, 0), R + FVector(1700, -900, 0), R + FVector(480, -120, 0) }, 9.f, Saddle);
	// Out through the basalt cleft, round the blind bend and onto Bell.
	const FVector Cleft(4150, 3500, 40);
	Skirl(6, { FVector(4150, 3480, 0), B + FVector(2300, 1250, 0), B + FVector(1250, 1150, 0), B + FVector(700, 900, 0), B + FVector(470, 80, 0) }, 2.f, Cleft);
	Skirl(7, { FVector(4150, 3560, 0), B + FVector(2300, 1050, 0), B + FVector(1150, 1000, 0), B + FVector(480, -150, 0) }, 7.f, Cleft);

	for (int32 i = 8; i < 11; ++i)
	{
		ARFESpitter* S = World->SpawnActor<ARFESpitter>(At(i), FRotator(0, 180, 0));
		S->SetBurrow(Holes[i]);
		Spitters.Add(S);
	}
}
