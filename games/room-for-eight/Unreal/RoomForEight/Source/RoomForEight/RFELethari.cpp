#include "RFELethari.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFELane.h"
#include "RFESiege.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFETuning.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

// Shared shell

void ARFEMachine::OnArrived()
{
	Super::OnArrived();
	Plate = PlateMax();
	SinceHurt = 100.f;
	Open = 0.f;
	bStripped = false;
	bLanded = false;
	for (UStaticMeshComponent* V : Vanes) { V->SetVisibility(true); }
	if (!Flies()) { ARFEFx::Play(this, TEXT("S_Drop"), StartAt, 1.f); }
}

float ARFEMachine::Absorb(float Damage, bool bHinge)
{
	SinceHurt = 0.f;
	// The pilot is soft, but only when the shell stands open.
	if (bHinge && IsOpen()) { return Damage; }
	if (Plate <= 0.f) { return Damage * 0.6f; }
	Plate = FMath::Max(0.f, Plate - Damage);
	if (Plate <= 0.f)
	{
		bStripped = true;
		ARFEFx::Play(this, TEXT("S_Shell"), Center(), 1.f, 0.7f);
		for (UStaticMeshComponent* V : Vanes) { V->SetVisibility(false); }
		if (ARFEFx* Fx = ARFEFx::Get(this))
		{
			for (int32 i = 0; i < 12; ++i) { Fx->Chip(Center(), FMath::VRand() * 420.f + FVector(0, 0, 240), FMath::FRandRange(8.f, 20.f), 1.4f, RFEColor::Violet() * 0.4f); }
			for (int32 i = 0; i < 10; ++i) { Fx->Spark(Center(), FMath::VRand() * 500.f, 1.8f, 0.6f, RFEColor::Jade(), 6.f); }
		}
	}
	return 0.f;
}

void ARFEMachine::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsUp()) { return; }
	SinceHurt += DeltaSeconds;
	if (SinceHurt > URFETuning::Get().PlateMendTime && Plate < PlateMax())
	{
		Plate = FMath::Min(PlateMax(), Plate + PlateMax() * 0.25f * DeltaSeconds);
		if (bStripped)
		{
			bStripped = false;
			for (UStaticMeshComponent* V : Vanes) { V->SetVisibility(true); }
			ARFEFx::Play(this, TEXT("S_Shell"), Center(), 0.9f, 1.2f);
		}
	}
	if (!Flies() && !bLanded && Phase == EPhase::Active)
	{
		bLanded = true;
		if (ARFEFx* Fx = ARFEFx::Get(this))
		{
			const FVector At = GetActorLocation();
			Fx->Flash(At + FVector(0, 0, 120), RFEColor::Jade(), 70000.f, 0.4f);
			for (int32 i = 0; i < 16; ++i)
			{
				const FVector D = FRotator(0, i * 22.5f, 0).Vector();
				Fx->Smoke(At + D * 90.f, D * 460.f + FVector(0, 0, 90), 80.f, 420.f, 2.1f, RFEColor::Salt(), 0.5f);
				Fx->Chip(At, D * 480.f + FVector(0, 0, 380), FMath::FRandRange(6.f, 18.f), 1.4f, RFEColor::Salt() * 0.7f);
			}
		}
		// A close landing hurts whoever stands under it.
		if (Siege) { Siege->Blast(GetActorLocation() + FVector(0, 0, 40), 260.f, 30.f, GetActorLocation()); }
	}
	else if (!Flies() && Phase == EPhase::Emerging)
	{
		if (ARFEFx* Fx = ARFEFx::Get(this)) { Fx->Fire(GetActorLocation() - FVector(0, 0, 60), FVector(0, 0, 500), 70.f, 200.f, 0.4f, 2.f); }
	}
}

void ARFEMachine::AddVane(USceneComponent* Parent, const FVector& At, const FRotator& Shut, const FRotator& Wide, float Scale)
{
	UStaticMeshComponent* V = RFEParts::Asset(this, Parent, TEXT("SM_LethariVane"), At, Shut, FVector(Scale));
	Vanes.Add(V);
	Shells.Add(V);
	ShutAt.Add(Shut);
	WideAt.Add(Wide);
}

