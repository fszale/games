#include "RFEWorks.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFEKit.h"
#include "RFESiege.h"
#include "RFESoldier.h"
#include "RFESwarm.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "RFEVoices.h"
#include "RFEWeather.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	void Say(const AActor* A, const FString& Line, const FLinearColor& Color) { if (ARFEGameMode* G = A->GetWorld()->GetAuthGameMode<ARFEGameMode>()) { G->Say(Line, Color); } }
	USceneComponent* Joint(AActor* Owner, USceneComponent* Parent, const FVector& At)
	{
		USceneComponent* J = NewObject<USceneComponent>(Owner);
		J->SetupAttachment(Parent);
		J->SetRelativeLocation(At);
		J->RegisterComponent();
		return J;
	}
	UPointLightComponent* Glow(AActor* Owner, USceneComponent* Parent, const FVector& At, const FLinearColor& Color, float Candelas, float Reach)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(Owner);
		L->SetupAttachment(Parent);
		L->SetRelativeLocation(At);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(Candelas);
		L->SetAttenuationRadius(Reach);
		L->SetLightColor(Color);
		L->SetCastShadows(false);
		L->SetVisibility(false);
		L->RegisterComponent();
		return L;
	}
	void SetSolid(UStaticMeshComponent* C, bool bOn) { C->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); }
	void Shake(const AActor* A, const FVector& At, float Strength, float Far)
	{
		if (ARFESoldier* Me = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(A, 0))) { Me->Jolt(Strength * FMath::Clamp(1.f - FVector::Dist(Me->GetActorLocation(), At) / Far, 0.f, 1.f)); }
	}
	/** Where a builder's sparks land on something round. */
	FVector Skin(const AActor* A, float Radius, float Height)
	{
		const APawn* P = UGameplayStatics::GetPlayerPawn(A, 0);
		const FVector Way = P ? ((P->GetActorLocation() - A->GetActorLocation()) * FVector(1, 1, 0)).GetSafeNormal() : FVector::ForwardVector;
		return A->GetActorLocation() + Way * Radius + FVector(0, 0, Height);
	}
	void Wreck(const AActor* A, float Size)
	{
		const FVector At = A->GetActorLocation();
		ARFEFx::Play(A, TEXT("S_Blast"), At, 1.f, 0.85f);
		Shake(A, At, 1.f, 2600.f);
		ARFEFx* Fx = ARFEFx::Get(A);
		if (!Fx) { return; }
		Fx->Flash(At + FVector(0, 0, 150), RFEColor::Amber(), 90000.f, 0.4f);
		Fx->Mark(At, FVector::UpVector, 3.2f * Size, ERFEMark::Blast, 120.f);
		for (int32 i = 0; i < 22; ++i)
		{
			const FVector D = (FMath::VRand() + FVector(0, 0, 0.7f)).GetSafeNormal();
			Fx->Fire(At + D * Size * 0.4f, D * 380.f, Size * 0.6f, Size * 2.f, 0.6f, 4.f);
			Fx->Smoke(At + D * Size * 0.5f, D * 220.f, Size * 0.6f, Size * 3.6f, FMath::FRandRange(1.6f, 3.4f), FLinearColor(0.06f, 0.06f, 0.065f), 0.6f);
			Fx->Chip(At + D * Size * 0.5f, D * 780.f, FMath::FRandRange(8.f, 30.f), 2.4f, i % 2 ? RFEColor::Petrol() : RFEColor::Basalt());
		}
	}
}

// The outpost's gun

void ARFEMountedGun::BeginPlay()
{
	Super::BeginPlay();
	HalfSize = FVector(70, 60, 60);
	Post = RFEParts::Asset(this, RootComponent, TEXT("SM_MountPost"), FVector::ZeroVector);
	Swivel = Joint(this, RootComponent, FVector(0, 0, -4));
	Gun = RFEParts::Asset(this, Swivel, TEXT("SM_MountGun"), FVector::ZeroVector);
	const int32 Slot = Gun->GetMaterialIndex(TEXT("M_Heat"));
	if (Slot != INDEX_NONE) { Hot = Gun->CreateDynamicMaterialInstance(Slot); }
	SetThere(false);
}

