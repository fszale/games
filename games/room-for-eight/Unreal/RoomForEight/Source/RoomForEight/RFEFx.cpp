#include "RFEFx.h"
#include "RoomForEight.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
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

	UStaticMesh* ArtMesh(const TCHAR* Name)
	{
		UStaticMesh* Found = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/%s.%s"), Name, Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Found) { UE_LOG(LogRFE, Error, TEXT("Missing /Game/Art/%s. Run Tools/make_art.py and Tools/make_content.py."), Name); }
		return Found;
	}

	UMaterialInterface* Skin(const TCHAR* Name)
	{
		UMaterialInterface* Found = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
		// Content has not been generated yet. The engine material keeps the shapes visible.
		return Found ? Found : LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}

	UMaterialInstanceDynamic* Material(UObject* Outer, const FLinearColor& Color, float Glow, float Roughness)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Skin(TEXT("M_Flat")), Outer);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetScalarParameterValue(TEXT("Glow"), Glow);
		Mid->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		return Mid;
	}

	void Finish(AActor* Owner, UStaticMeshComponent* Part, bool bSolid)
	{
		Part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Part->SetMobility(EComponentMobility::Movable);
		if (bSolid) { Part->SetCollisionProfileName(TEXT("BlockAll")); }
		else { Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		Part->SetCanEverAffectNavigation(bSolid);
		Part->RegisterComponent();
		Owner->AddOwnedComponent(Part);
	}

	UStaticMeshComponent* Asset(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, const FVector& Location, const FRotator& Rotation, const FVector& Scale, bool bSolid)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
		Part->SetStaticMesh(ArtMesh(Name));
		Part->SetupAttachment(Parent);
		Part->SetRelativeTransform(FTransform(Rotation, Location, Scale));
		// A mark on the ground must not slide over whoever walks through it.
		Part->SetReceivesDecals(false);
		Finish(Owner, Part, bSolid);
		return Part;
	}

	UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, ERFEShape Shape, const FVector& Location, const FVector& Size,
		const FRotator& Rotation, UMaterialInterface* Material, bool bSolid)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
		Part->SetStaticMesh(Mesh(Shape));
		if (Material) { Part->SetMaterial(0, Material); }
		Part->SetupAttachment(Parent);
		Part->SetRelativeTransform(FTransform(Rotation, Location, Size / 100.f));
		Finish(Owner, Part, bSolid);
		return Part;
	}

	UInstancedStaticMeshComponent* Sprites(AActor* Owner, const TCHAR* Material, int32 Count)
	{
		UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(Owner, NAME_None, RF_Transient);
		Part->SetStaticMesh(ArtMesh(TEXT("SM_Quad")));
		Part->SetMaterial(0, Skin(Material));
		Part->SetupAttachment(Owner->GetRootComponent());
		Part->SetNumCustomDataFloats(5);
		Part->SetCastShadow(false);
		Part->bAffectDynamicIndirectLighting = false;
		Part->bAffectDistanceFieldLighting = false;
		Finish(Owner, Part, false);
		TArray<FTransform> Hidden;
		Hidden.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Count);
		Part->AddInstances(Hidden, false, true);
		return Part;
	}
}

namespace
{
	constexpr int32 SpriteCount = 360;
	constexpr int32 SolidCount = 150;
	constexpr int32 LightCount = 6;
	constexpr int32 MarkCount = 90, PrintCount = 110;
}

