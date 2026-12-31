#include "RFEMonsters.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFELane.h"
#include "RFEOutwork.h"
#include "RFESiege.h"
#include "RFEWorks.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "RFEVoices.h"
#include "RFEWeather.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

namespace
{
	/** Strings of slime that fall off whatever is this wet. */
	void Drool(const AActor* A, const FVector& At, float Spread, float Size)
	{
		if (ARFEFx* Fx = ARFEFx::Get(A)) { Fx->Spark(At + FMath::VRand() * Spread, FVector(0, 0, -60) + FMath::VRand() * 20.f, Size, 0.7f, FLinearColor(0.42f, 0.5f, 0.16f), 0.6f, 900.f); }
	}
}

// Shrike

float ARFEShrike::MaxHealth() const { return URFETuning::Get().ShrikeHealth; }

void ARFEShrike::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Shrike;
	Radius = 120.f;
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_ShrikeBody"), FVector::ZeroVector));
	Wings.Add(RFEParts::Asset(this, Figure, TEXT("SM_ShrikeWing"), FVector(14, 14, 10)));
	Wings.Add(RFEParts::Asset(this, Figure, TEXT("SM_ShrikeWing"), FVector(14, -14, 10), FRotator::ZeroRotator, FVector(1, -1, 1)));
	for (UStaticMeshComponent* W : Wings) { W->SetCustomPrimitiveDataFloat(1, 0.3f); }
	BuildHitVolumes(FVector(85, 52, 34), FVector(0, 0, 0), 42.f, FVector(-30, 0, -20));
	SetDormant(true);
}

void ARFEShrike::OnArrived()
{
	Super::OnArrived();
	Dive = EDive::Come;
	Way = FMath::RandBool() ? 1.f : -1.f;
	Beat = FMath::FRand() * 6.f;
	Turned = Folded = 0.f;
	Rest = FMath::FRandRange(1.f, 4.f);
}

void ARFEShrike::Flap(float DeltaSeconds, float Rate, float Fold)
{
	Beat += DeltaSeconds * Rate;
	Folded = FMath::FInterpTo(Folded, Fold, DeltaSeconds, 5.f);
	const float A = 34.f * FMath::Sin(Beat) * (1.f - Folded);
	Wings[0]->SetRelativeRotation(FRotator(6.f * FMath::Cos(Beat), 48.f * Folded, -A - 12.f * Folded));
	Wings[1]->SetRelativeRotation(FRotator(6.f * FMath::Cos(Beat), -48.f * Folded, A + 12.f * Folded));
	Figure->SetRelativeLocation(FVector(0, 0, -14.f * FMath::Sin(Beat) * (1.f - Folded)));
}

void ARFEShrike::PoseUnder(float DeltaSeconds, float Alpha)
{
	if (Phase != EPhase::Broken) { return; }
	Fall(DeltaSeconds, 34.f);
	Flap(DeltaSeconds, 2.f, 1.f);
	Figure->SetRelativeRotation(FRotator(-50.f * (1.f - Alpha), 0, 160.f * (1.f - Alpha)));
}