void ARFEMachine::SetVanes(float To, float DeltaSeconds)
{
	const float Before = Open;
	Open = FMath::FInterpTo(Open, To, DeltaSeconds, 8.f);
	if (Before < 0.2f && Open >= 0.2f) { ARFEFx::Play(this, TEXT("S_Shell"), Center(), 0.5f, 1.1f); }
	for (int32 i = 0; i < Vanes.Num(); ++i) { Vanes[i]->SetRelativeRotation(FQuat::Slerp(ShutAt[i].Quaternion(), WideAt[i].Quaternion(), FMath::Clamp(Open, 0.f, 1.f))); }
}

// Strider

float ARFEStrider::MaxHealth() const { return URFETuning::Get().StriderHealth; }
float ARFEStrider::PlateMax() const { return URFETuning::Get().StriderPlate; }

void ARFEStrider::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Strider;
	Radius = 95.f;
	const FVector Hull(0, 0, 192);
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_StriderHull"), Hull));
	Pilot = RFEParts::Asset(this, Figure, TEXT("SM_LethariPilot"), Hull + FVector(22, 0, -4), FRotator::ZeroRotator, FVector(1.22f));
	Shells.Add(Pilot);
	for (const float Out : { -1.f, 1.f })
	{
		Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_LethariBarrel"), Hull + FVector(18, Out * 47, -10)));
		FRFELegs::FLeg L;
		L.Hip = FVector(-6, Out * 26, 172);
		L.Rest = FVector(-4, Out * 42, 0);
		L.Phase = Out > 0.f ? 0.5f : 0.f;
		L.Thigh = RFEParts::Asset(this, Figure, TEXT("SM_LethariThigh"), FVector::ZeroVector);
		L.Shin = RFEParts::Asset(this, Figure, TEXT("SM_LethariShin"), FVector::ZeroVector);
		Shells.Add(L.Thigh);
		Shells.Add(L.Shin);
		Limbs.Legs.Add(L);
	}
	Limbs.ThighLength = Limbs.ShinLength = 100.f;
	Limbs.Lift = 0.55f;
	// Knees fold backwards, like a wading bird.
	Limbs.Pole = FVector(-1.f, 0.15f, 0.2f);
	// Three plates over the open front, one from above and two from the sides.
	AddVane(Figure, Hull + FVector(72, 0, 34), FRotator(-78, 0, 0), FRotator(38, 0, 0), 0.62f);
	AddVane(Figure, Hull + FVector(72, 32, -4), FRotator(0, -100, 90), FRotator(0, 34, 90), 0.62f);
	AddVane(Figure, Hull + FVector(72, -32, -4), FRotator(0, 100, -90), FRotator(0, -34, -90), 0.62f);
	BuildHitVolumes(FVector(74, 42, 52), Hull + FVector(-2, 0, -8), 27.f, Hull + FVector(66, 0, 4));
	SetDormant(true);
}

void ARFEStrider::PoseUnder(float DeltaSeconds, float Alpha)
{
	SetVanes(0.f, DeltaSeconds);
	if (Phase == EPhase::Broken)
	{
		const float Down = 1.f - Alpha;
		Figure->SetRelativeLocationAndRotation(FVector(20.f * Down, 0, -92.f * Down), FRotator(-24.f * Down, 0, 16.f * Down));
		Limbs.Pose(Stride, 0.f, 0.f, Figure->GetRelativeLocation().Z);
		return;
	}
	// Falls tucked, then lands on both feet.
	const float Tuck = FMath::Clamp((1.f - Alpha) * 6.f, 0.f, 1.f);
	Figure->SetRelativeLocationAndRotation(FVector(0, 0, -40.f * (1.f - Tuck)), FRotator::ZeroRotator);
	Limbs.Pose(0.f, 0.f, Tuck * 0.6f, Figure->GetRelativeLocation().Z);
}