ARFEFx::ARFEFx()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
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
	SmokeDraw = RFEParts::Sprites(this, TEXT("M_Smoke"), SpriteCount);
	GlowDraw = RFEParts::Sprites(this, TEXT("M_Fire"), SpriteCount);
	GlowDraw->SetTranslucentSortPriority(1);
	ChipMesh = RFEParts::ArtMesh(TEXT("SM_Chip"));
	CaseMesh = RFEParts::ArtMesh(TEXT("SM_Case"));
	Solids.SetNum(SolidCount);
	for (int32 i = 0; i < SolidCount; ++i)
	{
		UMaterialInstanceDynamic* Mid = RFEParts::Material(this, FLinearColor::White);
		UStaticMeshComponent* Part = RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector::ZeroVector, FVector(1.f), FRotator::ZeroRotator, Mid);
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
	for (int32 i = 0; i < MarkCount + PrintCount; ++i)
	{
		UDecalComponent* Decal = NewObject<UDecalComponent>(this);
		Decal->SetupAttachment(RootComponent);
		Decal->SetMobility(EComponentMobility::Movable);
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(RFEParts::Skin(TEXT("M_Mark")), this);
		Decal->SetDecalMaterial(Mid);
		Decal->SetFadeScreenSize(0.004f);
		Decal->SetVisibility(false);
		Decal->RegisterComponent();
		Marks.Add(Decal);
		MarkMids.Add(Mid);
	}
	LightAge.Init(0.f, LightCount);
	LightLife.Init(0.f, LightCount);
	LightPeak.Init(0.f, LightCount);
}

// Sprites

ARFEFx::FSprite& ARFEFx::NewSprite(FCloud& Cloud)
{
	// When full, the oldest one makes room.
	if (Cloud.Live.Num() >= SpriteCount) { Cloud.Live.RemoveAt(0, EAllowShrinking::No); }
	FSprite& P = Cloud.Live.AddDefaulted_GetRef();
	P.Seed = FMath::RandRange(0, 3);
	P.Turn = FMath::FRandRange(0.f, 360.f);
	return P;
}

void ARFEFx::Smoke(const FVector& Location, const FVector& Velocity, float StartSize, float EndSize, float Life, const FLinearColor& Color, float Alpha)
{
	FSprite& P = NewSprite(Smokes);
	P.At = Location;
	P.Velocity = Velocity;
	P.StartSize = StartSize;
	P.EndSize = EndSize;
	P.Life = Life;
	P.Color = Color;
	P.Alpha = Alpha;
	P.Spin = FMath::FRandRange(-25.f, 25.f);
}

void ARFEFx::Fire(const FVector& Location, const FVector& Velocity, float StartSize, float EndSize, float Life, float Glow)
{
	FSprite& P = NewSprite(Glows);
	P.At = Location;
	P.Velocity = Velocity;
	P.StartSize = StartSize;
	P.EndSize = EndSize;
	P.Life = Life;
	P.Alpha = Glow;
	P.Spin = FMath::FRandRange(-120.f, 120.f);
	P.Kind = FSprite::EKind::Fire;
}

void ARFEFx::Spark(const FVector& Location, const FVector& Velocity, float Size, float Life, const FLinearColor& Color, float Glow, float Gravity)
{
	FSprite& P = NewSprite(Glows);
	P.At = Location;
	P.Velocity = Velocity;
	P.StartSize = P.EndSize = Size;
	P.Life = Life;
	P.Color = Color;
	P.Alpha = Glow;
	P.Gravity = Gravity;
	// Picture 4 is a plain soft dot.
	P.Seed = 4.f;
	P.Kind = FSprite::EKind::Spark;
}