void ARFEShrike::Fight(float DeltaSeconds)
{
	const FVector At = GetActorLocation();
	ARFESite* Site = Quarry();
	const FVector Center = Site ? Site->GetActorLocation() : Siege->GetMap()->Center(Side);
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	const FVector Ring = Center + FVector(900, 0, 0);
	FVector Goal;
	float Speed = 1100.f;
	switch (Dive)
	{
	case EDive::Come:
		Goal = Ring + FVector(900, Way * 900.f, 1250);
		Speed = 1900.f;
		if (FVector::Dist2D(At, Goal) < 900.f) { Dive = EDive::Circle; }
		break;
	case EDive::Circle:
	{
		Turned += DeltaSeconds * 0.55f * Way;
		Goal = Ring + FVector(FMath::Cos(Turned) * 1500.f, FMath::Sin(Turned) * 1700.f, 1150.f + 160.f * FMath::Sin(Beat * 0.2f));
		if (Rest <= 0.f)
		{
			// A turret first, now and then someone in the open, otherwise the roof.
			Mark = FVector::ZeroVector;
			if (const ARFEOutwork* T = Siege->TurretNear(At, 5200.f); T && FMath::FRand() < 0.4f) { Mark = T->GetActorLocation() + FVector(0, 0, 120); }
			else if (AActor* Man = Siege->NearestInOpen(At, 2600.f); Man && FMath::FRand() < 0.5f) { Mark = Siege->FeetOf(Man); }
			else if (ARFESoldier* Me = Siege->Player(); Me && Siege->InOpen(Me) && FMath::FRand() < 0.35f) { Mark = Me->Feet(); }
			else if (Site) { Mark = Center + FVector(FMath::FRandRange(-120.f, 200.f), FMath::FRandRange(-260.f, 260.f), 260); }
			if (Mark.IsZero()) { Rest = 1.f; break; }
			Exit = Mark + (Mark - At).GetSafeNormal2D() * 1500.f + FVector(0, 0, 1100);
			Dropped = 0;
			Dive = EDive::In;
			ARFEFx::Play(this, TEXT("S_Shrike"), At, 1.f, FMath::FRandRange(0.88f, 1.12f));
		}
		break;
	}
	case EDive::In:
		Goal = Mark + FVector(0, 0, 420);
		Speed = 1900.f;
		if (FVector::Dist2D(At, Mark) < 700.f && Dropped < 2)
		{
			++Dropped;
			++Strikes;
			const FVector From = At - FVector(0, 0, 60), Aim = Mark + FMath::VRand() * FVector(90, 90, 0) * Dropped;
			ARFEShot::Launch(*Siege, ERFEShot::Spray, From, Aim, FMath::Clamp(FVector::Dist(From, Aim) / 1600.f, 0.35f, 0.7f));
			ARFEFx::Play(this, TEXT("S_Spray"), At, 0.9f, 1.3f);
			for (int32 i = 0; i < 5; ++i) { Drool(this, From, 30.f, 2.f); }
		}
		if (FVector::Dist2D(At, Mark) < 260.f) { Dive = EDive::Out; }
		break;
	default:
		Goal = Exit;
		Speed = 1600.f;
		if (FVector::Dist2D(At, Exit) < 500.f) { Dive = EDive::Circle; Rest = FMath::FRandRange(3.5f, 6.5f); Turned = (At - Ring).Rotation().Yaw * PI / 180.f; }
		break;
	}
	Fly(Goal, Speed, DeltaSeconds);
	Face(At + Drift * 10.f, DeltaSeconds, 5.f);
	const FVector V = Drift.GetSafeNormal();
	Figure->SetRelativeRotation(FMath::RInterpTo(Figure->GetRelativeRotation(), FRotator(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(V.Z, -1.0, 1.0))) * 0.7f, 0, Dive == EDive::Circle ? -24.f * Way : 0.f), DeltaSeconds, 4.f));
	Flap(DeltaSeconds, Dive == EDive::In ? 5.f : 11.f, Dive == EDive::In ? 0.8f : 0.f);
	if (FMath::FRand() < DeltaSeconds * 5.f) { Drool(this, At - FVector(0, 0, 20), 30.f, 1.4f); }
}

// Sliver

float ARFESliver::MaxHealth() const { return URFETuning::Get().SliverHealth; }
float ARFESliver::RaidHit() const { return URFETuning::Get().SliverClaw * 0.6f; }
float ARFESliver::RaidSpeed() const { return 700.f; }