void ARFEStrider::PoseUp(float DeltaSeconds)
{
	Run = FMath::FInterpTo(Run, FMath::Clamp(Moved / 380.f, 0.f, 1.f), DeltaSeconds, 6.f);
	Stride += DeltaSeconds * FMath::Lerp(0.08f, 1.55f, Run);
	const float Beat = Stride * 4.f * PI;
	Figure->SetRelativeLocationAndRotation(FVector(0, 0, FMath::FInterpTo(Figure->GetRelativeLocation().Z, -12.f + 6.f * Run * FMath::Sin(Beat), DeltaSeconds, 14.f)),
		FRotator(-3.f * Run, 0, 3.f * Run * FMath::Sin(Beat * 0.5f)));
	Limbs.Pose(Stride, FMath::Lerp(0.f, 62.f, Run), 0.f, Figure->GetRelativeLocation().Z);
}

void ARFEStrider::Fight(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	Hunt(DeltaSeconds);
	ARFESite* Site = Prey ? nullptr : Quarry();
	const FVector At = GetActorLocation();
	const FVector Goal = Prey ? Siege->FeetOf(Prey) : Site ? Site->GetActorLocation() : Siege->GetMap()->Center(Side);
	const float Gap = FVector::Dist2D(At, Goal), Near = Prey ? 900.f : 1300.f, Range = Prey ? 2600.f : 2300.f;

	// Walks and fires at the same time. It never charges, it only keeps coming.
	if (Gap > Range * 0.8f || (Prey && Unseen > 0.f))
	{
		Spot = FVector::ZeroVector;
		if (!Travel(Prey ? Siege->FieldTo(Prey) : Siege->WallField(Side), T.StriderSpeed, DeltaSeconds)) { Walk(Goal, T.StriderSpeed, DeltaSeconds); }
	}
	else
	{
		if (Spot.IsZero() || FVector::Dist2D(At, Spot) < 80.f || (Prey && Gap < Near * 0.6f && FVector::Dist2D(Spot, Goal) < Gap))
		{
			const FVector Away = (At - Goal).GetSafeNormal2D();
			const FVector Across = FVector::CrossProduct(Away, FVector::UpVector) * (FMath::RandBool() ? 1.f : -1.f);
			Spot = Goal + Away * FMath::FRandRange(Near, Range * 0.7f) + Across * FMath::FRandRange(250.f, 700.f);
			if (!Siege->GetMap()->Ways().IsOpen(Spot)) { Spot = At + Across * 220.f; }
		}
		Walk(Spot, T.StriderSpeed * 0.65f, DeltaSeconds, false);
		Face(Goal, DeltaSeconds, 5.f);
	}

	const bool bCan = Gap < Range && (Prey ? Unseen <= 0.f : Site != nullptr);
	if (Clock <= 0.f && Rest <= 0.f && bCan)
	{
		Clock = 0.001f;
		Bolts = 0;
		ARFEFx::Play(this, TEXT("S_Charge"), EyeAt(), 0.55f, 1.5f);
	}
	if (Clock > 0.f)
	{
		Clock += DeltaSeconds;
		Face(Goal, DeltaSeconds, 7.f);
		if (Clock < 0.75f)
		{
			if (ARFEFx* Fx = ARFEFx::Get(this); Fx && FMath::FRand() < DeltaSeconds * 40.f) { Fx->Spark(EyeAt() + GetActorForwardVector() * 100.f + GetActorRightVector() * (FMath::RandBool() ? 47.f : -47.f), FMath::VRand() * 40.f, 5.f, 0.15f, RFEColor::Jade(), 6.f, 0.f); }
		}
		else if (Clock > 0.75f + Bolts * 0.14f && Bolts < 5 && bCan)
		{
			const float Out = Bolts % 2 ? 47.f : -47.f;
			const FVector From = Figure->GetComponentTransform().TransformPosition(FVector(108, Out, 182));
			const FVector Aimed = Prey ? Siege->ChestOf(Prey) + Prey->GetVelocity() * (Gap / 4200.f) * 0.5f + FMath::VRand() * (24.f + Gap * 0.012f) : WallPoint(*Site, 60.f, 230.f);
			++Bolts;
			++Strikes;
			ARFEShot::Launch(*Siege, ERFEShot::Bolt, From, Aimed);
			ARFEFx::Play(this, TEXT("S_Bolt"), From, 0.9f, FMath::FRandRange(0.94f, 1.06f));
			if (ARFEFx* Fx = ARFEFx::Get(this)) { Fx->Flash(From, RFEColor::Jade(), 9000.f, 0.08f); Fx->Spark(From, FVector::ZeroVector, 14.f, 0.06f, RFEColor::Jade(), 9.f, 0.f); }
		}
		if (Clock > 1.9f) { Clock = 0.f; Rest = FMath::FRandRange(1.1f, 1.9f); }
	}
	SetVanes(Clock > 0.35f ? 1.f : 0.f, DeltaSeconds);
	PoseUp(DeltaSeconds);
}

