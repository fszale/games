#include "RFETrooper.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGrenade.h"
#include "RFEOutwork.h"
#include "RFEVoices.h"
#include "RFELane.h"
#include "RFESiege.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFESwarm.h"
#include "RFETuning.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

ARFETrooper::ARFETrooper()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARFETrooper::Setup(ARFESiege* InSiege, const FString& InName, ERFEKit InKit)
{
	Siege = InSiege;
	Name = InName;
	const bool bNew = Hips == nullptr;
	if (bNew)
	{
		auto Joint = [this](USceneComponent* Parent, const FVector& At)
		{
			USceneComponent* J = NewObject<USceneComponent>(this);
			J->SetupAttachment(Parent);
			J->SetRelativeLocation(At);
			J->RegisterComponent();
			return J;
		};
		Hips = Joint(RootComponent, FVector(0, 0, 90));
		Upper = Joint(Hips, FVector::ZeroVector);
		Suit.Add(RFEParts::Asset(this, Upper, TEXT("SM_MarineTorso"), FVector::ZeroVector));
		Skull = RFEParts::Asset(this, Upper, TEXT("SM_MarineHead"), FVector(0, 0, 60));
		Suit.Add(Skull);
		// Shoulder height, a little to the right, where the tool's own origin sits.
		Tool = Joint(Upper, FVector(33, 7, 46));
		Suit.Add(RFEParts::Asset(this, Tool, TEXT("SM_MarineArms"), FVector::ZeroVector));
		for (const TCHAR* Gear : { TEXT("SM_TineFar"), TEXT("SM_KilnFar"), TEXT("SM_SpindleFar") }) { Weapon.Add(RFEParts::Asset(this, Tool, Gear, FVector::ZeroVector)); }
		for (const float Out : { -1.f, 1.f })
		{
			FRFELegs::FLeg L;
			L.Hip = FVector(0, Out * 10, 0);
			L.Rest = FVector(0, Out * 13, -90);
			L.Phase = Out > 0.f ? 0.5f : 0.f;
			L.Thigh = RFEParts::Asset(this, Hips, TEXT("SM_MarineThigh"), FVector::ZeroVector);
			L.Shin = RFEParts::Asset(this, Hips, TEXT("SM_MarineShin"), FVector::ZeroVector);
			Suit.Add(L.Thigh);
			Suit.Add(L.Shin);
			Limbs.Legs.Add(L);
		}
		Limbs.ThighLength = 44.f;
		Limbs.ShinLength = 46.f;
		Limbs.Lift = 0.45f;
		Limbs.Pole = FVector(1.f, 0.f, 0.1f);
		Limbs.Front = FVector::ForwardVector;
	}
	Kit = InKit;
	// Each kit has its own suit: slate marine, heavy red with a tank, white engineer.
	const TCHAR* Wears = Kit == ERFEKit::Scorcher ? TEXT("Burner") : Kit == ERFEKit::Patcher ? TEXT("Fixer") : TEXT("Marine");
	static const TCHAR* Pieces[] = { TEXT("Torso"), TEXT("Head"), TEXT("Arms"), TEXT("Thigh"), TEXT("Shin"), TEXT("Thigh"), TEXT("Shin") };
	for (int32 i = 0; i < Suit.Num(); ++i) { Suit[i]->SetStaticMesh(RFEParts::ArtMesh(*FString::Printf(TEXT("SM_%s%s"), Wears, Pieces[i]))); }
	const float Stance = Kit == ERFEKit::Scorcher ? 14.f : 11.5f;
	for (int32 i = 0; i < Limbs.Legs.Num(); ++i) { Limbs.Legs[i].Hip.Y = (i ? 1.f : -1.f) * Stance * 0.85f; Limbs.Legs[i].Rest.Y = (i ? 1.f : -1.f) * (Stance + 3.f); }
	for (int32 i = 0; i < Weapon.Num(); ++i) { Weapon[i]->SetVisibility(i == static_cast<int32>(Kit)); }
}

