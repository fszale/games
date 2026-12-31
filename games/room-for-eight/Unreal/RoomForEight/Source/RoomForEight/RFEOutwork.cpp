#include "RFEOutwork.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFEGrenade.h"
#include "RFESiege.h"
#include "RFESoldier.h"
#include "RFESwarm.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "RFEVoices.h"
#include "RFEWorks.h"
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
	void SetSolid(UStaticMeshComponent* C, bool bOn) { C->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); }
	/** Shakes the player's view, less with distance. */
	void Shake(const AActor* A, const FVector& At, float Strength, float Far)
	{
		if (ARFESoldier* Me = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(A, 0))) { Me->Jolt(Strength * FMath::Clamp(1.f - FVector::Dist(Me->GetActorLocation(), At) / Far, 0.f, 1.f)); }
	}
}

// Shared

int32 ARFEOutwork::Most() const { return URFETuning::Get().MaxRaiders; }
int32 ARFEOutpost::Most() const { return URFETuning::Get().OutpostRaiders; }
float ARFEOutpost::Patience() const { return URFETuning::Get().RaidPatience; }

void ARFEOutwork::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	HitAge += DeltaSeconds;
	Puff -= DeltaSeconds;
	if (IsTarget() && Health < MaxHealth() * 0.5f && Puff <= 0.f)
	{
		Puff = FMath::Lerp(0.05f, 0.22f, Health / (MaxHealth() * 0.5f));
		if (ARFEFx* Fx = ARFEFx::Get(this)) { Fx->Smoke(GetActorLocation() + FVector(FMath::FRandRange(-80.f, 80.f), FMath::FRandRange(-80.f, 80.f), 190), FVector(30, 20, 150), 26.f, 190.f, 1.9f, FLinearColor(0.07f, 0.07f, 0.075f), 0.4f); }
	}
}

void ARFEOutwork::Hit(float Amount, const FVector& At)
{
	if (!IsTarget()) { return; }
	HitAge = 0.f;
	Health = FMath::Max(0.f, Health - Amount);
	if (ARFEFx* Fx = ARFEFx::Get(this)) { for (int32 i = 0; i < 4; ++i) { Fx->Spark(At, FMath::VRand() * 300.f + FVector(0, 0, 130), 1.2f, 0.4f, RFEColor::Amber(), 8.f); } }
	if (Health <= 0.f) { OnBroken(); }
}

// The cannon

void ARFECannon::BeginPlay()
{
	Super::BeginPlay();
	Reach = 220.f;
	HalfSize = FVector(200, 200, 210);
	Ship = RFEParts::Asset(this, RootComponent, TEXT("SM_DropShip"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.75f));
	Ship->SetUsingAbsoluteLocation(true);
	Ship->SetUsingAbsoluteRotation(true);
	Body = Joint(this, RootComponent, FVector::ZeroVector);
	Body->SetRelativeScale3D(FVector(1.35f));
	RFEParts::Asset(this, Body, TEXT("SM_CannonBase"), FVector::ZeroVector);
	for (int32 i = 0; i < 4; ++i)
	{
		USceneComponent* L = Joint(this, Body, FRotator(0, 45 + i * 90, 0).Vector() * 62.f + FVector(0, 0, 78));
		L->SetRelativeRotation(FRotator(80, 45 + i * 90, 0));
		RFEParts::Asset(this, L, TEXT("SM_CannonLeg"), FVector::ZeroVector);
		Legs.Add(L);
	}
	Turn = Joint(this, Body, FVector(0, 0, 118));
	RFEParts::Asset(this, Turn, TEXT("SM_CannonTurret"), FVector::ZeroVector);
	Lift = Joint(this, Turn, FVector(0, 0, 74));
	Barrel = RFEParts::Asset(this, Lift, TEXT("SM_CannonBarrel"), FVector::ZeroVector);
	Lamp = RFEParts::Material(this, RFEColor::Mint(), 6.f, 0.3f);
	RFEParts::Add(this, Turn, ERFEShape::Sphere, FVector(-96, 52, 142), FVector(15), FRotator::ZeroRotator, Lamp);
	Solid = RFEParts::Add(this, RootComponent, ERFEShape::Cylinder, FVector(0, 0, 125), FVector(230, 230, 250), FRotator::ZeroRotator, nullptr, true);
	Solid->SetVisibility(false);
	Remove();
}