// Anchor

float ARFEAnchor::MaxHealth() const { return URFETuning::Get().AnchorHealth; }
float ARFEAnchor::PlateMax() const { return URFETuning::Get().AnchorPlate; }

void ARFEAnchor::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Anchor;
	Radius = 190.f;
	const FVector Hull(0, 0, 150);
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_AnchorHull"), Hull));
	Gun = RFEParts::Asset(this, Figure, TEXT("SM_AnchorGun"), Hull + FVector(-10, 0, 100));
	Pilot = RFEParts::Asset(this, Figure, TEXT("SM_LethariPilot"), Hull + FVector(92, 0, 6), FRotator::ZeroRotator, FVector(1.6f));
	Shells.Add(Gun);
	Shells.Add(Pilot);
	for (int32 i = 0; i < 4; ++i)
	{
		const float Front = i < 2 ? 1.f : -1.f, Out = i % 2 ? 1.f : -1.f;
		FRFELegs::FLeg L;
		L.Hip = FVector(Front * 78.f, Out * 44.f, 150.f);
		L.Rest = FVector(Front * 150.f, Out * 140.f, 0.f);
		L.Phase = (i == 0 || i == 3) ? 0.f : 0.5f;
		L.Thigh = RFEParts::Asset(this, Figure, TEXT("SM_LethariThigh"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.15f, 1.5f, 1.5f));
		L.Shin = RFEParts::Asset(this, Figure, TEXT("SM_LethariShin"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.5f, 1.6f, 1.6f));
		Shells.Add(L.Thigh);
		Shells.Add(L.Shin);
		Limbs.Legs.Add(L);
	}
	Limbs.ThighLength = 115.f;
	Limbs.ShinLength = 150.f;
	Limbs.Lift = 0.5f;
	Limbs.Pole = FVector(0.f, 0.7f, 1.f);
	AddVane(Figure, Hull + FVector(116, 0, 46), FRotator(-80, 0, 0), FRotator(30, 0, 0), 0.85f);
	AddVane(Figure, Hull + FVector(116, 48, 0), FRotator(0, -100, 90), FRotator(0, 30, 90), 0.85f);
	AddVane(Figure, Hull + FVector(116, -48, 0), FRotator(0, 100, -90), FRotator(0, -30, -90), 0.85f);
	BuildHitVolumes(FVector(118, 62, 66), Hull, 36.f, Hull + FVector(112, 0, 8));
	SetDormant(true);
}

void ARFEAnchor::PoseUnder(float DeltaSeconds, float Alpha)
{
	SetVanes(0.f, DeltaSeconds);
	Planted = Kick = 0.f;
	if (Phase == EPhase::Broken)
	{
		const float Down = 1.f - Alpha;
		Figure->SetRelativeLocationAndRotation(FVector(0, 0, -86.f * Down), FRotator(-9.f * Down, 0, 13.f * Down));
		Gun->SetRelativeRotation(FMath::RInterpTo(Gun->GetRelativeRotation(), FRotator(-14, 20, 0), DeltaSeconds, 3.f));
		Limbs.Pose(Stride, 0.f, 0.f, Figure->GetRelativeLocation().Z);
		return;
	}
	const float Tuck = FMath::Clamp((1.f - Alpha) * 6.f, 0.f, 1.f);
	Limbs.Pose(0.f, 0.f, Tuck * 0.7f, 0.f);
}