void ARFETrooper::Retire()
{
	bIdle = true;
	bManned = false;
	Health = 0.f;
	Post = INDEX_NONE;
	Within = 0;
	Mark = nullptr;
	bWelding = false;
	SetActorHiddenInGame(true);
	SetActorTickEnabled(false);
}

void ARFETrooper::Appear(const FVector& At, ERFEOrder InOrder)
{
	Mud = MudShown = 0.f;
	{ TInlineComponentArray<UStaticMeshComponent*> Parts(this); for (UStaticMeshComponent* P : Parts) { P->SetCustomPrimitiveDataFloat(2, 0.f); } }
	bIdle = false;
	Health = 100.f;
	Down = -1.f;
	Within = 0;
	Lift = Run = Flinch = Sheltered = 0.f;
	Rest = FMath::FRandRange(0.4f, 1.4f);
	Grenades = URFEKit::GrenadesFor(Kit);
	LobRest = FMath::FRandRange(4.f, 16.f);
	Post = INDEX_NONE;
	bGuard = false;
	Sortie = 0.f;
	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);
	SetActorLocation(At);
	Hips->SetRelativeLocationAndRotation(FVector(0, 0, 90), FRotator::ZeroRotator);
	Give(InOrder);
}

void ARFETrooper::Station(int32 Side)
{
	Appear(Siege->GetMap()->Center(Side), Side < 0 ? ERFEOrder::Reed : ERFEOrder::Bell);
	Within = Side;
	Post = Siege->TakePost(Side, this);
	if (Post != INDEX_NONE) { SetActorLocationAndRotation(Siege->PostAt(Side, Post).GetLocation(), Siege->PostAt(Side, Post).Rotator()); Lift = 45.f; }
}

void ARFETrooper::Give(ERFEOrder InOrder, const FVector& Spot)
{
	const int32 Was = Belongs();
	Order = InOrder;
	if (Belongs() != Was || Belongs() == 0) { Post = INDEX_NONE; }
	bGuard = false;
	Around = FVector::ZeroVector;
	bManned = false;
	if (Order == ERFEOrder::Outpost) { Camp = Siege->PickCamp(this); if (const ARFEOutpost* P = Camp.Get()) { Siege->GetMap()->Ways().Solve({ Siege->GetMap()->Ways().NodeAt(P->Rear()) }, HoldField); } }
	if (Order == ERFEOrder::Hold)
	{
		HoldAt = Spot;
		const FRFENav& Ways = Siege->GetMap()->Ways();
		Ways.Solve({ Ways.NodeAt(Spot) }, HoldField);
	}
}

bool ARFETrooper::IsInside(int32 Side) const { return Within == Side; }

void ARFETrooper::Eject(const FVector& At)
{
	Within = 0;
	Sortie = 0.f;
	Post = INDEX_NONE;
	bGuard = false;
	Lift = 0.f;
	SetActorLocation(At);
}

void ARFETrooper::Hurt(float Damage, const FVector& From)
{
	if (!IsAlive()) { return; }
	Health -= Damage;
	Flinch = 1.f;
	Sheltered = 0.f;
	ARFEVoices::Pain(this, Head(), Voice, Health <= 0.f);
	if (Health <= 0.f) { Lose(); return; }
	if (Health < 45.f) { ARFEVoices::Cue(this, TEXT("HurtMan"), this); }
}

void ARFETrooper::Patch(float Amount) { if (IsAlive()) { Health = FMath::Min(100.f, Health + Amount); } }

