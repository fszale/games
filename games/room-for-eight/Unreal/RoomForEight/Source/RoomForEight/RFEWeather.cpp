#include "RFEWeather.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFELane.h"
#include "RFESoldier.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"

namespace
{
	constexpr float FlareLife = 17.f, FlareReach = 3400.f;
	constexpr int32 DropCount = 220;
	const float SheetSize[] = { 260.f, 620.f, 1300.f, 2600.f };
}

ARFEWeather::ARFEWeather()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARFEWeather::Setup(ARFESingingCut* InMap)
{
	Map = InMap;
	Shared = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/MPC_Weather.MPC_Weather"));
	for (const float R : SheetSize)
	{
		UStaticMeshComponent* S = RFEParts::Asset(this, RootComponent, TEXT("SM_RainSheet"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(R / 100.f, R / 100.f, R / 60.f));
		S->SetUsingAbsoluteLocation(true);
		S->SetUsingAbsoluteRotation(true);
		S->SetCastShadow(false);
		UMaterialInstanceDynamic* M = S->CreateDynamicMaterialInstance(0);
		if (M) { M->SetScalarParameterValue(TEXT("Size"), R / 100.f); }
		SheetMids.Add(M);
		S->SetVisibility(false);
		Sheets.Add(S);
	}
	Splashes = RFEParts::Sprites(this, TEXT("M_Splash"), DropCount);
	Drops.SetNum(DropCount);
	for (int32 i = 0; i < 2; ++i)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent);
		L->SetUsingAbsoluteLocation(true);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetAttenuationRadius(5200.f);
		L->SetLightColor(FLinearColor(1.f, 0.42f, 0.24f));
		L->SetSourceRadius(6.f);
		// One flare throws shadows. A second one at the same time does not.
		L->SetCastShadows(i == 0);
		L->SetVolumetricScatteringIntensity(2.2f);
		L->SetVisibility(false);
		L->RegisterComponent();
		FlareLights.Add(L);
		UStaticMeshComponent* Look = RFEParts::Add(this, RootComponent, ERFEShape::Sphere, FVector::ZeroVector, FVector(16), FRotator::ZeroRotator, RFEParts::Material(this, FLinearColor(1.f, 0.5f, 0.3f), 260.f, 1.f));
		Look->SetUsingAbsoluteLocation(true);
		Look->SetCastShadow(false);
		Look->SetVisibility(false);
		FlareLooks.Add(Look);
	}
	// Things that stand far out and are only there while the sky is lit.
	const TCHAR* const Far[] = { TEXT("SM_FarBrute"), TEXT("SM_FarStalk"), TEXT("SM_FarBrute") };
	for (const TCHAR* Name : Far)
	{
		UStaticMeshComponent* S = RFEParts::Asset(this, RootComponent, Name, FVector::ZeroVector);
		S->SetUsingAbsoluteLocation(true);
		S->SetCastShadow(false);
		S->SetVisibility(false);
		for (int32 k = 0; k < S->GetNumMaterials(); ++k) { S->SetMaterial(k, RFEParts::Skin(TEXT("M_FarShape"))); }
		Shapes.Add(S);
	}
	auto Loop = [this](const TCHAR* Name)
	{
		USoundBase* What = ARFEFx::Sound(Name);
		UAudioComponent* A = What ? UGameplayStatics::SpawnSound2D(this, What, 0.01f, 1.f, 0.f, nullptr, true, false) : nullptr;
		return A;
	};
	RainSound = Loop(TEXT("S_Rain"));
	RoofSound = Loop(TEXT("S_RainRoof"));
	Look(0.f);
}

void ARFEWeather::Ask(float InRain, float InFog, float InStorm) { RainTo = InRain; FogTo = InFog; StormTo = InStorm; }

void ARFEWeather::Jump(float InRain, float InFog, float InStorm, float InWet)
{
	Ask(InRain, InFog, InStorm);
	Rain = InRain;
	Fog = InFog;
	Storm = InStorm;
	Wet = Fill = InWet;
	Look(0.f);
}