void ARFEAnchor::PoseUp(float DeltaSeconds)
{
	Run = FMath::FInterpTo(Run, FMath::Clamp(Moved / 220.f, 0.f, 1.f), DeltaSeconds, 5.f);
	Stride += DeltaSeconds * 0.95f * Run;
	Kick = FMath::FInterpTo(Kick, 0.f, DeltaSeconds, 4.f);
	Figure->SetRelativeLocationAndRotation(FVector(-26.f * Kick, 0, -38.f * Planted + 4.f * Run * FMath::Sin(Stride * 4.f * PI)), FRotator(5.f * Kick, 0, 0));
	Gun->SetRelativeRotation(FRotator(FMath::Lerp(2.f, GunPitch, Planted), 0, 0));
	Gun->SetRelativeLocation(FVector(-10.f - 40.f * Kick, 0, 250));
	Limbs.Pose(Stride, FMath::Lerp(0.f, 52.f, Run), 0.f, Figure->GetRelativeLocation().Z);
}

void ARFEAnchor::Fight(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	constexpr float Range = 4600.f;
	ARFESite* Site = Quarry();
	const FVector At = GetActorLocation(), Goal = Site ? Site->GetActorLocation() : Siege->GetMap()->Center(Side);
	const float Gap = FVector::Dist2D(At, Goal);
	if (Gap > Range && Planted < 0.05f)
	{
		Travel(Siege->WallField(Side), T.AnchorSpeed, DeltaSeconds);
		Dust(DeltaSeconds, 12.f, 220.f);
		SetVanes(0.f, DeltaSeconds);
		PoseUp(DeltaSeconds);
		return;
	}
	const FVector To = (Goal - At).GetSafeNormal2D();
	Face(Goal, DeltaSeconds, 1.6f);
	const bool bAligned = FVector::DotProduct(To, GetActorForwardVector()) > 0.985f;
	const float Was = Planted;
	Planted = FMath::FInterpConstantTo(Planted, bAligned || Planted > 0.05f ? 1.f : 0.f, DeltaSeconds, 0.8f);
	if (Was < 1.f && Planted >= 1.f) { ARFEFx::Play(this, TEXT("S_Brace"), At, 1.f, 0.6f); }
	// 6 seconds a shell, and the shell stands open for the last stretch of it.
	const float Flight = FMath::Clamp(Gap / 2600.f, 0.9f, 1.8f);
	const FVector Hub = Figure->GetComponentTransform().TransformPosition(FVector(-10, 0, 250));
	const FVector Velocity = (Goal + FVector(0, 0, 130) - Hub) / Flight + FVector(0, 0, 0.5f * 980.f * Flight);
	GunPitch = FMath::RadiansToDegrees(FMath::Atan2(Velocity.Z, Velocity.Size2D()));
	if (Planted >= 1.f && Site)
	{
		const float Before = Clock;
		Clock += DeltaSeconds;
		const FVector Muzzle = Hub + Velocity.GetSafeNormal() * 224.f;
		ARFEFx* Fx = ARFEFx::Get(this);
		if (Before < 4.4f && Clock >= 4.4f) { ARFEFx::Play(this, TEXT("S_Charge"), Muzzle, 1.f); }
		if (Clock > 4.4f && Fx && FMath::FRand() < DeltaSeconds * 50.f) { Fx->Spark(Muzzle + FMath::VRand() * 60.f, FMath::VRand() * 20.f, 4.f + (Clock - 4.4f) * 6.f, 0.2f, RFEColor::Jade(), 6.f, 0.f); }
		if (Clock >= 6.f)
		{
			Clock = 0.f;
			Kick = 1.f;
			++Strikes;
			ARFEShot::Launch(*Siege, ERFEShot::Shell, Muzzle, WallPoint(*Site, 90.f, 260.f), Flight);
			ARFEFx::Play(this, TEXT("S_Mortar"), Muzzle, 1.f);
			if (Fx)
			{
				Fx->Flash(Muzzle, RFEColor::Jade(), 80000.f, 0.25f);
				for (int32 i = 0; i < 8; ++i) { Fx->Smoke(Muzzle, Velocity.GetSafeNormal() * FMath::FRandRange(150.f, 500.f) + FMath::VRand() * 90.f, 50.f, 260.f, 1.6f, RFEColor::Salt() * 0.7f, 0.4f); }
			}
		}
	}
	SetVanes(Clock > 3.9f || (Clock < 0.6f && Strikes > 0) ? 1.f : 0.f, DeltaSeconds);
	PoseUp(DeltaSeconds);
}