void ARFETrooper::Lob(float DeltaSeconds, const FVector& From)
{
	const URFETuning& T = URFETuning::Get();
	LobRest -= DeltaSeconds;
	if (LobRest > 0.f || Grenades <= 0 || !Mark || Mark->GetActorLocation().Z > 260.f) { return; }
	LobRest = 1.f;
	const FVector To = Mark->GetActorLocation() + Mark->GetVelocity() * 0.8f;
	const float Gap = FVector::Dist2D(To, From);
	if (Gap < 650.f || Gap > 2400.f) { return; }
	int32 Crowd = 0;
	for (const ARFEFoe* F : Siege->GetFoes()) { Crowd += F->IsActive() && !F->Flies() && FVector::Dist(F->GetActorLocation(), To) < T.GrenadeRadius * 0.8f ? (F->Radius > 90.f ? 3 : 1) : 0; }
	if (Crowd < 3) { return; }
	--Grenades;
	LobRest = T.TrooperGrenadeRest * FMath::FRandRange(0.8f, 1.3f);
	const float Flight = FMath::Clamp(Gap / 1500.f, 0.6f, 1.5f);
	FVector V = (To - From) / Flight;
	V.Z += 0.5f * ARFEGrenade::Gravity * Flight;
	// From behind a slit it has to leave flat. The gap is only a hand tall.
	if (Within != 0) { V = (To - From).GetSafeNormal2D() * T.GrenadeSpeed + FVector(0, 0, 150); }
	ARFEGrenade::Throw(*this, From, V, T.TrooperGrenade, false);
	ARFEVoices::Cue(this, TEXT("Grenade"), this);
	ARFEFx::Play(this, TEXT("S_Throw"), Chest(), 0.5f);
}

void ARFETrooper::Lose()
{
	Health = 0.f;
	Down = 0.f;
	Post = INDEX_NONE;
	Within = 0;
	bManned = false;
	bWelding = false;
	ARFEFx::Play(this, TEXT("S_Down"), Chest(), 0.7f);
	Siege->NoteLost(*this);
}

FVector ARFETrooper::Muzzle() const { return Tool->GetComponentTransform().TransformPosition(FVector(52, 0, 1)); }

FVector ARFETrooper::Sight() const
{
	if (Within == 0 || Lift < 25.f) { return Muzzle(); }
	// Rifles rest on the sill, so the shot leaves from its outer edge and can reach the foot of the wall.
	const FVector C = Siege->GetMap()->Center(Within), D = Feet() - C;
	if (Post >= 4) { return C + FVector(FMath::Clamp(D.X, -25.0, 195.0), D.Y < 0.f ? -412.f : 412.f, 199); }
	return C + FVector(352, FMath::Clamp(D.Y, -295.0, 155.0), 199);
}

bool ARFETrooper::Step(const FVector& To, float Pace, float DeltaSeconds)
{
	const FVector At = Feet();
	const FVector D = (To - At) * FVector(1, 1, 0);
	const float Left = D.Size();
	const FVector Next = At + D.GetSafeNormal() * FMath::Min(Left, Pace * DeltaSeconds);
	float Floor = To.Z;
	if (Within == 0)
	{
		FHitResult Hit;
		Floor = GetWorld()->LineTraceSingleByObjectType(Hit, FVector(Next.X, Next.Y, At.Z + 130.f), FVector(Next.X, Next.Y, At.Z - 400.f), FCollisionObjectQueryParams(ECC_WorldStatic)) ? static_cast<float>(Hit.ImpactPoint.Z) : At.Z;
		// Gaps between the trench lids are stepped across.
		if (At.Z > -30.f && Floor < 0.f && To.Z > -30.f) { Floor = 0.f; }
	}
	SetActorLocation(FVector(Next.X, Next.Y, FMath::FInterpTo(At.Z, Floor, DeltaSeconds, 16.f) + Lift));
	if (Left > 25.f && (!Mark || Kit == ERFEKit::Patcher)) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), D.Rotation(), DeltaSeconds, 10.f)); }
	if (Within == 0 && Left > 14.f)
	{
		// Out there it sticks to them, and they leave prints that fill with water.
		Mud = FMath::Min(0.72f, Mud + DeltaSeconds * 0.011f);
		if ((Gone += Pace * DeltaSeconds) > 92.f)
		{
			Gone = 0.f;
			bLeftFoot = !bLeftFoot;
			if (ARFEFx* Fx = ARFEFx::Get(this); Fx && Floor < 30.f) { Fx->Print(Feet() + FRotator(0, D.Rotation().Yaw, 0).RotateVector(FVector(0, bLeftFoot ? -12.f : 12.f, 0)), D.Rotation().Yaw, 18.f); }
		}
		if (Mud > MudShown + 0.04f)
		{
			MudShown = Mud;
			TInlineComponentArray<UStaticMeshComponent*> Parts(this);
			for (UStaticMeshComponent* P : Parts) { P->SetCustomPrimitiveDataFloat(2, Mud); }
		}
	}
	return Left < 14.f;
}