void ARFESliver::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Sliver;
	Radius = 70.f;
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_SliverBody"), FVector(0, 0, 150)));
	Limbs.ThighLength = 118.f;
	Limbs.ShinLength = 165.f;
	Limbs.Lift = 0.5f;
	Limbs.Pole = FVector(0.f, 0.55f, 1.f);
	for (int32 i = 0; i < 4; ++i)
	{
		const float Front = i < 2 ? 1.f : -1.f, Out = i % 2 ? 1.f : -1.f;
		FRFELegs::FLeg L;
		L.Hip = FVector(Front > 0.f ? 34.f : -30.f, Out * 13.f, 148.f);
		L.Rest = FVector(Front > 0.f ? 96.f : -92.f, Out * 74.f, 0.f);
		L.Phase = (i == 0 || i == 3) ? 0.f : 0.5f;
		L.Thigh = RFEParts::Asset(this, Figure, TEXT("SM_SliverThigh"), FVector::ZeroVector);
		L.Shin = RFEParts::Asset(this, Figure, TEXT("SM_SliverShin"), FVector::ZeroVector);
		Shells.Add(L.Thigh);
		Shells.Add(L.Shin);
		Limbs.Legs.Add(L);
	}
	BuildHitVolumes(FVector(74, 26, 34), FVector(6, 0, 150), 28.f, FVector(76, 0, 176));
	SetDormant(true);
}

bool ARFESliver::IsUnseen(const FVector& Eye) const
{
	if (!IsActive() || bRushing || HitGlow > 0.05f || BurnLeft > 0.f || !Siege) { return false; }
	const ARFEWeather* W = Siege->GetWeather();
	return W && W->GetGloom() > 0.35f && !W->IsLit(GetActorLocation()) && FVector::Dist(GetActorLocation(), Eye) > 1300.f;
}

void ARFESliver::PoseUnder(float DeltaSeconds, float Alpha)
{
	Stride += DeltaSeconds;
	const bool bBroken = Phase == EPhase::Broken;
	const float Steep = 1.f - FMath::Square(Alpha);
	Figure->SetRelativeLocationAndRotation(FVector(0, 0, bBroken ? -112.f * (1.f - Alpha) : 0.f), FRotator(bBroken ? -14.f * (1.f - Alpha) : 55.f * Steep, 0, bBroken ? 46.f * (1.f - Alpha) : 0.f));
	Limbs.Pose(Stride, bBroken ? 0.f : 16.f, bBroken ? (1.f - Alpha) * 0.9f : FMath::Clamp(Steep * 1.3f, 0.f, 1.f), Figure->GetRelativeLocation().Z);
}

void ARFESliver::PoseUp(float DeltaSeconds, float Strike)
{
	Run = FMath::FInterpTo(Run, FMath::Clamp(Moved / 800.f, 0.f, 1.f), DeltaSeconds, 5.f);
	Struck = FMath::FInterpTo(Struck, Strike, DeltaSeconds, Strike > Struck ? 7.f : 20.f);
	Stride += DeltaSeconds * FMath::Lerp(0.35f, 2.6f, Run);
	// Low and level while it creeps, tall when it strikes, with a twitch that never quite stops.
	const float Now = GetWorld()->GetTimeSeconds() * 1.7f + GetUniqueID();
	const float Twitch = FMath::Max(0.f, FMath::Sin(Now) - 0.92f) * 60.f;
	const float Low = bRushing ? -18.f : -52.f;
	Figure->SetRelativeLocationAndRotation(FVector(26.f * Struck, 0, Low * (1.f - FMath::Max(0.f, Struck)) + 5.f * FMath::Sin(Stride * 4.f * PI) * Run), FRotator(26.f * Struck - 6.f * Run, Twitch * 0.6f, Twitch));
	Limbs.Pose(Stride, FMath::Lerp(16.f, 96.f, Run), 0.f, Figure->GetRelativeLocation().Z);
}