void ARFEFx::DrawCloud(FCloud& Cloud, UInstancedStaticMeshComponent* Out, const FVector& Eye, float DeltaSeconds)
{
	for (int32 i = Cloud.Live.Num() - 1; i >= 0; --i)
	{
		FSprite& P = Cloud.Live[i];
		P.Age += DeltaSeconds;
		if (P.Age >= P.Life) { Cloud.Live.RemoveAt(i, EAllowShrinking::No); continue; }
		P.Velocity.Z -= P.Gravity * DeltaSeconds;
		// Smoke slows in the air. Everything else flies true.
		if (P.Kind == FSprite::EKind::Smoke) { P.Velocity *= FMath::Exp(-1.6f * DeltaSeconds); }
		P.At += P.Velocity * DeltaSeconds;
		P.Turn += P.Spin * DeltaSeconds;
	}
	if (Cloud.Live.IsEmpty() && Cloud.Shown == 0) { return; }
	// Far to near, so thin layers build up the right way round.
	TArray<int32> Order;
	Order.Reserve(Cloud.Live.Num());
	for (int32 i = 0; i < Cloud.Live.Num(); ++i) { Order.Add(i); }
	Order.Sort([&](int32 L, int32 R) { return FVector::DistSquared(Cloud.Live[L].At, Eye) > FVector::DistSquared(Cloud.Live[R].At, Eye); });

	const int32 Count = FMath::Max(Cloud.Live.Num(), Cloud.Shown);
	TArray<FTransform> Where;
	Where.Init(FTransform(FQuat::Identity, Eye, FVector::ZeroVector), Count);
	for (int32 n = 0; n < Order.Num(); ++n)
	{
		const FSprite& P = Cloud.Live[Order[n]];
		const float T = P.Age / P.Life;
		const FVector ToEye = (Eye - P.At).GetSafeNormal();
		float Size = FMath::Lerp(P.StartSize, P.EndSize, 1.f - FMath::Square(1.f - T)), Alpha = P.Alpha;
		FLinearColor Color = P.Color;
		FVector Up = FRotator(0, 0, P.Turn).RotateVector(FVector::UpVector);
		FMatrix Axes = FRotationMatrix::MakeFromX(ToEye);
		FVector Scale(1.f, Size / 100.f, Size / 100.f);
		if (P.Kind == FSprite::EKind::Smoke) { Alpha *= FMath::Clamp(T * 8.f, 0.f, 1.f) * FMath::Square(1.f - T); }
		else if (P.Kind == FSprite::EKind::Fire)
		{
			Color = FMath::Lerp(FLinearColor(1.f, 0.42f, 0.10f), FLinearColor(1.f, 0.10f, 0.008f), FMath::Clamp(T * 1.3f, 0.f, 1.f));
			Alpha *= FMath::Square(1.f - T);
		}
		else
		{
			// Long along the direction of travel as seen from here.
			Alpha *= 1.f - T;
			const FVector Flat = P.Velocity - ToEye * FVector::DotProduct(P.Velocity, ToEye);
			Scale.Z *= 1.f + FMath::Min(9.f, static_cast<float>(Flat.Size()) * 0.018f / FMath::Max(0.5f, P.StartSize));
			Axes = FRotationMatrix::MakeFromXZ(ToEye, Flat.IsNearlyZero() ? FVector::UpVector : Flat);
			Up = FVector::UpVector;
		}
		const FQuat Face = P.Kind == FSprite::EKind::Spark ? Axes.ToQuat() : Axes.ToQuat() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(P.Turn));
		Where[n] = FTransform(Face, P.At, Scale);
		const float Data[] = { Color.R, Color.G, Color.B, Alpha, P.Seed };
		Out->SetCustomData(n, MakeArrayView(Data, 5), false);
	}
	Out->BatchUpdateInstancesTransforms(0, Where, true, true, true);
	Cloud.Shown = Cloud.Live.Num();
}

void ARFEFx::Mark(const FVector& Location, const FVector& Normal, float Size, ERFEMark Kind, float Depth)
{
	if (Marks.IsEmpty()) { return; }
	const int32 i = NextMark;
	NextMark = (NextMark + 1) % MarkCount;
	const FRotator Face = (-Normal).Rotation();
	Marks[i]->DecalSize = FVector(Depth, Size, Size);
	Marks[i]->SetWorldLocationAndRotation(Location, (Face.Quaternion() * FQuat(FVector::ForwardVector, FMath::FRand() * 2.f * PI)));
	Marks[i]->SetSortOrder(NextMark);
	Marks[i]->SetVisibility(true);
	Marks[i]->MarkRenderStateDirty();
	MarkMids[i]->SetScalarParameterValue(TEXT("Kind"), static_cast<float>(Kind));
	MarkMids[i]->SetScalarParameterValue(TEXT("Born"), GetWorld()->GetTimeSeconds());
	MarkMids[i]->SetScalarParameterValue(TEXT("Seed"), FMath::FRand());
}