/** To the open back of the outpost, then straight to a place at its front wall. */
bool ARFETrooper::GoOutpost(float DeltaSeconds)
{
	const ARFEOutpost* P = Camp.Get();
	if (!P || !P->IsStanding())
	{
		bManned = false;
		const bool bReed = Siege->GetMap()->Site(-1)->IsStanding(), bBell = Siege->GetMap()->Site(1)->IsStanding();
		Give(bReed && (!bBell || Siege->CountAt(-1) <= Siege->CountAt(1)) ? ERFEOrder::Reed : ERFEOrder::Bell);
		return false;
	}
	const URFETuning& T = URFETuning::Get();
	const FVector At = P->PostAt(Siege->OutpostIndex(*this));
	bManned = P->Holds(Feet());
	if (bManned || (FVector::Dist2D(Feet(), P->Rear()) < 230.f && Feet().X < P->GetActorLocation().X - 200.f && Within == 0))
	{
		const bool bThere = Step(At, T.TrooperSpeed * 0.7f, DeltaSeconds);
		if (bThere && !Mark) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator::ZeroRotator, DeltaSeconds, 5.f)); }
		return bThere;
	}
	GoOutside(HoldField, P->Rear(), DeltaSeconds);
	return false;
}

/** Through the hatch, then across the floor. */
bool ARFETrooper::GoInside(int32 Side, const FVector& To, float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	const FVector C = Siege->GetMap()->Center(Side);
	if (Within != Side)
	{
		if (Within != 0) { GoOutside(FRFEField(), To, DeltaSeconds); return false; }
		const FVector D = Feet() - C;
		if (D.X < -255.f && D.X > -640.f && FMath::Abs(D.Y) < 60.f && FMath::Abs(D.Z) < 60.f)
		{
			if (Step(C + FVector(-230, D.Y * 0.5f, 0), T.TrooperSpeed * 0.7f, DeltaSeconds) || (Feet() - C).X > -262.f) { Within = Side; }
			return false;
		}
		if (D.X > -330.f && FMath::Abs(D.X) < 280.f && FMath::Abs(D.Y) < 80.f) { Within = Side; return false; }
		FVector Next;
		const FVector Door = C + FVector(-470, 0, 0);
		if (FVector::Dist2D(Feet(), Door) < 170.f || !Siege->GetMap()->Ways().Ahead(Siege->DoorField(Side), Feet(), Next)) { Next = Door; }
		Step(Next, T.TrooperSpeed, DeltaSeconds);
		return false;
	}
	return Step(To, T.TrooperSpeed * 0.6f, DeltaSeconds);
}

bool ARFETrooper::GoOutside(const FRFEField& Field, const FVector& To, float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	if (Within != 0)
	{
		const FVector C = Siege->GetMap()->Center(Within), D = Feet() - C;
		if (FMath::Abs(D.Y) > 40.f && D.X > -300.f) { Step(C + FVector(-210, 0, 0), T.TrooperSpeed * 0.6f, DeltaSeconds); }
		else if (Step(C + FVector(-470, 0, 0), T.TrooperSpeed * 0.7f, DeltaSeconds) || D.X < -440.f) { Within = 0; }
		return false;
	}
	FVector Next;
	if (FVector::Dist2D(Feet(), To) > 160.f && Siege->GetMap()->Ways().Ahead(Field, Feet(), Next)) { Step(Next, T.TrooperSpeed, DeltaSeconds); return false; }
	return Step(To, T.TrooperSpeed * 0.8f, DeltaSeconds);
}