// Skiff

float ARFESkiff::MaxHealth() const { return URFETuning::Get().SkiffHealth; }
float ARFESkiff::PlateMax() const { return URFETuning::Get().SkiffPlate; }
FVector ARFESkiff::EyeAt() const { return Figure->GetComponentTransform().TransformPosition(FVector(96, 0, -26)); }
bool ARFESkiff::IsHinge(const UPrimitiveComponent* C) const { return Super::IsHinge(C) || (C && C == OtherRing); }

void ARFESkiff::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Skiff;
	Radius = 220.f;
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_SkiffHull"), FVector::ZeroVector));
	Pilot = RFEParts::Asset(this, Figure, TEXT("SM_LethariPilot"), FVector(34, 0, 0));
	Shells.Add(Pilot);
	for (const float Out : { -1.f, 1.f }) { Rings.Add(RFEParts::Asset(this, Figure, TEXT("SM_SkiffRing"), FVector(-20, Out * 104, 6))); }
	AddVane(Figure, FVector(70, 0, 30), FRotator(-70, 0, 0), FRotator(34, 0, 0), 0.6f);
	AddVane(Figure, FVector(64, 0, -26), FRotator(64, 0, 180), FRotator(-34, 0, 180), 0.6f);
	BuildHitVolumes(FVector(92, 46, 40), FVector(0, 0, 0), 44.f, FVector(-20, 104, 6));
	OtherRing = NewObject<USphereComponent>(this);
	OtherRing->SetupAttachment(Base);
	OtherRing->SetSphereRadius(44.f);
	OtherRing->SetRelativeLocation(FVector(-20, -104, 6));
	OtherRing->SetCollisionObjectType(ECC_WorldDynamic);
	OtherRing->SetCollisionResponseToAllChannels(ECR_Ignore);
	OtherRing->SetCollisionResponseToChannel(ECC_RFEWeapon, ECR_Block);
	OtherRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OtherRing->RegisterComponent();
	SetDormant(true);
}