void ARFECannon::Remove()
{
	Stage = EStage::Away;
	Health = Time = Load = Kick = 0.f;
	ShellIn = -1.f;
	Shots = Reached = LastReached = LastCrowd = 0;
	bLoaded = false;
	Ship->SetVisibility(false);
	Body->SetVisibility(false, true);
	SetSolid(Solid, false);
}

void ARFECannon::Call(const FVector& Spot)
{
	Remove();
	SetActorLocation(Spot);
	Stage = EStage::Coming;
	Ship->SetVisibility(true);
	Yaw = 0.f;
	Pose(0.f);
	ARFEFx::Play2D(this, TEXT("S_Airship"), 1.f);
	ARFEVoices::Cue(this, TEXT("CannonCall"));
	Say(this, TEXT("Airship inbound with a siege cannon. Look up, and keep the drop spot clear"), RFEColor::Saffron());
}

/** 0 folded for the drop, 1 planted. */
void ARFECannon::Pose(float Open)
{
	auto Part = [Open](float A, float B) { const float X = FMath::Clamp((Open - A) / (B - A), 0.f, 1.f); return X * X * (3.f - 2.f * X); };
	// Legs swing out and slam down, then the turret rises, then the barrel runs out.
	for (int32 i = 0; i < Legs.Num(); ++i) { Legs[i]->SetRelativeRotation(FRotator(FMath::Lerp(80.f, -24.f, Part(0.02f + i * 0.06f, 0.34f + i * 0.06f)), 45 + i * 90, 0)); }
	Turn->SetRelativeLocationAndRotation(FVector(0, 0, FMath::Lerp(64.f, 118.f, Part(0.45f, 0.7f))), FRotator(0, Yaw, 0));
	const float Out = Part(0.62f, 0.95f);
	Lift->SetRelativeRotation(FRotator(FMath::Lerp(82.f, Pitch, Out), 0, 0));
	Barrel->SetRelativeLocation(FVector(FMath::Lerp(-150.f, 0.f, Out) - 78.f * Kick, 0, 0));
}

float ARFECannon::GetLoad() const { return FMath::Clamp(Load / URFETuning::Get().CannonRest, 0.f, 1.f); }