void ARFEFx::Print(const FVector& At, float Yaw, float Size, ERFEMark Kind)
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (Marks.Num() < MarkCount + PrintCount || !Camera || FVector::DistSquared(Camera->GetCameraLocation(), At) > FMath::Square(3200.f)) { return; }
	const int32 i = MarkCount + NextPrint;
	NextPrint = (NextPrint + 1) % PrintCount;
	Marks[i]->DecalSize = FVector(22.f, Size, Size);
	Marks[i]->SetWorldLocationAndRotation(At, FRotator(-90.f, Yaw, 0.f));
	Marks[i]->SetSortOrder(-1);
	Marks[i]->SetVisibility(true);
	Marks[i]->MarkRenderStateDirty();
	MarkMids[i]->SetScalarParameterValue(TEXT("Kind"), static_cast<float>(Kind));
	MarkMids[i]->SetScalarParameterValue(TEXT("Born"), GetWorld()->GetTimeSeconds());
	MarkMids[i]->SetScalarParameterValue(TEXT("Seed"), FMath::FRand());
}

void ARFEFx::Dust(const FVector& Location, const FVector& Velocity, float Size)
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera || FVector::DistSquared(Camera->GetCameraLocation(), Location) > FMath::Square(4500.f)) { return; }
	Smoke(Location, Velocity, Size * 0.3f, Size, FMath::FRandRange(0.7f, 1.3f), FLinearColor(0.20f, 0.17f, 0.13f), 0.30f);
	// Clods and drops, since the ground is wet.
	for (int32 i = 0; i < 2; ++i) { Spark(Location, Velocity * 0.6f + FMath::VRand() * 130.f + FVector(0, 0, 150), Size * 0.016f, 0.45f, FLinearColor(0.10f, 0.08f, 0.055f), 0.7f, 900.f); }
}

// Solid bits

int32 ARFEFx::TakeSolid(UStaticMesh* Mesh, const FLinearColor& Color, float Glow)
{
	const int32 Index = Next;
	Next = (Next + 1) % SolidCount;
	Pool[Index]->SetStaticMesh(Mesh);
	Pool[Index]->SetMaterial(0, Mids[Index]);
	Mids[Index]->SetVectorParameterValue(TEXT("Color"), Color);
	Mids[Index]->SetScalarParameterValue(TEXT("Glow"), Glow);
	Mids[Index]->SetScalarParameterValue(TEXT("Metallic"), 0.f);
	Mids[Index]->SetScalarParameterValue(TEXT("Roughness"), 0.8f);
	Pool[Index]->SetVisibility(true);
	Solids[Index] = FSolid();
	return Index;
}

void ARFEFx::Chip(const FVector& Location, const FVector& Velocity, float Size, float Life, const FLinearColor& Color)
{
	if (Pool.IsEmpty()) { return; }
	const int32 i = TakeSolid(ChipMesh, Color, 0.f);
	FSolid& P = Solids[i];
	P.Velocity = Velocity;
	P.Life = Life;
	P.Scale = FVector(FMath::FRandRange(0.6f, 1.3f), FMath::FRandRange(0.6f, 1.3f), FMath::FRandRange(0.4f, 1.f)) * Size / 100.f;
	P.Tumble = FRotator(FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f), 0);
	Pool[i]->SetWorldTransform(FTransform(FMath::VRand().Rotation(), Location, P.Scale));
}

void ARFEFx::Case(const FVector& Location, const FVector& Velocity, float Floor)
{
	if (Pool.IsEmpty()) { return; }
	const int32 i = TakeSolid(CaseMesh, FLinearColor(0.42f, 0.27f, 0.10f), 0.f);
	Mids[i]->SetScalarParameterValue(TEXT("Metallic"), 1.f);
	Mids[i]->SetScalarParameterValue(TEXT("Roughness"), 0.3f);
	FSolid& P = Solids[i];
	P.Velocity = Velocity;
	P.Life = 5.f;
	P.Floor = Floor + 0.8f;
	P.Tumble = FRotator(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-300.f, 300.f), 0);
	Pool[i]->SetWorldTransform(FTransform(Velocity.Rotation(), Location, P.Scale));
}