bool ARFEWeather::IsLit(const FVector& At) const
{
	if (Bolt > 0.25f) { return true; }
	for (const FFlare& F : Flares) { if (F.bOn && F.Age > F.Rise && FVector::Dist2D(F.At, At) < FlareReach) { return true; } }
	return false;
}

int32 ARFEWeather::FlareCount() const { return static_cast<int32>(Flares[0].bOn) + static_cast<int32>(Flares[1].bOn); }

void ARFEWeather::ClearFlares()
{
	for (int32 i = 0; i < 2; ++i) { Flares[i].bOn = false; if (FlareLights.IsValidIndex(i)) { FlareLights[i]->SetVisibility(false); FlareLooks[i]->SetVisibility(false); } }
}

void ARFEWeather::Flare(const FVector& From, const FVector& Over)
{
	const int32 i = !Flares[0].bOn ? 0 : !Flares[1].bOn ? 1 : Flares[0].Age > Flares[1].Age ? 0 : 1;
	FFlare& F = Flares[i];
	F.bOn = true;
	F.Age = F.Tail = 0.f;
	F.From = F.At = From;
	F.Drift = FVector(Over.X, Over.Y, 1500.f);
	F.Seed = FMath::FRand() * 10.f;
	ARFEFx::Play(this, TEXT("S_Flare"), From, 1.f);
}

void ARFEWeather::Strike()
{
	++Strikes;
	BoltAge = 0.f;
	Loud = FMath::FRandRange(0.6f, 1.f);
	Thunder = FMath::Lerp(2.6f, 0.35f, Loud);
	NextBolt = FMath::FRandRange(5.f, 15.f) / FMath::Max(0.3f, Storm);
	// They are never in the same place twice.
	for (int32 i = 0; i < Shapes.Num(); ++i)
	{
		const float Y = FMath::FRandRange(-7500.f, 7500.f), X = FMath::FRandRange(7200.f, 9800.f);
		Shapes[i]->SetWorldLocation(FVector(X, Y, -60.f));
		Shapes[i]->SetWorldRotation(FRotator(0, 180.f + FMath::FRandRange(-50.f, 50.f), 0));
		Shapes[i]->SetWorldScale3D(FVector(FMath::FRandRange(0.8f, 1.5f)));
	}
}

void ARFEWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Map) { return; }
	Rain = FMath::FInterpConstantTo(Rain, RainTo, DeltaSeconds, 0.09f);
	Fog = FMath::FInterpConstantTo(Fog, FogTo, DeltaSeconds, 0.055f);
	Storm = FMath::FInterpConstantTo(Storm, StormTo, DeltaSeconds, 0.09f);
	// Mud soaks through in half a minute of real rain and never dries out. Puddles fill slower and drain slower still.
	Wet = FMath::Clamp(Wet + DeltaSeconds * (Rain > 0.1f ? Rain * 0.03f : -0.004f), 0.4f, 1.f);
	Fill = FMath::Clamp(Fill + DeltaSeconds * (Rain > 0.1f ? Rain * 0.013f : -0.0025f), 0.3f, 1.f);
	BoltAge += DeltaSeconds;
	if (Storm > 0.25f && (NextBolt -= DeltaSeconds) <= 0.f) { Strike(); }
	if (Thunder > 0.f && (Thunder -= DeltaSeconds) <= 0.f) { ARFEFx::Play2D(this, Loud > 0.8f ? TEXT("S_ThunderNear") : TEXT("S_Thunder"), 0.55f + 0.45f * Loud, FMath::FRandRange(0.85f, 1.1f)); }
	Look(DeltaSeconds);
	TickFlares(DeltaSeconds);
	TickSplashes(DeltaSeconds);
}