void ARFESliver::Fight(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	if (Clock <= 0.f) { Hunt(DeltaSeconds); }
	ARFESite* Site = Prey ? nullptr : Quarry();
	if (!Prey && !Site) { Prowl(T.SliverSpeed, DeltaSeconds); PoseUp(DeltaSeconds, 0.f); return; }
	const FVector At = GetActorLocation(), Goal = Prey ? Siege->FeetOf(Prey) : Site->GetActorLocation();
	const float Gap = FVector::Dist2D(At, Goal);
	const bool bWas = bRushing;
	bRushing = Gap < (Prey ? 1100.f : 1300.f) || HitGlow > 0.05f || (bRushing && Gap < 2200.f);
	if (bRushing && !bWas) { ARFEFx::Play(this, TEXT("S_Sliver"), At, 1.f, FMath::FRandRange(0.9f, 1.1f)); }
	const float Speed = bRushing ? T.SliverRush : T.SliverSpeed;
	if (Prey)
	{
		if (Gap < 190.f && FMath::Abs(Goal.Z - At.Z) < 180.f)
		{
			Face(Goal, DeltaSeconds, 12.f);
			Clock += DeltaSeconds;
			if (Clock > 1.25f)
			{
				Clock = 0.f;
				Rest = 0.3f;
				if (Sees(Prey)) { ++Strikes; Siege->Hurt(Prey, T.SliverDamage, At); ARFEFx::Play(this, TEXT("S_Claw"), At, 1.f, 0.8f); }
			}
			PoseUp(DeltaSeconds, Clock > 0.8f ? 1.f : 0.f);
			return;
		}
		Clock = 0.f;
		const bool bStraight = Gap < 600.f && FMath::Abs(Goal.Z - At.Z) < 60.f && Unseen <= 0.f;
		if (bStraight || !Travel(Siege->FieldTo(Prey), Speed, DeltaSeconds)) { Walk(Goal, Speed, DeltaSeconds); }
		PoseUp(DeltaSeconds, 0.f);
		return;
	}
	if (!TakeSlot(*Site, Speed, DeltaSeconds)) { Clock = 0.f; PoseUp(DeltaSeconds, 0.f); return; }
	Face(Goal + FVector(0, FMath::Clamp(At.Y - Goal.Y, -330.0, 330.0), 0), DeltaSeconds);
	Clock += DeltaSeconds;
	if (Clock >= 1.6f)
	{
		Clock = 0.001f;
		++Strikes;
		const FVector Cut = At + GetActorForwardVector() * 110.f + FVector(0, 0, 190);
		Site->Hit(T.SliverClaw, Cut);
		ARFEFx::Play(this, TEXT("S_Claw"), Cut, 0.9f, 0.75f);
		if (ARFEFx* Fx = ARFEFx::Get(this)) { for (int32 i = 0; i < 6; ++i) { Fx->Spark(Cut, FMath::VRand() * 300.f - GetActorForwardVector() * 160.f, 1.f, 0.35f, RFEColor::Amber(), 7.f); } }
	}
	PoseUp(DeltaSeconds, Clock > 1.1f ? 1.f : Clock < 0.15f ? -0.4f : 0.f);
}

// The second nest

float ARFENest::MaxHealth() const { return URFETuning::Get().NestHealth; }

void ARFENest::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Nest;
	Radius = 230.f;
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_Nest"), FVector::ZeroVector));
	for (int32 i = 0; i < 6; ++i)
	{
		const FVector D = FRotator(0, i * 60.f + 20.f, 0).Vector();
		Eggs.Add(RFEParts::Asset(this, Figure, TEXT("SM_EggSac"), D * (140.f + 34.f * (i % 2)) + FVector(0, 0, 30.f + 34.f * (i % 3)), FRotator(0, i * 77.f, 0), FVector(0.8f + 0.14f * (i % 3))));
		Shells.Add(Eggs.Last());
	}
	BuildHitVolumes(FVector(150, 150, 120), FVector(0, 0, 120), 90.f, FVector(0, 0, 270));
	SetDormant(true);
}

void ARFENest::OnArrived()
{
	Super::OnArrived();
	Rest = 1.5f;
	ARFEFx::Play(this, TEXT("S_Nest"), GetActorLocation(), 1.f);
}