void ARFEMountedGun::SetThere(bool bNow)
{
	bThere = bNow;
	Belt = URFETuning::Get().MountBelt;
	bDry = false;
	Heat = Kick = Cooldown = 0.f;
	Gun->SetVisibility(bNow);
	Post->SetVisibility(bNow);
	Swivel->SetRelativeRotation(FRotator(-2, 0, 0));
}

float ARFEMountedGun::GetBelt() const { return FMath::Clamp(Belt / URFETuning::Get().MountBelt, 0.f, 1.f); }
FVector ARFEMountedGun::Stand() const { return GetActorLocation() - FRotator(0, FMath::Clamp(Swivel->GetComponentRotation().Yaw, -50.f, 50.f), 0).RotateVector(FVector(96, 0, 0)) - FVector(0, 0, 132); }
bool ARFEMountedGun::CanUse(const ARFESoldier& Soldier) const { return bThere && !Soldier.GetMount(); }

FString ARFEMountedGun::Prompt(const ARFESoldier&) const { return FString::Printf(TEXT("%s   Take the machine gun"), *URFEProfile::Get().KeyName(ERFEAction::Interact)); }
void ARFEMountedGun::Use(ARFESoldier& Soldier) { Soldier.Mount(this); }
void ARFEMountedGun::LetGo() { Cooldown = 0.f; }

void ARFEMountedGun::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bThere) { return; }
	const URFETuning& T = URFETuning::Get();
	Since += DeltaSeconds;
	// Slow from an empty belt, quicker with every round that is back.
	if (Since > T.MountDelay && Belt < T.MountBelt)
	{
		const float A = GetBelt();
		Belt = FMath::Min(T.MountBelt, Belt + FMath::Lerp(T.MountSlow, T.MountFast, FMath::Pow(A, 1.3f)) * DeltaSeconds);
		if (bDry && Belt >= T.MountBelt * T.MountUnlock)
		{
			bDry = false;
			ARFEFx::Play(this, TEXT("S_BeltReady"), GetActorLocation(), 0.9f);
		}
	}
	Heat = FMath::Max(0.f, Heat - DeltaSeconds * 0.35f);
	Kick = FMath::FInterpTo(Kick, 0.f, DeltaSeconds, 18.f);
	Gun->SetRelativeLocation(FVector(-Kick, 0, 0));
	if (Hot) { Hot->SetScalarParameterValue(TEXT("Glow"), 0.03f + 7.f * Heat * Heat); }
}

void ARFEMountedGun::Work(ARFESoldier& Soldier, bool bTrigger, float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	const FRotator Look = Soldier.GetControlRotation().GetNormalized();
	Swivel->SetWorldRotation(FRotator(FMath::Clamp(Look.Pitch, -20.f, 55.f), FMath::Clamp(Look.Yaw, -85.f, 85.f), 0));
	Cooldown -= DeltaSeconds;
	if (!bTrigger || bDry)
	{
		Cooldown = FMath::Max(Cooldown, -DeltaSeconds);
		return;
	}
	Cooldown = FMath::Max(Cooldown, -3.f * T.MountInterval);
	while (Cooldown <= 0.f && Belt >= 1.f)
	{
		Fire(Soldier);
		Cooldown += T.MountInterval;
	}
	if (Belt < 1.f)
	{
		Belt = 0.f;
		bDry = true;
		Since = -T.MountPause;
		ARFEFx::Play(this, TEXT("S_BeltOut"), GetActorLocation(), 1.f);
	}
}