void ARFEWeather::Look(float DeltaSeconds)
{
	// Two or three strokes close together, then dark again.
	auto Stroke = [this](float At, float Fade) { const float T = BoltAge - At; return T < 0.f ? 0.f : FMath::Exp(-T / Fade); };
	Bolt = BoltAge > 1.6f ? 0.f : FMath::Clamp(Loud * FMath::Max3(Stroke(0.f, 0.05f) * 0.7f, Stroke(0.13f, 0.09f), Stroke(0.42f, 0.16f) * 0.8f), 0.f, 1.f);
	for (UStaticMeshComponent* S : Shapes) { S->SetVisibility(Bolt > 0.04f); }
	if (Map) { Map->SetMood(Rain, Fog, Storm, Bolt); }
	if (Shared)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Rain"), Rain);
		UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Wet"), Wet);
		UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Fill"), Fill);
		UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Bolt"), Bolt);
		UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Dim"), FMath::Clamp(FMath::Max3(Rain * 0.75f, Storm, Fog), 0.f, 1.f));
	}
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam) { return; }
	const FVector Eye = Cam->GetCameraLocation();
	const bool bUnder = Map->ShelterAt(Eye - FVector(0, 0, 150)) != 0 || Eye.Z < -20.f;
	for (int32 i = 0; i < Sheets.Num(); ++i)
	{
		// Under a roof only the sheets beyond the walls are left.
		const bool bOn = Rain > 0.03f && !(bUnder && i < 2);
		Sheets[i]->SetVisibility(bOn);
		if (!bOn) { continue; }
		Sheets[i]->SetWorldLocation(Eye);
		if (SheetMids[i]) { SheetMids[i]->SetScalarParameterValue(TEXT("Amount"), Rain); }
	}
	if (RainSound) { RainSound->SetVolumeMultiplier(FMath::Max(0.001f, Rain * (bUnder ? 0.28f : 0.62f))); }
	if (RoofSound) { RoofSound->SetVolumeMultiplier(FMath::Max(0.001f, Rain * (bUnder ? 0.6f : 0.02f))); }
	// Steam and midges over the mud, only near the eye.
	ARFEFx* Fx = ARFEFx::Get(this);
	if (!Fx || DeltaSeconds <= 0.f) { return; }
	Steam -= DeltaSeconds;
	if (Steam <= 0.f)
	{
		Steam = FMath::FRandRange(0.25f, 0.5f);
		const FVector D = FRotator(0, Cam->GetCameraRotation().Yaw + FMath::FRandRange(-60.f, 60.f), 0).Vector();
		const FVector At(Eye.X + D.X * FMath::FRandRange(700.f, 2600.f), Eye.Y + D.Y * FMath::FRandRange(700.f, 2600.f), 30.f);
		if (Map->ShelterAt(At) == 0) { Fx->Smoke(At, FVector(18, 10, 14), 160.f, 520.f, 5.5f, FLinearColor(0.21f, 0.24f, 0.21f), 0.10f + 0.10f * Fog); }
	}
	Bugs -= DeltaSeconds;
	if (Bugs <= 0.f && Rain < 0.35f && !bUnder)
	{
		Bugs = 0.09f;
		const FVector At = Eye + Cam->GetCameraRotation().Vector() * FMath::FRandRange(200.f, 900.f) + FMath::VRand() * 220.f;
		Fx->Spark(At, FMath::VRand() * 70.f, 0.7f, 1.4f, FLinearColor(0.35f, 0.42f, 0.16f), 0.35f, -4.f);
	}
}