void ARFENest::PoseUnder(float DeltaSeconds, float Alpha)
{
	if (Phase != EPhase::Broken) { Figure->SetRelativeScale3D(FVector(0.6f + 0.4f * Alpha)); Dust(DeltaSeconds, 26.f, 420.f); return; }
	Figure->SetRelativeScale3D(FVector(1.f + 0.25f * (1.f - Alpha), 1.f + 0.25f * (1.f - Alpha), FMath::Max(0.12f, Alpha)));
	for (UStaticMeshComponent* E : Eggs) { E->SetRelativeScale3D(E->GetRelativeScale3D() * FMath::Max(0.f, 1.f - DeltaSeconds * 1.6f)); }
}

void ARFENest::Fight(float DeltaSeconds)
{
	Heave += DeltaSeconds * 1.6f;
	const float B = 0.035f * FMath::Sin(Heave);
	Figure->SetRelativeScale3D(FVector(1.f + B, 1.f + B, 1.f - B));
	for (int32 i = 0; i < Eggs.Num(); ++i)
	{
		const float S = 0.8f + 0.14f * (i % 3) + 0.07f * FMath::Sin(Heave * 1.7f + i * 1.9f);
		Eggs[i]->SetRelativeScale3D(FVector(S, S, S * 1.05f));
		Eggs[i]->SetCustomPrimitiveDataFloat(1, 0.5f + 0.5f * FMath::Sin(Heave * 1.7f + i * 1.9f) + HitGlow);
	}
	if (FMath::FRand() < DeltaSeconds * 14.f) { Drool(this, GetActorLocation() + FVector(0, 0, 200), 170.f, 2.4f); }
	Rest -= DeltaSeconds;
	if (Rest > 0.f) { return; }
	Rest = 1.5f;
	int32 Mine = 0;
	for (const ARFEFoe* F : Siege->GetFoes()) { Mine += F->IsUp() && F->GetKind() == ERFEFoe::Skirl; }
	if (Mine >= Most) { return; }
	const FVector At = GetActorLocation() + FRotator(0, FMath::FRandRange(100.f, 260.f), 0).Vector() * 290.f;
	Siege->SpawnAt(ERFEFoe::Skirl, Side, Siege->GetMap()->Ways().IsOpen(At) ? At : GetActorLocation() + FVector(-300, 0, 0));
	++Strikes;
	ARFEFx::Play(this, TEXT("S_Burst"), At, 0.7f, FMath::FRandRange(1.1f, 1.4f));
}

// The boss

float ARFEGlut::FullHealth(int32 Difficulty) { return URFETuning::Get().GlutHealth * (Difficulty == 0 ? 0.75f : Difficulty == 2 ? 1.05f : 0.86f); }
float ARFEGlut::MaxHealth() const { return FullNow; }
FVector ARFEGlut::Mouth() const { return Figure->GetComponentTransform().TransformPosition(FVector(300, 0, 300)); }

void ARFEGlut::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Glut;
	Radius = 250.f;
	FullNow = FullHealth(1);
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_GlutBody"), FVector(0, 0, 300)));
	Jaw = RFEParts::Asset(this, Figure, TEXT("SM_GlutJaw"), FVector(196, 0, 262));
	Shells.Add(Jaw);
	Sac = RFEParts::Asset(this, Figure, TEXT("SM_GlutSac"), FVector(-120, 0, 400));
	Limbs.ThighLength = 260.f;
	Limbs.ShinLength = 370.f;
	Limbs.Lift = 0.42f;
	Limbs.Pole = FVector(0.f, 0.6f, 1.f);
	for (int32 i = 0; i < 6; ++i)
	{
		const float Out = i % 2 ? 1.f : -1.f, X = 150.f - (i / 2) * 150.f;
		FRFELegs::FLeg L;
		L.Hip = FVector(X, Out * 120.f, 290.f);
		L.Rest = FVector(X * 1.7f + 20.f, Out * 340.f, 0.f);
		L.Phase = ((i / 2) + i) % 2 ? 0.5f : 0.f;
		L.Thigh = RFEParts::Asset(this, Figure, TEXT("SM_GlutThigh"), FVector::ZeroVector);
		L.Shin = RFEParts::Asset(this, Figure, TEXT("SM_GlutShin"), FVector::ZeroVector);
		Shells.Add(L.Thigh);
		Shells.Add(L.Shin);
		Limbs.Legs.Add(L);
	}
	BuildHitVolumes(FVector(250, 150, 140), FVector(10, 0, 300), 110.f, FVector(-120, 0, 440));
	SetDormant(true);
}