void ARFECannon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Stage == EStage::Away) { return; }
	const URFETuning& T = URFETuning::Get();
	const FVector At = GetActorLocation();
	ARFEFx* Fx = ARFEFx::Get(this);
	Time += DeltaSeconds;
	constexpr float Over = 6.f, Drop = 1.7f, Unfold = 4.2f, Leave = 13.f;
	if (Ship->IsVisible())
	{
		// Low over the barracks, slowing above the spot, then away and up.
		const float A = Time - Over;
		const float X = A < 0.f ? -1500.f * FMath::Pow(-A, 1.45f) : 900.f * FMath::Pow(A, 1.7f);
		const float Z = 2300.f + 9.f * FMath::Square(FMath::Max(0.f, A)) * 6.f + 40.f * FMath::Abs(FMath::Min(0.f, A));
		Ship->SetWorldLocationAndRotation(FVector(At.X + X, At.Y, Z), FRotator(A < 0.f ? 5.f : FMath::Min(9.f, A * 4.f), 0, FMath::Sin(Time * 0.9f) * 1.6f));
		if (Fx && FMath::Abs(A) < 2.5f && FMath::FRand() < DeltaSeconds * 26.f) { const FVector D = FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector(); Fx->Dust(At + D * 180.f + FVector(X * 0.6f, 0, 0), D * 620.f + FVector(0, 0, 60), 330.f); }
		if (Time > Leave) { Ship->SetVisibility(false); }
	}
	if (Stage == EStage::Coming)
	{
		if (Time < Over) { return; }
		Stage = EStage::Falling;
		Body->SetVisibility(true, true);
	}
	if (Stage == EStage::Falling)
	{
		const float A = FMath::Clamp((Time - Over) / Drop, 0.f, 1.f);
		Body->SetRelativeLocation(FVector(0, 0, 2100.f * (1.f - A * A * (1.6f - 0.6f * A))));
		if (Fx && FMath::FRand() < DeltaSeconds * 60.f) { Fx->Fire(At + Body->GetRelativeLocation() + FVector(0, 0, -20), FVector(FMath::FRandRange(-80.f, 80.f), FMath::FRandRange(-80.f, 80.f), -700), 24.f, 90.f, 0.3f, 2.5f); }
		if (A >= 1.f)
		{
			Stage = EStage::Unfolding;
			Folding = 0.f;
			Health = MaxHealth();
			SetSolid(Solid, true);
			ARFEFx::Play(this, TEXT("S_Blast"), At, 1.f, 0.6f);
			ARFEFx::Play(this, TEXT("S_CannonUnfold"), At, 1.f);
			Shake(this, At, 1.f, 3500.f);
			if (Fx) { for (int32 i = 0; i < 26; ++i) { const FVector D = FRotator(0, i * 14.f, 0).Vector(); Fx->Smoke(At + D * 60.f, D * FMath::FRandRange(260.f, 640.f) + FVector(0, 0, 60), 60.f, 360.f, FMath::FRandRange(1.4f, 2.6f), RFEColor::Salt() * 0.8f, 0.5f); Fx->Chip(At, D * 640.f + FVector(0, 0, 320), FMath::FRandRange(5.f, 15.f), 1.6f, RFEColor::Salt() * 0.7f); } }
			// Whatever stood under it is no more.
			ARFEGrenade::Burst(this, At + FVector(0, 0, 40), 260.f, 400.f, false);
			// Nobody is left inside the gun.
			if (ARFESoldier* Me = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0)); Me && FVector::Dist2D(Me->GetActorLocation(), At) < 150.f) { Me->Eject(At + ((Me->GetActorLocation() - At) * FVector(1, 1, 0)).GetSafeNormal() * 230.f); }
		}
		return;
	}
	if (Stage == EStage::Unfolding)
	{
		Folding += DeltaSeconds;
		Pose(Folding / Unfold);
		if (Folding >= Unfold) { Stage = EStage::Ready; Load = T.CannonRest * 0.6f; ARFEVoices::Cue(this, TEXT("CannonUp")); Say(this, TEXT("Siege cannon is up. Keep it repaired and it keeps firing"), RFEColor::Mint()); }
		return;
	}

	Kick = FMath::FInterpTo(Kick, 0.f, DeltaSeconds, 2.6f);
	const bool bUp = Health > 0.f;
	Lamp->SetVectorParameterValue(TEXT("Color"), !bUp ? RFEColor::Coral() : Health < 50.f ? RFEColor::Saffron() : RFEColor::Mint());
	Lamp->SetScalarParameterValue(TEXT("Glow"), bUp ? 3.f + 7.f * GetLoad() : 6.f + 5.f * FMath::Sin(Time * 7.f));
	if (ShellIn >= 0.f) { ShellIn -= DeltaSeconds; if (ShellIn < 0.f) { Land(); } }
	if (bUp)
	{
		// A worn gun loads slowly.
		Load = FMath::Min(T.CannonRest, Load + DeltaSeconds * (Health < 40.f ? 0.6f : 1.f));
		if (!bLoaded && Load > T.CannonRest - 1.1f) { bLoaded = true; ARFEFx::Play(this, TEXT("S_CannonLoad"), At, 1.f); }
		int32 Crowd = 0;
		FVector Spot;
		if (Load > T.CannonRest - 2.f && PickCrowd(Spot, Crowd)) { AimAt = Spot; LastCrowd = Crowd; }
		else if (Load > T.CannonRest - 2.f) { AimAt = FVector::ZeroVector; }
		if (!AimAt.IsZero())
		{
			const FVector To = AimAt - (At + FVector(0, 0, 260));
			Yaw = FMath::RInterpConstantTo(FRotator(0, Yaw, 0), FRotator(0, To.Rotation().Yaw, 0), DeltaSeconds, 60.f).Yaw;
			Pitch = FMath::FInterpTo(Pitch, FMath::GetMappedRangeValueClamped(FVector2D(900, 6000), FVector2D(1.f, 14.f), static_cast<float>(To.Size2D())), DeltaSeconds, 3.f);
			if (Load >= T.CannonRest && FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(To.Rotation().Yaw))) < 3.f && ShellIn < 0.f) { Fire(); }
		}
	}
	else { Pitch = FMath::FInterpTo(Pitch, -9.f, DeltaSeconds, 1.5f); }
	Pose(1.f);
}