void ARFEWeather::TickFlares(float DeltaSeconds)
{
	ARFEFx* Fx = ARFEFx::Get(this);
	for (int32 i = 0; i < 2; ++i)
	{
		FFlare& F = Flares[i];
		if (!F.bOn) { continue; }
		F.Age += DeltaSeconds;
		const FVector Was = F.At;
		float Power = 0.f;
		if (F.Age < F.Rise)
		{
			const float A = F.Age / F.Rise;
			F.At = FMath::Lerp(F.From, F.Drift, A) + FVector(0, 0, 900.f * A * (1.f - A));
			Power = 0.12f;
		}
		else
		{
			// Swings under its parachute, so every shadow on the ground swings with it.
			const float T = F.Age - F.Rise, Left = FlareLife - F.Age;
			F.At = F.Drift + FVector(FMath::Sin(T * 1.1f + F.Seed) * 190.f + T * 22.f, FMath::Cos(T * 0.8f + F.Seed) * 220.f, -T * 62.f);
			Power = FMath::Clamp(T * 5.f, 0.f, 1.f) * FMath::Clamp(Left / 2.5f, 0.f, 1.f) * (0.86f + 0.14f * FMath::Sin(T * 37.f) * FMath::Sin(T * 23.f));
			if (F.Age - DeltaSeconds < F.Rise) { ARFEFx::Play(this, TEXT("S_FlarePop"), F.At, 1.f); }
		}
		const bool bUp = F.Age < FlareLife;
		F.bOn = bUp;
		FlareLights[i]->SetVisibility(bUp);
		FlareLooks[i]->SetVisibility(bUp);
		FlareLights[i]->SetWorldLocation(F.At);
		FlareLooks[i]->SetWorldLocation(F.At);
		FlareLights[i]->SetIntensity(5200.f * Power);
		F.Tail += DeltaSeconds;
		if (Fx && F.Tail > 0.05f)
		{
			F.Tail = 0.f;
			Fx->Smoke(Was, FVector(12, 8, 30), 16.f, 130.f, 2.6f, FLinearColor(0.5f, 0.3f, 0.24f), 0.28f);
			Fx->Spark(F.At, FMath::VRand() * 80.f, 2.f, 0.8f, FLinearColor(1.f, 0.5f, 0.3f), 9.f, 400.f);
		}
	}
}

void ARFEWeather::TickSplashes(float DeltaSeconds)
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam || !Splashes) { return; }
	const FVector Eye = Cam->GetCameraLocation();
	const float Yaw = Cam->GetCameraRotation().Yaw;
	int32 Fresh = Rain > 0.05f ? FMath::Min(16, FMath::RandHelper(2) + FMath::CeilToInt32(Rain * DropCount * DeltaSeconds / 0.24f)) : 0;
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	while (Fresh-- > 0)
	{
		// Drops land on whatever is highest, so roofs and shields get theirs and floors inside do not.
		const float Far = 160.f + 1500.f * FMath::Square(FMath::FRand());
		const FVector At = Eye + FRotator(0, Yaw + FMath::FRandRange(-62.f, 62.f), 0).Vector() * Far;
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, FVector(At.X, At.Y, 1200.f), FVector(At.X, At.Y, -320.f), Static)) { continue; }
		FSplash& S = Drops[NextDrop];
		NextDrop = (NextDrop + 1) % DropCount;
		S.At = Hit.ImpactPoint;
		S.Age = 0.f;
		S.Life = FMath::FRandRange(0.16f, 0.3f);
		S.Size = FMath::FRandRange(7.f, 15.f) * (0.8f + Far / 1400.f);
	}
	TArray<FTransform> Out;
	Out.Reserve(DropCount);
	for (int32 i = 0; i < DropCount; ++i)
	{
		FSplash& S = Drops[i];
		S.Age += DeltaSeconds;
		const float A = S.Age / S.Life;
		const bool bOn = A < 1.f;
		const float Size = bOn ? S.Size * (0.5f + A) : 0.f;
		const FRotator Turn = bOn ? FRotator(0, (Eye - S.At).Rotation().Yaw, 0) : FRotator::ZeroRotator;
		Out.Add(FTransform(Turn, S.At + FVector(0, 0, Size * 0.42f), FVector(1.f, Size / 100.f, Size / 100.f)));
		if (bOn)
		{
			const float C[] = { 0.55f, 0.6f, 0.62f, 0.5f * (1.f - A) * (0.4f + 0.6f * Rain), FMath::Frac(i * 0.37f) };
			for (int32 k = 0; k < 5; ++k) { Splashes->SetCustomDataValue(i, k, C[k], false); }
		}
	}
	Splashes->BatchUpdateInstancesTransforms(0, Out, true, true, true);
}