void ARFEGlut::OnArrived()
{
	Super::OnArrived();
	Calls = Done = Turn = 0;
	Rear = Gape = Swell = Drip = Tread = 0.f;
	Move = EMove::Walk;
	Begin(EMove::Roar);
}

void ARFEGlut::OnBroken()
{
	Super::OnBroken();
	ARFEFx::Play2D(this, TEXT("S_GlutDie"), 1.f);
	if (ARFEFx* Fx = ARFEFx::Get(this))
	{
		for (int32 i = 0; i < 40; ++i) { Fx->Spark(Center(), (FMath::VRand() + FVector(0, 0, 0.7f)) * FMath::FRandRange(300.f, 1100.f), 6.f, FMath::FRandRange(0.6f, 1.6f), RFEColor::Acid(), 2.5f, 900.f); }
		for (int32 i = 0; i < 9; ++i) { const FVector At = GetActorLocation() + FRotator(0, i * 40.f, 0).Vector() * FMath::FRandRange(150.f, 520.f); Fx->Mark(At, FVector::UpVector, 260.f, i % 2 ? ERFEMark::Acid : ERFEMark::Ichor, 120.f); }
	}
}

void ARFEGlut::Begin(EMove What)
{
	Move = What;
	Clock = 0.001f;
	Done = 0;
	const TCHAR* Voice = What == EMove::Roar ? TEXT("S_GlutRoar") : What == EMove::Stamp ? TEXT("S_GlutGrunt") : TEXT("S_GlutRetch");
	ARFEFx::Play(this, Voice, EyeAt(), 1.f, FMath::FRandRange(0.94f, 1.05f));
	if (What == EMove::Roar) { ARFEFx::Play2D(this, Voice, 0.75f); }
}

void ARFEGlut::PoseUnder(float DeltaSeconds, float Alpha)
{
	Stride += DeltaSeconds * 0.5f;
	const bool bBroken = Phase == EPhase::Broken;
	if (!bBroken) { Dust(DeltaSeconds, 40.f, 700.f); }
	Figure->SetRelativeLocationAndRotation(FVector(0, 0, bBroken ? -215.f * (1.f - Alpha) : 0.f), FRotator(bBroken ? -8.f * (1.f - Alpha) : 34.f * (1.f - Alpha), 0, bBroken ? 13.f * (1.f - Alpha) : 0.f));
	Limbs.Pose(Stride, bBroken ? 0.f : 60.f, bBroken ? (1.f - Alpha) * 0.65f : FMath::Clamp((1.f - Alpha) * 1.2f, 0.f, 1.f), Figure->GetRelativeLocation().Z);
	Sac->SetRelativeScale3D(FVector(bBroken ? FMath::Max(0.25f, Alpha) : 1.f));
	Jaw->SetRelativeRotation(FRotator(bBroken ? -30.f * (1.f - Alpha) : -20.f, 0, 0));
}