/** The ground enemy with the most others close by, far enough off to be safe for our own. */
bool ARFECannon::PickCrowd(FVector& Out, int32& Crowd) const
{
	const URFETuning& T = URFETuning::Get();
	Crowd = 0;
	float Best = 0.f;
	for (const ARFEFoe* F : Siege->GetFoes())
	{
		if (!F->IsActive() || F->Flies()) { continue; }
		const FVector At = F->GetActorLocation();
		const float Gap = FVector::Dist2D(At, GetActorLocation());
		if (Gap < 900.f || Gap > 11000.f) { continue; }
		float Worth = 0.f;
		int32 N = 0;
		for (const ARFEFoe* O : Siege->GetFoes()) { if (O->IsActive() && !O->Flies() && FVector::Dist2D(O->GetActorLocation(), At) < T.CannonRadius * 0.8f) { Worth += O->Radius > 90.f ? 3.f : 1.f; ++N; } }
		if (Worth > Best) { Best = Worth; Out = At + F->GetVelocity() * 0.4f; Crowd = N; }
	}
	return Best >= 1.f;
}

void ARFECannon::Fire()
{
	const URFETuning& T = URFETuning::Get();
	++Shots;
	Load = 0.f;
	bLoaded = false;
	Kick = 1.f;
	ShellAt = AimAt;
	const FVector Tip = Barrel->GetComponentTransform().TransformPosition(FVector(415, 0, 0));
	const FVector Dir = Barrel->GetForwardVector();
	ShellIn = FMath::Clamp(FVector::Dist(Tip, ShellAt) / 9000.f, 0.08f, 0.9f);
	// Heard everywhere, felt nearby.
	ARFEFx::Play2D(this, TEXT("S_Cannon"), FMath::GetMappedRangeValueClamped(FVector2D(300, 6000), FVector2D(1.f, 0.6f), static_cast<float>(FVector::Dist(GetActorLocation(), UGameplayStatics::GetPlayerCameraManager(this, 0) ? UGameplayStatics::GetPlayerCameraManager(this, 0)->GetCameraLocation() : FVector::ZeroVector))), FMath::FRandRange(0.96f, 1.03f));
	Shake(this, GetActorLocation(), 1.5f, 5500.f);
	if (ARFEFx* Fx = ARFEFx::Get(this))
	{
		Fx->Flash(Tip + Dir * 60.f, RFEColor::Amber(), 260000.f, 0.22f);
		Fx->Streak(Tip, ShellAt, 6.f, 0.12f, RFEColor::Amber(), 10.f);
		for (int32 i = 0; i < 22; ++i)
		{
			const FVector D = FMath::VRandCone(Dir, 0.28f);
			Fx->Fire(Tip + Dir * 20.f, D * FMath::FRandRange(500.f, 2300.f), 60.f, 230.f, FMath::FRandRange(0.12f, 0.32f), 4.f);
			Fx->Smoke(Tip + D * 60.f, D * FMath::FRandRange(180.f, 900.f) + FVector(0, 0, 60), 60.f, 420.f, FMath::FRandRange(1.4f, 3.2f), FLinearColor(0.36f, 0.35f, 0.34f), 0.42f);
			const FVector Out = FRotator(0, i * 16.4f, 0).Vector();
			Fx->Dust(GetActorLocation() + Out * 160.f, Out * 720.f + FVector(0, 0, 50), 360.f);
		}
	}
	// Each shot costs it a little, so it needs somebody.
	Health = FMath::Max(0.f, Health - T.CannonWear);
	if (Health <= 0.f) { OnBroken(); }
}