void ARFESkiff::OnArrived()
{
	Super::OnArrived();
	Around = FMath::FRandRange(-0.4f, 0.4f);
	WayRound = FMath::RandBool() ? 1.f : -1.f;
	OtherRing->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

float ARFESkiff::Absorb(float Damage, bool bHinge)
{
	if (bHinge) { SinceHurt = 0.f; return Damage; }
	return Super::Absorb(Damage, false);
}

void ARFESkiff::PoseUnder(float DeltaSeconds, float Alpha)
{
	if (Phase != EPhase::Broken) { return; }
	OtherRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fall(DeltaSeconds, 44.f);
	Figure->SetRelativeRotation(FRotator(-16.f * (1.f - Alpha), PhaseTime < 1.4f ? PhaseTime * 160.f : 224.f, 28.f * (1.f - Alpha)));
	if (ARFEFx* Fx = ARFEFx::Get(this); Fx && FMath::FRand() < DeltaSeconds * 30.f) { Fx->Smoke(GetActorLocation(), FVector(0, 0, 120), 50.f, 240.f, 1.6f, FLinearColor(0.06f, 0.06f, 0.07f), 0.4f); }
}

void ARFESkiff::Fight(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	const FVector At = GetActorLocation();
	const float Time = GetWorld()->GetTimeSeconds();
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	ARFESoldier* Me = Siege->Player();
	if (Prey && !Siege->InOpen(Prey)) { Prey = nullptr; }
	ARFESite* Site = Quarry();
	const FVector Center = Prey ? Siege->FeetOf(Prey) : Site ? Site->GetActorLocation() : Siege->GetMap()->Center(Side);
	// Holds still for the shot, then swings to a new side.
	const float Yaw = FMath::Clamp(Around, -1.2f, 1.2f);
	const FVector Goal = Center + FVector(FMath::Cos(Yaw) * 1900.f, FMath::Sin(Yaw) * 1900.f, 620.f + 60.f * FMath::Sin(Time * 1.1f));
	Fly(Goal, FVector::Dist2D(At, Center) > 3600.f ? 1600.f : Clock > 0.f ? 60.f : 620.f, DeltaSeconds);
	const FVector Right = GetActorRightVector();
	Figure->SetRelativeRotation(FMath::RInterpTo(Figure->GetRelativeRotation(), FRotator(-FVector::DotProduct(Drift, GetActorForwardVector()) * 0.018f, 0, FVector::DotProduct(Drift, Right) * 0.03f), DeltaSeconds, 4.f));
	for (int32 i = 0; i < Rings.Num(); ++i) { Rings[i]->AddLocalRotation(FRotator(0, (i ? 420.f : -420.f) * DeltaSeconds, 0)); }
	Face(Clock > 0.f ? Aim : Center, DeltaSeconds, 4.f);

	if (Clock <= 0.f)
	{
		SetVanes(0.f, DeltaSeconds);
		if (Rest > 0.f || FVector::Dist2D(At, Center) > 2700.f) { return; }
		Prey = nullptr;
		if (Me && Siege->InOpen(Me) && FVector::Dist2D(At, Me->GetActorLocation()) < 3800.f && Sees(Me)) { Prey = Me; }
		else if (AActor* Man = Siege->NearestInOpen(At, 2600.f); Man && Sees(Man)) { Prey = Man; }
		if (!Prey && !Site) { return; }
		bAtWall = !Prey;
		Aim = Prey ? Siege->ChestOf(Prey) : WallPoint(*Site, 80.f, 250.f);
		Clock = 0.001f;
		Tock = 0.f;
		ARFEFx::Play(this, TEXT("S_Charge"), EyeAt(), 0.9f, 1.7f);
		return;
	}
	Clock += DeltaSeconds;
	SetVanes(1.f, DeltaSeconds);
	// The aim trails a running target, so moving across it always helps.
	if (Prey) { Aim = FMath::VInterpConstantTo(Aim, Siege->ChestOf(Prey), DeltaSeconds, 430.f); }
	const FVector From = EyeAt();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFEBeam), false, this);
	const FVector Dir = (Aim - From).GetSafeNormal();
	FVector Tip = From + Dir * 6000.f;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, From, Tip, FCollisionObjectQueryParams(ECC_WorldStatic), Params)) { Tip = Hit.ImpactPoint; }
	ARFEFx* Fx = ARFEFx::Get(this);
	if (Clock < 0.9f)
	{
		if (Fx) { Fx->Streak(From, Tip, 0.7f, 0.03f, RFEColor::Jade(), 2.5f); }
		return;
	}
	if (Clock - DeltaSeconds < 0.9f)
	{
		++Strikes;
		ARFEFx::Play(this, TEXT("S_Beam"), From, 1.f);
		if (bAtWall) { if (const int32 Wall = Siege->GetMap()->WallAt(Tip)) { Siege->GetMap()->Site(Wall)->Hit(T.BoltHit, Tip); } }
	}
	if (Fx)
	{
		Fx->Streak(From, Tip, 7.f, 0.04f, RFEColor::Jade(), 9.f);
		Fx->Streak(From, Tip, 2.6f, 0.04f, FLinearColor::White, 16.f);
		if (FMath::FRand() < DeltaSeconds * 60.f) { Fx->Spark(Tip, (FMath::VRand() - Dir) * 260.f, 1.8f, 0.4f, RFEColor::Jade(), 7.f); }
		if (FMath::FRand() < DeltaSeconds * 20.f) { Fx->Flash(Tip - Dir * 30.f, RFEColor::Jade(), 12000.f, 0.08f); }
	}
	Tock -= DeltaSeconds;
	if (Tock <= 0.f)
	{
		Tock = 0.25f;
		if (AActor* Who = Siege->PersonAlong(From, Tip, 42.f, true)) { Siege->Hurt(Who, T.BeamDamage, From); }
	}
	if (Clock > 1.7f)
	{
		Clock = 0.f;
		Rest = FMath::FRandRange(2.2f, 3.4f);
		if (FMath::Abs(Around) > 0.9f) { WayRound = -FMath::Sign(Around); }
		Around += WayRound * FMath::FRandRange(0.45f, 0.8f);
	}
}

float ARFEStrider::RaidHit() const { return URFETuning::Get().BoltHit * 1.5f; }
float ARFEStrider::RaidSpeed() const { return URFETuning::Get().StriderSpeed; }