void ARFEGlut::PoseUp(float DeltaSeconds)
{
	const bool bWalks = Move == EMove::Walk;
	Run = FMath::FInterpTo(Run, FMath::Clamp(Moved / 170.f, 0.f, 1.f), DeltaSeconds, 3.f);
	const float WantRear = Move == EMove::Stamp ? (Clock < 1.1f ? 1.f : -0.25f) : Move == EMove::Roar ? 0.55f : 0.f;
	Rear = FMath::FInterpTo(Rear, WantRear, DeltaSeconds, Move == EMove::Stamp && Clock >= 1.1f ? 16.f : 3.f);
	Gape = FMath::FInterpTo(Gape, bWalks ? 0.15f + 0.1f * FMath::Sin(GetWorld()->GetTimeSeconds() * 1.4f) : 1.f, DeltaSeconds, 5.f);
	Swell = FMath::FInterpTo(Swell, Move == EMove::Spray || Move == EMove::Lob ? 1.f : 0.f, DeltaSeconds, 2.5f);
	Stride += DeltaSeconds * FMath::Lerp(0.05f, 0.62f, Run);
	const float Beat = Stride * 4.f * PI, Breath = FMath::Sin(GetWorld()->GetTimeSeconds() * 1.8f);
	const float Shake = Move == EMove::Roar ? FMath::FRandRange(-2.f, 2.f) : 0.f;
	Figure->SetRelativeLocationAndRotation(FVector(-40.f * Rear, Shake, 14.f * FMath::Sin(Beat) * Run + 5.f * Breath + 60.f * Rear), FRotator(16.f * Rear, Shake * 0.3f, 2.5f * Run * FMath::Sin(Beat * 0.5f)));
	Jaw->SetRelativeRotation(FRotator(-38.f * Gape, 0, Shake));
	const float S = 1.f + 0.035f * Breath + 0.3f * Swell;
	Sac->SetRelativeScale3D(FVector(S, S, S * 1.08f));
	Sac->SetCustomPrimitiveDataFloat(1, 0.55f + 0.3f * Breath + 1.4f * Swell + HitGlow);
	Hinge->SetRelativeLocation(FVector(-120, 0, 440.f + 40.f * Swell));
	Limbs.Pose(Stride, FMath::Lerp(4.f, 120.f, Run), 0.f, Figure->GetRelativeLocation().Z);
	// The ground feels every step.
	const float Before = Tread;
	Tread = FMath::Fmod(Stride * 2.f, 1.f);
	if (Run > 0.4f && Tread < Before)
	{
		ARFEFx::Play(this, TEXT("S_GlutStep"), GetActorLocation(), 1.f, FMath::FRandRange(0.9f, 1.1f));
		if (ARFESoldier* Me = Siege->Player()) { Me->Jolt(0.35f * FMath::Clamp(1.f - FVector::Dist(Me->GetActorLocation(), GetActorLocation()) / 4000.f, 0.f, 1.f)); }
		if (ARFEFx* Fx = ARFEFx::Get(this)) { for (int32 i = 0; i < 5; ++i) { const FVector D = FMath::VRand().GetSafeNormal2D(); Fx->Dust(GetActorLocation() + D * 330.f, D * 160.f + FVector(0, 0, 90), 260.f); } }
	}
	Drip -= DeltaSeconds;
	if (Drip <= 0.f) { Drip = 0.05f; Drool(this, FMath::RandBool() ? Mouth() - FVector(0, 0, 60) : GetActorLocation() + FVector(0, 0, 220), 120.f, 3.4f); }
}