void ARFECannon::Land()
{
	const URFETuning& T = URFETuning::Get();
	int32 Up = 0;
	for (const ARFEFoe* F : Siege->GetFoes()) { Up += F->IsActive(); }
	// A big hole in the wave, never the whole wave.
	const int32 Most = FMath::Clamp(FMath::CeilToInt32(Up * T.CannonShare), 3, T.CannonMost);
	LastReached = ARFEGrenade::Burst(this, ShellAt + FVector(0, 0, 60), T.CannonRadius, T.CannonDamage, false, Most);
	Reached += LastReached;
	if (LastReached >= 4) { ARFEVoices::Cue(this, TEXT("CannonHit")); }
	ARFEFx::Play2D(this, TEXT("S_CannonHit"), 0.75f, FMath::FRandRange(0.94f, 1.05f));
	Shake(this, ShellAt, 1.2f, 3000.f);
	if (ARFEFx* Fx = ARFEFx::Get(this))
	{
		Fx->Flash(ShellAt + FVector(0, 0, 160), RFEColor::Amber(), 420000.f, 0.4f);
		Fx->Mark(ShellAt, FVector::UpVector, 520.f, ERFEMark::Blast, 140.f);
		for (int32 i = 0; i < 34; ++i)
		{
			const FVector D = (FVector::UpVector * 0.8f + FMath::VRand()).GetSafeNormal();
			Fx->Fire(ShellAt + D * 60.f, D * FMath::FRandRange(400.f, 1500.f), 130.f, 520.f, FMath::FRandRange(0.35f, 0.8f), 3.2f);
			if (i < 22) { Fx->Smoke(ShellAt + D * 90.f, D * FMath::FRandRange(200.f, 620.f) + FVector(0, 0, 330), 150.f, 820.f, FMath::FRandRange(2.f, 4.4f), i % 2 ? FLinearColor(0.14f, 0.13f, 0.13f) : RFEColor::Salt() * 0.55f, 0.55f); }
			Fx->Chip(ShellAt, D * FMath::FRandRange(700.f, 1500.f) + FVector(0, 0, 500), FMath::FRandRange(8.f, 34.f), 2.6f, RFEColor::Salt() * 0.55f);
			Fx->Spark(ShellAt, D * FMath::FRandRange(900.f, 2600.f), 2.6f, 0.9f, RFEColor::Amber(), 12.f, 700.f);
		}
	}
}

void ARFECannon::OnBroken()
{
	ARFEFx::Play(this, TEXT("S_Collapse"), GetActorLocation(), 0.8f, 1.2f);
	ARFEVoices::Cue(this, TEXT("CannonOut"));
	Say(this, TEXT("The siege cannon is out. A Patcher can bring it back"), RFEColor::Coral());
}

bool ARFECannon::CanWeld(const ARFESoldier&) const { return Stage == EStage::Ready && Health < MaxHealth(); }
void ARFECannon::WeldFor(float DeltaSeconds, bool, float Skill) { Health = FMath::Min(MaxHealth(), Health + URFETuning::Get().CannonRepair * DeltaSeconds * Skill); }

FVector ARFECannon::SparkPoint() const
{
	// Wherever on its body the builder is looking.
	const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Way = P ? ((P->GetActorLocation() - GetActorLocation()) * FVector(1, 1, 0)).GetSafeNormal() : FVector::ForwardVector;
	return GetActorLocation() + Way * 128.f + FVector(0, 0, 135);
}

FString ARFECannon::WeldLabel() const { return FString::Printf(TEXT("CANNON %d"), FMath::FloorToInt32(Health)); }

// The outpost