void ARFEFx::Streak(const FVector& From, const FVector& To, float Width, float Life, const FLinearColor& Color, float Glow)
{
	if (Pool.IsEmpty()) { return; }
	const int32 i = TakeSolid(RFEParts::Mesh(ERFEShape::Cube), Color, Glow);
	FSolid& P = Solids[i];
	P.Life = Life;
	P.bStreak = true;
	P.Scale = FVector(FVector::Dist(From, To), Width, Width) / 100.f;
	Pool[i]->SetWorldTransform(FTransform((To - From).Rotation(), (From + To) * 0.5f, P.Scale));
}

void ARFEFx::Impact(const FVector& Location, const FVector& Normal, const FLinearColor& Color, int32 Count)
{
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Dir = (Normal + FMath::VRand() * 0.8f).GetSafeNormal();
		Chip(Location + Normal * 2.f, Dir * FMath::FRandRange(120.f, 400.f), FMath::FRandRange(1.5f, 5.f), FMath::FRandRange(0.4f, 0.9f), Color);
	}
	Smoke(Location + Normal * 6.f, Normal * 130.f, 12.f, 75.f, 0.7f, FMath::Lerp(Color, RFEColor::Salt(), 0.5f), 0.55f);
	for (int32 i = 0; i < 4; ++i) { Spark(Location + Normal * 2.f, (Normal + FMath::VRand() * 0.9f) * FMath::FRandRange(180.f, 520.f), FMath::FRandRange(0.7f, 1.6f), FMath::FRandRange(0.12f, 0.34f), RFEColor::Amber(), 7.f, 900.f); }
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
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector Eye = Camera ? Camera->GetCameraLocation() : FVector::ZeroVector;
	DrawCloud(Smokes, SmokeDraw, Eye, DeltaSeconds);
	DrawCloud(Glows, GlowDraw, Eye, DeltaSeconds);
	for (int32 i = 0; i < Pool.Num(); ++i)
	{
		FSolid& P = Solids[i];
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
			Pool[i]->SetWorldScale3D(FVector(P.Scale.X, P.Scale.Y * (1.f - T), P.Scale.Z * (1.f - T)));
			continue;
		}
		FVector At = Pool[i]->GetComponentLocation();
		if (At.Z <= P.Floor && FMath::Abs(P.Velocity.Z) < 40.f) { continue; }
		P.Velocity.Z -= 980.f * DeltaSeconds;
		At += P.Velocity * DeltaSeconds;
		if (At.Z < P.Floor)
		{
			At.Z = P.Floor;
			if (P.Velocity.Z < -150.f) { Play(this, TEXT("S_Case"), At, 0.16f, FMath::FRandRange(0.9f, 1.2f)); }
			P.Velocity = FVector(P.Velocity.X * 0.45f, P.Velocity.Y * 0.45f, -P.Velocity.Z * 0.34f);
			P.Tumble *= 0.4f;
			if (P.Velocity.Z < 45.f) { P.Velocity = FVector::ZeroVector; Pool[i]->SetWorldRotation(FRotator(0, FMath::FRand() * 360.f, 0)); }
		}
		Pool[i]->SetWorldLocation(At);
		if (!P.Velocity.IsZero()) { Pool[i]->AddLocalRotation(P.Tumble * DeltaSeconds); }
		if (P.Floor < -50000.f) { Pool[i]->SetWorldScale3D(P.Scale * (1.f - FMath::Square(T))); }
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

void ARFEFx::PlaySound(const UObject* Context, USoundBase* What, const FVector& Location, float Volume, float Pitch)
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
	if (What) { UGameplayStatics::PlaySoundAtLocation(Context, What, Location, Volume, Pitch, 0.f, Falloff.Get()); }
}

void ARFEFx::Play(const UObject* Context, const TCHAR* Name, const FVector& Location, float Volume, float Pitch) { PlaySound(Context, Sound(Name), Location, Volume, Pitch); }

void ARFEFx::Play2D(const UObject* Context, const TCHAR* Name, float Volume, float Pitch)
{
	if (USoundBase* S = Sound(Name)) { UGameplayStatics::PlaySound2D(Context, S, Volume, Pitch); }
}