void ARFETrooper::Move(float DeltaSeconds)
{
	const int32 Home = Belongs();
	ARFESingingCut* Map = Siege->GetMap();
	if (Home != 0)
	{
		ARFESite* Site = Map->Site(Home);
		if (Site->IsStanding())
		{
			if (Post == INDEX_NONE)
			{
				Post = Siege->TakePost(Home, this);
				bGuard = Post == INDEX_NONE;
			}
			if (Post != INDEX_NONE)
			{
				bGuard = false;
				// The player needs that slit more.
				const ARFESoldier* Me = Siege->Player();
				const FVector At = Siege->PostAt(Home, Post).GetLocation();
				Crowded = Me && Within == Home && FVector::Dist2D(Me->Feet(), At) < 62.f ? Crowded + DeltaSeconds : 0.f;
				if (Crowded > 0.5f) { Crowded = 0.f; Post = Siege->TakePost(Home, this, Post); if (Post == INDEX_NONE) { return; } }
				if (Repair(DeltaSeconds)) { return; }
				if (Sorties(Home, DeltaSeconds)) { return; }
				const bool bThere = GoInside(Home, FVector(At.X, At.Y, Map->Center(Home).Z), DeltaSeconds);
				Lift = FMath::FInterpTo(Lift, bThere ? 45.f : 0.f, DeltaSeconds, 9.f);
				if (bThere && !Mark) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), Siege->PostAt(Home, Post).Rotator(), DeltaSeconds, 5.f)); }
				return;
			}
		}
		// Full, or fallen. Hold the ground behind it.
		if (Repair(DeltaSeconds)) { return; }
		if (Around.IsZero()) { Around = Site->ExitSpot(Siege->GuardIndex(*this)); }
		GoOutside(Siege->DoorField(Home), Around, DeltaSeconds);
		return;
	}
	if (Order == ERFEOrder::Outpost) { GoOutpost(DeltaSeconds); return; }
	bManned = false;
	if (Order == ERFEOrder::Hold)
	{
		const int32 Inside = Map->ShelterAt(HoldAt + FVector(0, 0, 10));
		if (Inside == -1 || Inside == 1) { GoInside(Inside, HoldAt, DeltaSeconds); } else { GoOutside(HoldField, HoldAt, DeltaSeconds); }
		return;
	}
	// Follow: a loose place behind the player's shoulder.
	const ARFESoldier* Me = Siege->Player();
	if (!Me) { return; }
	const FVector Theirs = Me->Feet();
	const int32 In = Map->ShelterAt(Theirs), Shelter = In == 2 ? 0 : In;
	const int32 Index = Siege->FollowIndex(*this);
	const FVector Behind = Theirs - Me->GetActorForwardVector() * (150.f + 70.f * (Index / 2)) + Me->GetActorRightVector() * (Index % 2 ? 110.f : -110.f);
	const float Gap = FVector::Dist2D(Feet(), Theirs);
	if (Shelter != 0)
	{
		const FVector C = Map->Center(Shelter);
		if (Within != Shelter || Gap > 260.f) { GoInside(Shelter, FVector(FMath::Clamp(Behind.X, C.X - 230, C.X + 200), FMath::Clamp(Behind.Y, C.Y - 300, C.Y + 300), C.Z), DeltaSeconds); }
	}
	else if (Within != 0) { GoOutside(FRFEField(), Behind, DeltaSeconds); }
	else if (Gap > 260.f || Speed.Size2D() > 200.f)
	{
		const bool bOpen = Gap < 420.f && FMath::Abs(Theirs.Z - Feet().Z) < 50.f && Map->Ways().IsOpen(Behind);
		if (bOpen) { Step(Behind, URFETuning::Get().TrooperSpeed, DeltaSeconds); }
		else { GoOutside(Siege->FieldTo(Siege->Player()), Theirs, DeltaSeconds); }
	}
}