void ARFEMountedGun::Fire(ARFESoldier& Soldier)
{
	const URFETuning& T = URFETuning::Get();
	Belt -= 1.f;
	++Fired;
	Since = 0.f;
	Heat = FMath::Min(1.f, Heat + 0.014f);
	Kick = 7.f;
	const FVector Eye = Soldier.GetPawnViewLocation();
	const FVector Dir = FMath::VRandCone(Soldier.GetControlRotation().Vector(), FMath::DegreesToRadians(T.MountSpread * (0.6f + Heat)));
	const FVector Muzzle = Swivel->GetComponentTransform().TransformPosition(FVector(150, 0, 8));
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFEMount), false, this);
	Params.AddIgnoredActor(&Soldier);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye + Dir * 120.f, Eye + Dir * 30000.f, ECC_RFEWeapon, Params);
	const FVector End = bHit ? Hit.ImpactPoint : Eye + Dir * 30000.f;
	ARFEFx* Fx = ARFEFx::Get(this);
	if (bHit)
	{
		if (ARFETarget* Target = Cast<ARFETarget>(Hit.GetActor()))
		{
			const bool bHinge = Target->IsHinge(Hit.GetComponent());
			Target->bByPlayer = true;
			Target->Blow = Dir * 260.f;
			Target->ApplyHit(T.MountDamage, bHinge);
			Soldier.Kit->NoteHit(bHinge && !Target->WasArmoured(), Target->WasArmoured());
			if (Fx) { Fx->Impact(Hit.ImpactPoint, Hit.ImpactNormal, bHinge ? RFEColor::Bone() : RFEColor::Coral(), 5); }
		}
		else if (Fx) { Fx->Impact(Hit.ImpactPoint, Hit.ImpactNormal, RFEColor::Salt() * 0.5f, 4); Fx->Dust(Hit.ImpactPoint, FVector(0, 0, 160), 90.f); }
	}
	if (Fx)
	{
		Fx->Streak(Muzzle, End, 1.9f, 0.07f, RFEColor::Amber(), 12.f);
		Fx->Flash(Muzzle, RFEColor::Amber(), 11000.f, 0.05f);
		Fx->Fire(Muzzle + Dir * 12.f, Dir * 130.f, FMath::FRandRange(26.f, 40.f), 48.f, 0.05f, 10.f);
		Fx->Case(Swivel->GetComponentTransform().TransformPosition(FVector(10, 16, 4)), GetActorRightVector() * FMath::FRandRange(140.f, 230.f) + FVector(0, 0, 120), Stand().Z + 2.f);
		if (Fired % 3 == 0) { Fx->Smoke(Muzzle, Dir * 90.f + FVector(0, 0, 40), 9.f, 70.f, 0.8f, FLinearColor(0.5f, 0.5f, 0.52f), 0.16f); }
	}
	ARFEFx::Play2D(this, TEXT("S_MountShot"), 0.85f, FMath::FRandRange(0.95f, 1.05f));
	Soldier.AddRecoil(0.10f, FMath::FRandRange(-0.10f, 0.10f));
	Soldier.Jolt(0.10f);
}

// Missiles

ARFEMissile::ARFEMissile()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARFEMissile::Launch(ARFETurret& From, ARFEFoe& At, const FVector& Muzzle, const FVector& Way)
{
	ARFEMissile* M = From.GetWorld()->SpawnActor<ARFEMissile>(Muzzle, Way.Rotation());
	if (!M) { return; }
	M->Owner2 = &From;
	M->Mark = &At;
	M->Velocity = Way * 900.f;
	RFEParts::Asset(M, M->RootComponent, TEXT("SM_Missile"), FVector::ZeroVector);
}

