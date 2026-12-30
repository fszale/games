#include "RFEFx.h"
#include "RoomForEight.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace RFEParts
{
	UStaticMesh* Mesh(ERFEShape Shape)
	{
		static const TCHAR* Paths[] = {
			TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Engine/BasicShapes/Sphere.Sphere"),
			TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), TEXT("/Engine/BasicShapes/Cone.Cone") };
		return LoadObject<UStaticMesh>(nullptr, Paths[static_cast<int32>(Shape)]);
	}

	UMaterialInstanceDynamic* Material(UObject* Outer, const FLinearColor& Color, float Glow, float Grain, float Roughness)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Grain > 0.f
			? TEXT("/Game/Materials/M_Grain.M_Grain") : TEXT("/Game/Materials/M_Flat.M_Flat"));
		if (!Base)
		{
			// Content has not been generated yet. The engine material keeps the shapes visible.
			Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, Outer);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetScalarParameterValue(TEXT("Glow"), Glow);
		Mid->SetScalarParameterValue(TEXT("Grain"), Grain);
		Mid->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		return Mid;
	}

	UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, ERFEShape Shape, const FVector& Location, const FVector& Size,
		const FRotator& Rotation, UMaterialInstanceDynamic* Material, bool bSolid)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
		Part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Part->SetStaticMesh(Mesh(Shape));
		Part->SetMaterial(0, Material);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetupAttachment(Parent);
		Part->SetRelativeLocationAndRotation(Location, Rotation);
		Part->SetRelativeScale3D(Size / 100.f);
		if (bSolid)
		{
			Part->SetCollisionProfileName(TEXT("BlockAll"));
		}
		else
		{
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		Part->SetCanEverAffectNavigation(bSolid);
		Part->RegisterComponent();
		Owner->AddOwnedComponent(Part);
		return Part;
	}
}

namespace
{
	constexpr int32 PoolSize = 260;
	constexpr int32 LightCount = 6;
}

ARFEFx::ARFEFx()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ARFEFx* ARFEFx::Get(const UObject* Context)
{
	UWorld* World = Context ? Context->GetWorld() : nullptr;
	if (!World || World->bIsTearingDown) { return nullptr; }
	for (TActorIterator<ARFEFx> It(World); It; ++It) { return *It; }
	return World->SpawnActor<ARFEFx>();
}

void ARFEFx::BeginPlay()
{
	Super::BeginPlay();
	Particles.SetNum(PoolSize);
	for (int32 i = 0; i < PoolSize; ++i)
	{
		UMaterialInstanceDynamic* Mid = RFEParts::Material(this, FLinearColor::White);
		UStaticMeshComponent* Part = RFEParts::Add(this, RootComponent, ERFEShape::Sphere, FVector::ZeroVector, FVector(1.f), FRotator::ZeroRotator, Mid);
		Part->SetCastShadow(false);
		Part->bAffectDynamicIndirectLighting = false;
		Part->bAffectDistanceFieldLighting = false;
		Part->SetVisibility(false);
		Pool.Add(Part);
		Mids.Add(Mid);
	}
	for (int32 i = 0; i < LightCount; ++i)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(false);
		Light->SetAttenuationRadius(700.f);
		Light->SetVisibility(false);
		Light->RegisterComponent();
		Lights.Add(Light);
	}
	LightAge.Init(0.f, LightCount);
	LightLife.Init(0.f, LightCount);
	LightPeak.Init(0.f, LightCount);
}

int32 ARFEFx::Take(ERFEShape Shape, const FLinearColor& Color, float Glow)
{
	const int32 Index = Next;
	Next = (Next + 1) % PoolSize;
	Pool[Index]->SetStaticMesh(RFEParts::Mesh(Shape));
	Mids[Index]->SetVectorParameterValue(TEXT("Color"), Color);
	Mids[Index]->SetScalarParameterValue(TEXT("Glow"), Glow);
	Pool[Index]->SetVisibility(true);
	Particles[Index] = FParticle();
	return Index;
}

void ARFEFx::Puff(const FVector& Location, const FVector& Velocity, float StartSize, float EndSize, float Life, const FLinearColor& Color, float Glow, float Gravity)
{
	if (Pool.IsEmpty()) { return; }
	const int32 i = Take(ERFEShape::Sphere, Color, Glow);
	FParticle& P = Particles[i];
	P.Velocity = Velocity;
	P.Life = Life;
	P.StartSize = StartSize;
	P.EndSize = EndSize;
	P.Gravity = Gravity;
	Pool[i]->SetWorldLocationAndRotation(Location, FRotator::ZeroRotator);
	Pool[i]->SetWorldScale3D(FVector(StartSize / 100.f));
}