/** Nobody can hit a side wall's attackers from a slit. Two go out by the hatch and clear it, then come back in. */
bool ARFETrooper::Sorties(int32 Home, float DeltaSeconds)
{
	const bool bNeeded = Siege->AtSides(Home);
	if (Sortie <= 0.f)
	{
		if (!bNeeded || Mark || Kit == ERFEKit::Patcher || Health < 70.f || Siege->CountSorties(Home) >= 2) { return false; }
		Sortie = 2.5f;
	}
	Sortie = bNeeded && Health > 40.f ? 2.5f : Sortie - DeltaSeconds;
	if (Sortie <= 0.f || Health <= 40.f) { Sortie = 0.f; return false; }
	Lift = FMath::FInterpTo(Lift, 0.f, DeltaSeconds, 9.f);
	const FVector C = Siege->GetMap()->Center(Home);
	const float Out = Post % 2 ? 1.f : -1.f;
	if (Mark && Within == 0) { return true; }
	if (GoOutside(Siege->DoorField(Home), C + FVector(-560, Out * 500.f, 0), DeltaSeconds) && !Mark && Siege->GetMap()->Ways().IsOpen(Feet() + FVector(0, 40 * Out, 0))) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator::ZeroRotator, DeltaSeconds, 6.f)); }
	return true;
}

bool ARFETrooper::Repair(float DeltaSeconds)
{
	bWelding = false;
	if (Kit != ERFEKit::Patcher) { return false; }
	const int32 Home = Belongs();
	ARFESingingCut* Map = Siege->GetMap();
	ARFESite* Site = Home != 0 ? Map->Site(Home) : nullptr;
	if (!Site) { return false; }
	const float Skill = URFETuning::Get().TrooperWeld * Siege->WeldBoost();
	if (!Site->IsStanding())
	{
		const FVector Stand = Site->GetActorLocation() + FVector(-400, 190, 0);
		if (GoOutside(Siege->DoorField(Home), Stand, DeltaSeconds))
		{
			SetActorRotation(FRotator::ZeroRotator);
			if (!Site->IsContested()) { bWelding = true; WeldAt = Site->GetJunction()->GetActorLocation() - FVector(26, 0, 0); Site->Build(DeltaSeconds * Skill); }
		}
		return true;
	}
	ARFEInteractable* Work = Site->WorstPatch();
	if (ARFESeam* Seam = Map->Seams[Home > 0 ? 1 : 0]; Seam->GetIntegrity() < 100.f) { Work = Seam; }
	if (!Work) { return false; }
	const FVector In = Work->GetActorLocation() - Work->GetActorForwardVector() * 95.f;
	const FVector Stand(In.X, In.Y, Site->GetActorLocation().Z);
	Lift = FMath::FInterpTo(Lift, 0.f, DeltaSeconds, 9.f);
	if (GoInside(Home, Stand, DeltaSeconds))
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Work->GetActorRotation(), DeltaSeconds, 8.f));
		if (!bWelding) { ARFEVoices::Cue(this, TEXT("Repair"), this); }
		bWelding = true;
		WeldAt = Work->GetActorLocation() - Work->GetActorForwardVector() * 18.f;
		Work->WeldFor(DeltaSeconds, false, Skill);
	}
	return true;
}