void ARFEMissile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!Owner2 || Age > 6.f) { Destroy(); return; }
	const URFETuning& T = URFETuning::Get();
	const FVector At = GetActorLocation();
	const bool bLive = Mark && Mark->IsActive();
	const float Speed = FMath::Min(T.MissileSpeed, 900.f + Age * 5200.f);
	const FVector Want = bLive ? (Mark->Center() - At).GetSafeNormal() : Velocity.GetSafeNormal();
	Velocity = FMath::VInterpNormalRotationTo(Velocity.GetSafeNormal(), Want, DeltaSeconds, 260.f) * Speed;
	const FVector Next = At + Velocity * DeltaSeconds;
	SetActorLocationAndRotation(Next, Velocity.Rotation());
	if (ARFEFx* Fx = ARFEFx::Get(this); Fx && (Puff += DeltaSeconds) > 0.022f)
	{
		Puff = 0.f;
		Fx->Fire(At, -Velocity * 0.08f, 14.f, 22.f, 0.09f, 8.f);
		Fx->Smoke(At, FMath::VRand() * 22.f, 14.f, 110.f, 1.5f, FLinearColor(0.42f, 0.44f, 0.46f), 0.34f);
	}
	if (bLive && FMath::PointDistToSegment(Mark->Center(), At, Next) < 130.f) { Burst(); }
	else if (!bLive && Age > 1.8f) { Burst(); }
}

void ARFEMissile::Burst()
{
	const URFETuning& T = URFETuning::Get();
	const FVector At = GetActorLocation();
	// It bursts among flyers and touches nothing on the ground.
	if (ARFESiege* Siege = Owner2->GetSiege())
	{
		for (ARFEFoe* F : Siege->GetFoes())
		{
			if (!F->IsActive() || !F->Flies()) { continue; }
			const float Gap = FVector::Dist(F->Center(), At);
			if (Gap > 330.f) { continue; }
			F->Blow = (F->Center() - At).GetSafeNormal() * 700.f;
			F->bByPlayer = false;
			F->ApplyHit(T.MissileDamage * (F == Mark ? 1.f : 0.45f), false);
			if (!F->IsUp()) { ++Owner2->Downed; }
		}
	}
	ARFEFx::Play(this, TEXT("S_Blast"), At, 0.7f, FMath::FRandRange(1.25f, 1.45f));
	if (ARFEFx* Fx = ARFEFx::Get(this))
	{
		Fx->Flash(At, RFEColor::Amber(), 60000.f, 0.22f);
		for (int32 i = 0; i < 9; ++i) { const FVector D = FMath::VRand(); Fx->Fire(At + D * 20.f, D * 300.f, 40.f, 150.f, 0.32f, 6.f); Fx->Smoke(At + D * 30.f, D * 120.f, 40.f, 230.f, 1.6f, FLinearColor(0.1f, 0.1f, 0.11f), 0.5f); }
	}
	Destroy();
}

// Turrets

void ARFETurret::BeginPlay()
{
	Super::BeginPlay();
	Reach = 120.f;
	Pad = RFEParts::Asset(this, RootComponent, TEXT("SM_TurretPad"), FVector::ZeroVector);
	Base = RFEParts::Asset(this, RootComponent, TEXT("SM_TurretBase"), FVector::ZeroVector);
	Swivel = Joint(this, RootComponent, FVector(0, 0, 196));
	Tilt = Joint(this, Swivel, FVector(0, 0, 44));
	RFEParts::Asset(this, Swivel, TEXT("SM_TurretYoke"), FVector::ZeroVector);
	Pods = RFEParts::Asset(this, Tilt, TEXT("SM_TurretPods"), FVector::ZeroVector);
	Solid = RFEParts::Add(this, RootComponent, ERFEShape::Cylinder, FVector(0, 0, 100), FVector(150, 150, 200), FRotator::ZeroRotator, nullptr, true);
	Solid->SetVisibility(false);
	Remove();
}

void ARFETurret::Remove()
{
	bStanding = false;
	Health = Built = Wait = Load = 0.f;
	Shots = Downed = 0;
	Show();
}