void ARFEGlut::Fight(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	ARFESite* Site = Quarry();
	const FVector At = GetActorLocation();
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	AActor* Man = Siege->Player() && Siege->InOpen(Siege->Player()) && FVector::Dist2D(At, Siege->Player()->GetActorLocation()) < 4200.f ? static_cast<AActor*>(Siege->Player()) : Siege->NearestInOpen(At, 3200.f);
	const FVector Wall = Site ? Site->GetActorLocation() : Siege->GetMap()->Center(Side);
	const float Gap = FVector::Dist2D(At, Wall);
	// Every quarter of its health it stops and calls.
	const int32 Owed = FMath::Min(3, FMath::FloorToInt32((1.f - GetHealth() / MaxHealth()) * 4.f));
	if (Move == EMove::Walk && Owed >= Calls && Calls > 0 && Owed > Calls - 1) { Begin(EMove::Roar); }

	if (Move != EMove::Walk)
	{
		Clock += DeltaSeconds;
		const FVector Goal = Man && Move != EMove::Stamp ? Siege->FeetOf(Man) : Wall;
		Face(Goal, DeltaSeconds, 1.8f);
		const float Reach = FVector::Dist(Mouth(), Goal);
		auto Spit = [&](ERFEShot Shot, float Spread, float Pace)
		{
			++Done;
			if (Done == 1) { ++Strikes; }
			// One in three goes for people when somebody stands outside. The rest keep at the wall.
			const bool bMan = Man && Done % 3 != 0;
			const FVector Aim = (bMan ? Siege->ChestOf(Man) + Man->GetVelocity() * 0.4f : Site ? WallPoint(*Site, 60.f, 300.f) : At + GetActorForwardVector() * 1200.f) + FMath::VRand() * FVector(Spread, Spread, Spread * 0.3f);
			ARFEShot::Launch(*Siege, Shot, Mouth(), Aim, FMath::Clamp(Reach / Pace, 0.45f, 2.4f));
			ARFEFx::Play(this, Shot == ERFEShot::Lob ? TEXT("S_Lob") : TEXT("S_Spray"), Mouth(), 1.f, FMath::FRandRange(0.6f, 0.75f));
			if (ARFEFx* Fx = ARFEFx::Get(this)) { for (int32 i = 0; i < 8; ++i) { Fx->Spark(Mouth(), (Aim - Mouth()).GetSafeNormal() * FMath::FRandRange(500.f, 1500.f) + FMath::VRand() * 200.f, 3.4f, 0.6f, RFEColor::Acid(), 3.f, 900.f); } }
		};
		bool bOver = false;
		switch (Move)
		{
		case EMove::Spray: if (Clock > 1.1f + Done * 0.16f && Done < 8) { Spit(ERFEShot::Spray, 130.f, 1700.f); } bOver = Clock > 3.1f; break;
		case EMove::Lob: if (Clock > 1.2f + Done * 0.35f && Done < 4) { Spit(ERFEShot::Lob, 210.f, 1900.f); } bOver = Clock > 3.2f; break;
		case EMove::Stamp:
			if (Clock > 1.18f && Done == 0)
			{
				++Done;
				++Strikes;
				const FVector Foot = At + GetActorForwardVector() * 330.f;
				if (Site && Gap < 1000.f) { Site->Hit(T.GlutStamp, Wall + (At - Wall).GetSafeNormal2D() * 330.f + FVector(0, 0, 130)); }
				Siege->HitOutworks(Foot, T.GlutStamp);
				Siege->Blast(Foot, 480.f, 40.f, At);
				ARFEFx::Play(this, TEXT("S_GlutStamp"), Foot, 1.f);
				if (ARFESoldier* Me = Siege->Player()) { Me->Jolt(1.2f * FMath::Clamp(1.f - FVector::Dist(Me->GetActorLocation(), Foot) / 4500.f, 0.f, 1.f)); }
				if (ARFEFx* Fx = ARFEFx::Get(this)) { for (int32 i = 0; i < 20; ++i) { const FVector D = FRotator(0, i * 18.f, 0).Vector(); Fx->Dust(Foot + D * 120.f, D * 520.f + FVector(0, 0, 160), 340.f); } }
			}
			bOver = Clock > 2.2f;
			break;
		default:
			if (Clock > 1.4f && Done == 0) { ++Done; ++Calls; Siege->CallMore(Side, Calls); }
			bOver = Clock > 2.6f;
			break;
		}
		if (bOver) { Move = EMove::Walk; Clock = 0.f; Rest = FMath::FRandRange(2.2f, 3.6f); }
		PoseUp(DeltaSeconds);
		return;
	}

	// It walks to the wall and stays there. On the way, and from there, it alternates.
	if (Gap > 880.f)
	{
		if (!Travel(Siege->WallField(Side), T.GlutSpeed, DeltaSeconds)) { Walk(Wall, T.GlutSpeed, DeltaSeconds); }
	}
	else { Face(Wall, DeltaSeconds, 1.5f); }
	if (Rest <= 0.f && Gap < 4600.f && (Site || Man))
	{
		++Turn;
		if (Gap < 960.f && Turn % 2 == 0) { Begin(EMove::Stamp); }
		else { Begin(Turn % 3 == 0 || Gap > 3000.f ? EMove::Lob : EMove::Spray); }
	}
	PoseUp(DeltaSeconds);
}