void ARFETrooper::Fight(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	if (bWelding)
	{
		Mark = nullptr;
		Puff -= DeltaSeconds;
		if (ARFEFx* Fx = ARFEFx::Get(this); Fx && Puff <= 0.f)
		{
			Puff = 0.07f;
			const FVector At = WeldAt + FMath::VRand() * 7.f;
			for (int32 i = 0; i < 2; ++i) { Fx->Spark(At, FMath::VRand() * 200.f + FVector(0, 0, 80), 1.f, 0.5f, RFEColor::Amber(), 11.f); }
			Fx->Spark(At, FVector::ZeroVector, 12.f, 0.07f, FLinearColor(0.65f, 0.82f, 1.f), 12.f, 0.f);
			if (FMath::FRand() < 0.4f) { Fx->Flash(At, FLinearColor(0.7f, 0.85f, 1.f), 1600.f, 0.06f); }
		}
		return;
	}
	const FVector Eye = Muzzle(), From = Within != 0 ? Sight() : Eye;
	const float Range = Kit == ERFEKit::Scorcher ? 1000.f : 6000.f;
	Look -= DeltaSeconds;
	if (Mark && (!Mark->IsUp() || Mark->GetPhase() != ARFETarget::EPhase::Active)) { Mark = nullptr; Look = FMath::Min(Look, 0.15f); }
	if (Look <= 0.f)
	{
		Look = FMath::FRandRange(0.35f, 0.6f);
		Mark = Kit == ERFEKit::Patcher ? nullptr : Siege->PickMark(*this, Sight(), Range);
	}
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	Aim = FMath::FInterpTo(Aim, Mark ? 1.f : 0.f, DeltaSeconds, 8.f);
	if (!Mark) { Rounds = 0; return; }
	Lob(DeltaSeconds, From);
	const FVector To = Mark->Center() - From;
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, To.Rotation().Yaw, 0), DeltaSeconds, 9.f));
	AimPitch = FMath::FInterpTo(AimPitch, FMath::Clamp(To.Rotation().Pitch, -35.f, 60.f), DeltaSeconds, 9.f);
	if (Aim < 0.8f || Rest > 0.f) { return; }
	ARFEFx* Fx = ARFEFx::Get(this);
	const FVector Dir = To.GetSafeNormal();
	Interval -= DeltaSeconds;
	if (Kit == ERFEKit::Scorcher)
	{
		if (Fx) { Fx->Fire(Eye + Dir * 14.f, FMath::VRandCone(Dir, 0.12f) * 1500.f, 12.f, 120.f, FMath::Clamp(To.Size() / 1500.f, 0.1f, 0.6f), 1.6f); }
		if (Interval <= 0.f)
		{
			Interval = 0.2f;
			Mark->bByPlayer = false;
			Mark->Ignite(T.ScorcherBurnPerSecond * 0.5f, 1.5f);
			Mark->ApplyHit(T.ScorcherDamagePerSecond * 0.35f * 0.2f * Mark->BurnScale(), false);
			if (Rounds++ % 5 == 0) { ARFEFx::Play(this, TEXT("S_Vent"), Eye, 0.35f, 0.7f); }
			if (Rounds > 12) { Rounds = 0; Rest = FMath::FRandRange(0.8f, 1.6f); }
		}
		return;
	}
	if (Interval > 0.f) { return; }
	Interval = 0.11f;
	const float Gap = To.Size();
	const bool bHit = FMath::FRand() < FMath::GetMappedRangeValueClamped(FVector2D(600, 6000), FVector2D(0.62f, 0.2f), Gap);
	const FVector End = bHit ? Mark->Center() : Mark->Center() + FMath::VRand() * 90.f + Dir * 900.f;
	if (Fx)
	{
		Fx->Streak(Eye, End, 1.2f, 0.06f, RFEColor::Amber(), 7.f);
		Fx->Fire(Eye + Dir * 10.f, Dir * 90.f, 20.f, 30.f, 0.05f, 7.f);
		if (Rounds == 0) { Fx->Flash(Eye, RFEColor::Amber(), 3200.f, 0.06f); }
	}
	ARFEFx::Play(this, TEXT("S_Shot"), Eye, 0.42f, FMath::FRandRange(0.88f, 0.98f));
	if (bHit)
	{
		Mark->bByPlayer = false;
		Mark->ApplyHit(T.TrooperDamage * Siege->AimBoost(), FMath::FRand() < 0.12f);
		if (Fx) { Fx->Impact(End, -Dir, RFEColor::Coral(), 2); }
	}
	if (++Rounds >= 4) { Rounds = 0; Rest = FMath::FRandRange(0.9f, 1.8f); }
}