void ARFEFx::Streak(const FVector& From, const FVector& To, float Width, float Life, const FLinearColor& Color, float Glow)
{
	if (Pool.IsEmpty()) { return; }
	const int32 i = Take(ERFEShape::Cube, Color, Glow);
	FParticle& P = Particles[i];
	P.Life = Life;
	P.bStreak = true;
	P.StreakScale = FVector(FVector::Dist(From, To), Width, Width) / 100.f;
	Pool[i]->SetWorldLocationAndRotation((From + To) * 0.5f, (To - From).Rotation());
	Pool[i]->SetWorldScale3D(P.StreakScale);
}

void ARFEFx::Impact(const FVector& Location, const FVector& Normal, const FLinearColor& Color, int32 Count)
{
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Dir = (Normal + FMath::VRand() * 0.8f).GetSafeNormal();
		Puff(Location + Normal * 2.f, Dir * FMath::FRandRange(120.f, 380.f), FMath::FRandRange(3.f, 7.f), 1.f, FMath::FRandRange(0.2f, 0.45f), Color, 0.3f, 700.f);
	}
	Puff(Location, Normal * 60.f, 8.f, 32.f, 0.22f, Color * 0.8f, 0.f);
}

void ARFEFx::Flash(const FVector& Location, const FLinearColor& Color, float Intensity, float Life)
{
	if (Lights.IsEmpty()) { return; }
	const int32 i = NextLight;
	NextLight = (NextLight + 1) % LightCount;
	Lights[i]->SetWorldLocation(Location);
	Lights[i]->SetLightColor(Color);
	Lights[i]->SetIntensity(Intensity);
	Lights[i]->SetVisibility(true);
	LightAge[i] = 0.f;
	LightLife[i] = Life;
	LightPeak[i] = Intensity;
}

void ARFEFx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 i = 0; i < Pool.Num(); ++i)
	{
		FParticle& P = Particles[i];
		if (P.Life <= 0.f) { continue; }
		P.Age += DeltaSeconds;
		if (P.Age >= P.Life)
		{
			P.Life = 0.f;
			Pool[i]->SetVisibility(false);
			continue;
		}
		const float T = P.Age / P.Life;
		if (P.bStreak)
		{
			Pool[i]->SetWorldScale3D(FVector(P.StreakScale.X, P.StreakScale.Y * (1.f - T), P.StreakScale.Z * (1.f - T)));
			continue;
		}
		P.Velocity.Z -= P.Gravity * DeltaSeconds;
		Pool[i]->SetWorldLocation(Pool[i]->GetComponentLocation() + P.Velocity * DeltaSeconds);
		// Shrink away at the end so opaque puffs never pop.
		const float Fade = 1.f - FMath::Square(FMath::Max(0.f, (T - 0.6f) / 0.4f));
		Pool[i]->SetWorldScale3D(FVector(FMath::Max(0.002f, FMath::Lerp(P.StartSize, P.EndSize, T) * Fade / 100.f)));
	}
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		if (LightLife[i] <= 0.f) { continue; }
		LightAge[i] += DeltaSeconds;
		if (LightAge[i] >= LightLife[i])
		{
			LightLife[i] = 0.f;
			Lights[i]->SetVisibility(false);
		}
		else
		{
			Lights[i]->SetIntensity(LightPeak[i] * (1.f - LightAge[i] / LightLife[i]));
		}
	}
}

USoundBase* ARFEFx::Sound(const TCHAR* Name)
{
	return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
}

void ARFEFx::Play(const UObject* Context, const TCHAR* Name, const FVector& Location, float Volume, float Pitch)
{
	static TWeakObjectPtr<USoundAttenuation> Falloff;
	if (!Falloff.IsValid())
	{
		USoundAttenuation* New = NewObject<USoundAttenuation>();
		New->AddToRoot();
		New->Attenuation.AttenuationShapeExtents = FVector(400.f);
		New->Attenuation.FalloffDistance = 9000.f;
		New->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Falloff = New;
	}
	if (USoundBase* S = Sound(Name)) { UGameplayStatics::PlaySoundAtLocation(Context, S, Location, Volume, Pitch, 0.f, Falloff.Get()); }
}

void ARFEFx::Play2D(const UObject* Context, const TCHAR* Name, float Volume, float Pitch)
{
	if (USoundBase* S = Sound(Name)) { UGameplayStatics::PlaySound2D(Context, S, Volume, Pitch); }
}