void ARFEOutpost::BeginPlay()
{
	Super::BeginPlay();
	Reach = 245.f;
	Pad = RFEParts::Asset(this, RootComponent, TEXT("SM_OutpostPad"), FVector::ZeroVector);
	Shell = RFEParts::Asset(this, RootComponent, TEXT("SM_Outpost"), FVector::ZeroVector);
	Ghost = RFEParts::Asset(this, RootComponent, TEXT("SM_OutpostFrame"), FVector::ZeroVector);
	// Front, sides and roof. The back is open.
	for (const float Y : { -120.f, 120.f })
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent);
		L->SetRelativeLocation(FVector(-20, Y, 172));
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(8.f);
		L->SetAttenuationRadius(520.f);
		L->SetLightColor(RFEColor::Amber());
		L->SetCastShadows(false);
		L->RegisterComponent();
		Lamps.Add(L);
	}
	const FVector Boxes[][2] = { { { 195, 0, 66 }, { 40, 460, 132 } }, { { 30, -222, 66 }, { 300, 36, 132 } }, { { 30, 222, 66 }, { 300, 36, 132 } }, { { 10, 0, 243 }, { 440, 500, 18 } } };
	for (const auto& B : Boxes) { Solids.Add(RFEParts::Add(this, RootComponent, ERFEShape::Cube, B[0], B[1], FRotator::ZeroRotator, nullptr, true)); Solids.Last()->SetVisibility(false); }
	Gun = GetWorld()->SpawnActor<ARFEMountedGun>(GetActorLocation() + FVector(150, 0, 148), FRotator::ZeroRotator);
	Remove();
}

void ARFEOutpost::Remove()
{
	bStanding = false;
	Health = Built = Wait = 0.f;
	Show();
}

float ARFEOutpost::MaxHealth() const { return URFETuning::Get().OutpostStructure; }
float ARFEOutpost::BuildAlpha() const { return Built / URFETuning::Get().OutpostBuild; }
float ARFEOutpost::WeldAlpha() const { return bStanding ? Health / MaxHealth() : BuildAlpha(); }

void ARFEOutpost::Show()
{
	Shell->SetVisibility(bStanding);
	if (Gun && Gun->IsThere() != bStanding) { Gun->SetThere(bStanding); }
	for (UPointLightComponent* L : Lamps) { L->SetVisibility(bStanding); }
	Pad->SetVisibility(!bStanding);
	Ghost->SetVisibility(!bStanding && Built > 0.f);
	Ghost->SetRelativeScale3D(FVector(1, 1, FMath::Clamp(0.12f + BuildAlpha(), 0.12f, 1.f)));
	for (UStaticMeshComponent* S : Solids) { SetSolid(S, bStanding); }
	HalfSize = bStanding ? FVector(230, 250, 140) : FVector(200, 220, 150);
}

bool ARFEOutpost::Holds(const FVector& Feet) const
{
	const FVector D = Feet - GetActorLocation();
	return bStanding && D.X > -215.f && D.X < 178.f && FMath::Abs(D.Y) < 206.f && D.Z > -20.f && D.Z < 140.f;
}

FVector ARFEOutpost::PostAt(int32 Index) const
{
	static const FVector At[] = { { 128, -120, 0 }, { 128, 120, 0 }, { 20, -160, 0 }, { 20, 160, 0 } };
	return GetActorLocation() + At[FMath::Clamp(Index, 0, 3)];
}

FString ARFEOutpost::Refuse() const
{
	if (bStanding || !Siege->IsOutpostTime() || Siege->OutpostsUp() >= URFETuning::Get().OutpostsAtOnce) { return FString(); }
	if (Wait > 0.f) { return FString::Printf(TEXT("Rubble. Clear in %d"), FMath::CeilToInt32(Wait)); }
	for (const ARFEFoe* F : Siege->GetFoes()) { if (F->IsActive() && !F->Flies() && FVector::Dist2D(F->GetActorLocation(), GetActorLocation()) < 600.f) { return TEXT("Clear the enemies first"); } }
	return FString();
}