float ARFETurret::MaxHealth() const { return URFETuning::Get().TurretStructure; }
float ARFETurret::BuildAlpha() const { return Built / URFETuning::Get().TurretBuild; }
float ARFETurret::WeldAlpha() const { return bStanding ? Health / MaxHealth() : BuildAlpha(); }
FVector ARFETurret::SparkPoint() const { return Skin(this, bStanding ? 72.f : 60.f, bStanding ? 120.f : 20.f + 130.f * BuildAlpha()); }
FString ARFETurret::WeldLabel() const { return bStanding ? FString::Printf(TEXT("TURRET %d"), FMath::FloorToInt32(Health)) : FString::Printf(TEXT("BUILD %d%%"), FMath::FloorToInt32(BuildAlpha() * 100.f)); }

void ARFETurret::Show()
{
	Pad->SetVisibility(!bStanding);
	const bool bPart = bStanding || Built > 0.f;
	Base->SetVisibility(bPart);
	Base->SetRelativeScale3D(FVector(1, 1, bStanding ? 1.f : FMath::Clamp(BuildAlpha() * 1.3f, 0.1f, 1.f)));
	Swivel->SetVisibility(bStanding, true);
	SetSolid(Solid, bStanding);
	HalfSize = bStanding ? FVector(90, 90, 150) : FVector(110, 110, 130);
}

FString ARFETurret::Refuse() const
{
	if (bStanding || !Siege->IsOutpostTime()) { return FString(); }
	if (Wait > 0.f) { return FString::Printf(TEXT("Wreck. Clear in %d"), FMath::CeilToInt32(Wait)); }
	for (const ARFEFoe* F : Siege->GetFoes()) { if (F->IsActive() && !F->Flies() && FVector::Dist2D(F->GetActorLocation(), GetActorLocation()) < 380.f) { return TEXT("Clear the enemies first"); } }
	return FString();
}

bool ARFETurret::IsFree() const { return !bStanding && Siege && Siege->IsOutpostTime() && Refuse().IsEmpty(); }
bool ARFETurret::CanWeld(const ARFESoldier&) const { return bStanding ? Health < MaxHealth() : IsFree(); }

void ARFETurret::WeldFor(float DeltaSeconds, bool, float Skill)
{
	const URFETuning& T = URFETuning::Get();
	if (bStanding) { Health = FMath::Min(MaxHealth(), Health + T.TurretRepair * DeltaSeconds * Skill); return; }
	Built += DeltaSeconds * Skill;
	Show();
	if (Built >= T.TurretBuild) { Raise(); }
}

void ARFETurret::Raise()
{
	bStanding = true;
	Built = 0.f;
	Health = MaxHealth();
	HitAge = 100.f;
	Load = 1.f;
	Show();
	if (ARFESoldier* Me = Siege->Player(); Me && FVector::Dist2D(Me->GetActorLocation(), GetActorLocation()) < 125.f)
	{
		Me->Eject(GetActorLocation() + FVector(-190, 0, 0));
	}
	ARFEFx::Play(this, TEXT("S_Rebuilt"), GetActorLocation(), 1.f, 1.25f);
	Siege->OnTurret(this, true);
}

void ARFETurret::OnBroken()
{
	bStanding = false;
	Built = 0.f;
	Wait = URFETuning::Get().TurretRest;
	Show();
	Wreck(this, 90.f);
	Siege->OnTurret(this, false);
}

ARFEFoe* ARFETurret::PickFlyer() const
{
	ARFEFoe* Best = nullptr;
	float Least = URFETuning::Get().TurretRange;
	const FVector Eye = GetActorLocation() + FVector(0, 0, 330);
	for (ARFEFoe* F : Siege->GetFoes())
	{
		if (!F->IsActive() || !F->Flies()) { continue; }
		const float Gap = FVector::Dist(F->Center(), Eye);
		FHitResult Hit;
		if (Gap < Least && !GetWorld()->LineTraceSingleByObjectType(Hit, Eye, F->Center(), FCollisionObjectQueryParams(ECC_WorldStatic))) { Least = Gap; Best = F; }
	}
	return Best;
}