void ARFETrooper::PoseBody(float DeltaSeconds)
{
	const float V = Speed.Size2D();
	Run = FMath::FInterpTo(Run, FMath::Clamp(V / 480.f, 0.f, 1.f), DeltaSeconds, 9.f);
	Stride += DeltaSeconds * FMath::Lerp(0.f, 1.75f, Run);
	Flinch = FMath::Max(0.f, Flinch - DeltaSeconds * 3.f);
	const float Beat = Stride * 4.f * PI;
	// A little bent at the knees, lower while welding.
	const float Dip = 5.f + 3.f * Run + (bWelding ? 24.f : 0.f) + 3.f * Run * FMath::Sin(Beat);
	Hips->SetRelativeLocation(FVector(0, 0, FMath::FInterpTo(Hips->GetRelativeLocation().Z, 90.f - Dip, DeltaSeconds, 14.f)));
	const float Lean = -11.f * Run - (bWelding ? 14.f : 0.f) - 5.f * Flinch;
	Upper->SetRelativeRotation(FMath::RInterpTo(Upper->GetRelativeRotation(), FRotator(Lean, 4.f * Run * FMath::Sin(Beat * 0.5f), 2.f * Run * FMath::Cos(Beat * 0.5f)), DeltaSeconds, 14.f));
	if (!Mark) { AimPitch = FMath::FInterpTo(AimPitch, 0.f, DeltaSeconds, 5.f); }
	// Muzzle low while running, level when there is something to shoot.
	const float Up = FMath::Max(Aim, bWelding ? 0.8f : 0.f);
	Tool->SetRelativeLocation(FVector(33.f, 7.f, FMath::Lerp(33.f, Lift > 25.f ? 68.f : 47.f, Up)));
	Tool->SetRelativeRotation(FRotator(FMath::Lerp(-24.f, 0.f, Up) + AimPitch * Aim - Lean * Up, FMath::Lerp(-16.f, 0.f, Up), 0));
	Skull->SetRelativeRotation(FRotator(AimPitch * 0.6f * Aim - Lean * 0.7f, 0, 0));
	Limbs.Pose(Stride, 34.f * Run, 0.f, Hips->GetRelativeLocation().Z - 90.f);
}

void ARFETrooper::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Siege || bIdle) { return; }
	if (Down >= 0.f)
	{
		Down += DeltaSeconds;
		const float A = FMath::Clamp(Down / 0.5f, 0.f, 1.f);
		Hips->SetRelativeLocationAndRotation(FVector(-30.f * A, 0, FMath::Lerp(85.f, 18.f, A * A)), FRotator(82.f * A * A, 0, 0));
		if (Down > 4.f) { Retire(); }
		return;
	}
	const FVector Before = Feet();
	Move(DeltaSeconds);
	Speed = (Feet() - Before) / FMath::Max(DeltaSeconds, 1.e-4f) * FVector(1, 1, 0);
	Fight(DeltaSeconds);
	PoseBody(DeltaSeconds);
	Sheltered = bManned || (Within != 0 && Siege->GetMap()->IsWorking(Within)) ? Sheltered + DeltaSeconds : 0.f;
	if (Sheltered > URFETuning::Get().HealDelay) { Health = FMath::Min(100.f, Health + ARFESoldier::HealRate(Health) * DeltaSeconds); }
}