bool ARFEOutpost::IsFree() const { return !bStanding && Siege && Siege->IsOutpostTime() && Siege->OutpostsUp() < URFETuning::Get().OutpostsAtOnce && Refuse().IsEmpty(); }

bool ARFEOutpost::CanWeld(const ARFESoldier&) const { return bStanding ? Health < MaxHealth() : IsFree(); }

void ARFEOutpost::WeldFor(float DeltaSeconds, bool, float Skill)
{
	const URFETuning& T = URFETuning::Get();
	if (bStanding) { Health = FMath::Min(MaxHealth(), Health + T.OutpostRepair * DeltaSeconds * Skill); return; }
	Built += DeltaSeconds * Skill;
	Show();
	if (Built >= T.OutpostBuild) { Raise(); }
}

void ARFEOutpost::Raise()
{
	bStanding = true;
	Built = 0.f;
	Health = MaxHealth();
	HitAge = 100.f;
	Show();
	// Whoever built it stands clear of the new walls.
	if (ARFESoldier* Me = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const FVector D = Me->Feet() - GetActorLocation();
		if (D.X > -215.f && D.X < 260.f && FMath::Abs(D.Y) < 290.f) { Me->Eject(PostAt(3) + FVector(-60, -60, 0)); }
	}
	ARFEFx::Play(this, TEXT("S_Rebuilt"), GetActorLocation(), 1.f, 1.1f);
	if (ARFEFx* Fx = ARFEFx::Get(this)) { for (int32 i = 0; i < 18; ++i) { const FVector D = FRotator(0, i * 20.f, 0).Vector(); Fx->Dust(GetActorLocation() + D * 240.f, D * 300.f + FVector(0, 0, 60), 260.f); } }
	Siege->OnOutpost(this, true);
}

void ARFEOutpost::OnBroken()
{
	bStanding = false;
	Built = 0.f;
	Wait = URFETuning::Get().OutpostRest;
	Show();
	const FVector At = GetActorLocation();
	ARFEFx::Play(this, TEXT("S_Collapse"), At, 1.f, 1.1f);
	Shake(this, At, 1.f, 2500.f);
	if (ARFEFx* Fx = ARFEFx::Get(this))
	{
		for (int32 i = 0; i < 26; ++i)
		{
			const FVector D = (FMath::VRand() + FVector(0, 0, 0.6f)).GetSafeNormal();
			Fx->Smoke(At + D * 110.f, D * 240.f, 90.f, 460.f, FMath::FRandRange(1.5f, 3.f), RFEColor::Salt() * 0.55f, 0.55f);
			Fx->Chip(At + D * 100.f + FVector(0, 0, 80), D * 620.f, FMath::FRandRange(10.f, 34.f), 2.4f, i % 2 ? RFEColor::Petrol() : RFEColor::Salt() * 0.6f);
		}
	}
	Siege->OnOutpost(this, false);
}

void ARFEOutpost::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Wait > 0.f) { Wait = FMath::Max(0.f, Wait - DeltaSeconds); }
}

FVector ARFEOutpost::SparkPoint() const
{
	const APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!P) { return GetActorLocation(); }
	const FVector D = P->GetActorLocation() - GetActorLocation();
	if (!bStanding) { return GetActorLocation() + FVector(FMath::Clamp(D.X * 0.6, -170.0, 170.0), FMath::Clamp(D.Y * 0.6, -190.0, 190.0), 14.f + 110.f * BuildAlpha()); }
	return Holds(P->GetActorLocation() - FVector(0, 0, 90)) ? GetActorLocation() + FVector(172, FMath::Clamp(D.Y, -180.0, 180.0), 90) : GetActorLocation() + FVector(FMath::Clamp(D.X, -120.0, 218.0), FMath::Clamp(D.Y, -244.0, 244.0), 90);
}

FString ARFEOutpost::WeldLabel() const { return bStanding ? FString::Printf(TEXT("OUTPOST %d"), FMath::FloorToInt32(Health)) : FString::Printf(TEXT("BUILD %d%%"), FMath::FloorToInt32(BuildAlpha() * 100.f)); }