void ARFETurret::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Wait = FMath::Max(0.f, Wait - DeltaSeconds);
	if (!bStanding || !Siege) { return; }
	const URFETuning& T = URFETuning::Get();
	Load = FMath::Max(0.f, Load - DeltaSeconds);
	Kick = FMath::FInterpTo(Kick, 0.f, DeltaSeconds, 7.f);
	ARFEFoe* Mark = PickFlyer();
	const FVector Eye = Tilt->GetComponentLocation();
	FRotator Want(18.f, 25.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 0.4f + Side), 0);
	if (Mark) { Want = (Mark->Center() - Eye).Rotation(); }
	Yaw = FMath::FixedTurn(Yaw, Want.Yaw, (Mark ? 190.f : 30.f) * DeltaSeconds);
	Pitch = FMath::FInterpTo(Pitch, FMath::Clamp(Want.Pitch, 4.f, 78.f), DeltaSeconds, 6.f);
	Swivel->SetRelativeRotation(FRotator(0, Yaw, 0));
	Tilt->SetRelativeRotation(FRotator(Pitch, 0, 0));
	Pods->SetRelativeLocation(FVector(-16.f * Kick, 0, 0));
	if (Mark && Load <= 0.f && FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, Want.Yaw)) < 14.f)
	{
		Load = T.TurretLoad;
		Kick = 1.f;
		++Shots;
		Tube = (Tube + 1) % 4;
		const FVector Muzzle = Tilt->GetComponentTransform().TransformPosition(FVector(80, Tube % 2 ? 52.f : -52.f, Tube < 2 ? 16.f : -16.f));
		const FVector Way = Tilt->GetForwardVector();
		ARFEMissile::Launch(*this, *Mark, Muzzle, Way);
		ARFEFx::Play(this, TEXT("S_Missile"), Muzzle, 1.f, FMath::FRandRange(0.92f, 1.08f));
		if (ARFEFx* Fx = ARFEFx::Get(this))
		{
			Fx->Flash(Muzzle, RFEColor::Amber(), 30000.f, 0.15f);
			for (int32 i = 0; i < 7; ++i) { Fx->Smoke(Muzzle - Way * 150.f, -Way * 260.f + FMath::VRand() * 80.f, 30.f, 220.f, 1.6f, FLinearColor(0.4f, 0.41f, 0.43f), 0.42f); }
		}
	}
}

// The dropship

void ARFEDropship::BeginPlay()
{
	Super::BeginPlay();
	Reach = 330.f;
	HalfSize = FVector(330, 260, 220);
	Hull = Joint(this, RootComponent, FVector::ZeroVector);
	Ship = RFEParts::Asset(this, Hull, TEXT("SM_DropShip"), FVector(0, 0, 190), FRotator::ZeroRotator, FVector(0.62f));
	// The mesh was made to be seen a kilometre away. This one is walked round, so it wears the coats of things close by.
	const TPair<const TCHAR*, const TCHAR*> Coats[] = { { TEXT("M_Hull"), TEXT("M_PetrolWall") }, { TEXT("M_Exhaust"), TEXT("M_Rust") } };
	for (const auto& C : Coats) { const int32 Slot = Ship->GetMaterialIndex(C.Key); if (Slot != INDEX_NONE) { Ship->SetMaterial(Slot, RFEParts::Skin(C.Value)); } }
	for (const float Y : { -190.f, 190.f }) { Lamps.Add(Glow(this, Hull, FVector(-120, Y, 160), RFEColor::Saffron(), 60.f, 1500.f)); }
	Lamps.Add(Glow(this, Hull, FVector(260, 0, 90), FLinearColor(0.8f, 0.9f, 1.f), 90.f, 1700.f));
	Solid = RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(0, 0, 130), FVector(520, 300, 260), FRotator::ZeroRotator, nullptr, true);
	Solid->SetVisibility(false);
	Remove();
}

void ARFEDropship::Remove()
{
	Stage = EStage::Away;
	Time = Health = Wash = 0.f;
	Hull->SetVisibility(false, true);
	for (UPointLightComponent* L : Lamps) { L->SetVisibility(false); }
	SetSolid(Solid, false);
	if (Engine) { Engine->Stop(); }
}

float ARFEDropship::MaxHealth() const { return URFETuning::Get().DropshipStructure; }
float ARFEDropship::GetAlpha() const { return Stage == EStage::Down ? FMath::Clamp(Time / URFETuning::Get().DropshipTime, 0.f, 1.f) : Stage == EStage::Going ? 1.f : 0.f; }
FVector ARFEDropship::SparkPoint() const { return Skin(this, 190.f, 130.f); }
FString ARFEDropship::WeldLabel() const { return FString::Printf(TEXT("DROPSHIP %d"), FMath::FloorToInt32(Health)); }
void ARFEDropship::WeldFor(float DeltaSeconds, bool, float Skill) { Health = FMath::Min(MaxHealth(), Health + URFETuning::Get().DropshipRepair * DeltaSeconds * Skill); }

void ARFEDropship::Call()
{
	Remove();
	Stage = EStage::Coming;
	Hull->SetVisibility(true, true);
	for (UPointLightComponent* L : Lamps) { L->SetVisibility(true); }
	if (USoundBase* S = ARFEFx::Sound(TEXT("S_Flyby"))) { Engine = UGameplayStatics::SpawnSoundAttached(S, Hull, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, 1.4f, 0.8f); }
	ARFEFx::Play2D(this, TEXT("S_Airship"), 1.f, 1.15f);
}

void ARFEDropship::OnBroken()
{
	Stage = EStage::Lost;
	Hull->SetVisibility(false, true);
	for (UPointLightComponent* L : Lamps) { L->SetVisibility(false); }
	SetSolid(Solid, false);
	if (Engine) { Engine->Stop(); }
	Wreck(this, 190.f);
	Siege->OnDropship(false);
}

void ARFEDropship::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Stage == EStage::Away || Stage == EStage::Lost) { return; }
	Time += DeltaSeconds;
	ARFEFx* Fx = ARFEFx::Get(this);
	const FVector Home = GetActorLocation();
	constexpr float In = 9.f, Out = 8.f;
	float High = 0.f;
	if (Stage == EStage::Coming)
	{
		const float A = FMath::Clamp(Time / In, 0.f, 1.f), S = 1.f - FMath::Square(1.f - A);
		// Over the barracks from the south, then straight down.
		const FVector At(FMath::Lerp(-14000.f, 0.f, S), FMath::Lerp(-2200.f, 0.f, S), FMath::Lerp(4200.f, 0.f, FMath::Pow(A, 0.8f)) + 420.f * FMath::Sin(A * PI));
		High = At.Z;
		Hull->SetRelativeLocationAndRotation(At, FRotator(12.f * (1.f - A) - 9.f * FMath::Sin(A * PI), 9.f * (1.f - S), -8.f * FMath::Sin(A * PI)));
		if (A >= 1.f)
		{
			Stage = EStage::Down;
			Time = 0.f;
			Health = MaxHealth();
			HitAge = 100.f;
			SetSolid(Solid, true);
			if (ARFESoldier* Me = Siege->Player(); Me && FVector::Dist2D(Me->GetActorLocation(), Home) < 320.f) { Me->Eject(Home + FVector(-460, 0, 0)); }
			ARFEFx::Play(this, TEXT("S_CannonLand"), Home, 1.f);
			Shake(this, Home, 1.2f, 4000.f);
			Siege->OnDropshipDown();
		}
	}
	else if (Stage == EStage::Down)
	{
		Hull->SetRelativeLocationAndRotation(FVector(0, 0, 3.f * FMath::Sin(Time * 9.f) * FMath::Exp(-Time)), FRotator::ZeroRotator);
		if (Time >= URFETuning::Get().DropshipTime)
		{
			Stage = EStage::Going;
			Time = 0.f;
			SetSolid(Solid, false);
			Siege->OnDropship(true);
		}
	}
	else
	{
		const float A = FMath::Clamp(Time / Out, 0.f, 1.f);
		const FVector At(-15000.f * A * A * A, 2600.f * A * A, 4600.f * A * A);
		High = At.Z;
		Hull->SetRelativeLocationAndRotation(At, FRotator(-10.f * FMath::Sin(A * PI), 0, 9.f * A));
		if (A >= 1.f) { Remove(); return; }
	}
	// Its wash beats the water off the ground.
	Wash -= DeltaSeconds;
	if (Fx && Wash <= 0.f && High < 1400.f && Stage != EStage::Down)
	{
		Wash = 0.05f;
		const FVector D = FMath::VRand().GetSafeNormal2D(), Below = Home + Hull->GetRelativeLocation() * FVector(1, 1, 0);
		Fx->Smoke(FVector(Below.X, Below.Y, 20) + D * 240.f, D * 780.f + FVector(0, 0, 70), 90.f, 460.f, 1.5f, FLinearColor(0.3f, 0.32f, 0.31f), 0.35f);
	}
}

// The mast

void ARFEMast::BeginPlay()
{
	Super::BeginPlay();
	Reach = 110.f;
	HalfSize = FVector(80, 80, 200);
	Look = RFEParts::Asset(this, RootComponent, TEXT("SM_Mast"), FVector::ZeroVector);
	Lamp = Glow(this, RootComponent, FVector(0, 0, 560), RFEColor::Coral(), 120.f, 2600.f);
	Remove();
}

void ARFEMast::Remove()
{
	bOn = bHeld = false;
	Left = Health = 0.f;
	Look->SetVisibility(false);
	Lamp->SetVisibility(false);
}

void ARFEMast::Begin(float Seconds)
{
	bOn = true;
	bHeld = false;
	Left = Seconds;
	Health = MaxHealth();
	HitAge = 100.f;
	Look->SetVisibility(true);
	Lamp->SetVisibility(true);
}

FVector ARFEMast::SparkPoint() const { return Skin(this, 34.f, 130.f); }
FString ARFEMast::WeldLabel() const { return FString::Printf(TEXT("MAST %d"), FMath::FloorToInt32(Health)); }
void ARFEMast::WeldFor(float DeltaSeconds, bool, float Skill) { Health = FMath::Min(MaxHealth(), Health + URFETuning::Get().MastRepair * DeltaSeconds * Skill); }

void ARFEMast::OnBroken()
{
	bOn = false;
	Lamp->SetVisibility(false);
	Look->SetVisibility(false);
	Wreck(this, 70.f);
	Siege->OnMast(false);
}

void ARFEMast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bOn) { return; }
	Sway += DeltaSeconds;
	Look->SetRelativeRotation(FRotator(1.6f * FMath::Sin(Sway * 2.3f), 0, 1.9f * FMath::Sin(Sway * 1.7f)));
	Lamp->SetIntensity(FMath::Fmod(Sway, 1.2f) < 0.35f ? 160.f : 6.f);
	Left -= DeltaSeconds;
	// The wind never lets go of it.
	const float Age2 = HitAge;
	Hit(URFETuning::Get().MastWind * DeltaSeconds, GetActorLocation() + FVector(0, 0, 420));
	HitAge = FMath::Min(HitAge + 0.f, Age2);
	if (bOn && Left <= 0.f) { bOn = false; bHeld = true; Lamp->SetVisibility(false); Siege->OnMast(true); }
}
