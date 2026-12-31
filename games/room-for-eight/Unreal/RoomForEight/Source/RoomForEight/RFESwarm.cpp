#include "RFESwarm.h"
#include "RoomForEight.h"
#include "RFEWeather.h"
#include "RFEFx.h"
#include "RFELane.h"
#include "RFESiege.h"
#include "RFESite.h"
#include "RFEOutwork.h"
#include "RFESoldier.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

// Shots

ARFEShot::ARFEShot()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ARFEShot* ARFEShot::Launch(ARFESiege& Siege, ERFEShot Kind, const FVector& From, const FVector& Aim, float Flight)
{
	ARFEShot* S = Siege.GetWorld()->SpawnActor<ARFEShot>(From, (Aim - From).Rotation());
	if (!S) { return nullptr; }
	S->Siege = &Siege;
	S->Kind = Kind;
	S->Source = From;
	switch (Kind)
	{
	case ERFEShot::Needle:
		S->Velocity = (Aim - From).GetSafeNormal() * 3600.f;
		RFEParts::Asset(S, S->RootComponent, TEXT("SM_Spike"), FVector::ZeroVector);
		break;
	case ERFEShot::Bolt:
		S->Velocity = (Aim - From).GetSafeNormal() * 4200.f;
		RFEParts::Add(S, S->RootComponent, ERFEShape::Sphere, FVector::ZeroVector, FVector(86, 9, 9), FRotator::ZeroRotator, RFEParts::Skin(TEXT("M_JadeGlow")));
		break;
	default:
	{
		S->Gravity = 980.f;
		const float T = FMath::Max(0.25f, Flight);
		S->Velocity = (Aim - From) / T + FVector(0, 0, 0.5f * S->Gravity * T);
		const bool bShell = Kind == ERFEShot::Shell;
		const float Size = bShell ? 46.f : Kind == ERFEShot::Lob ? 34.f : 22.f;
		RFEParts::Add(S, S->RootComponent, ERFEShape::Sphere, FVector::ZeroVector, FVector(Size * 1.5f, Size, Size), FRotator::ZeroRotator, RFEParts::Skin(bShell ? TEXT("M_JadeGlow") : TEXT("M_AcidSac")));
		// A gob, not a ball: smaller lumps trail behind it on a string.
		if (!bShell) { for (int32 i = 1; i < 4; ++i) { RFEParts::Add(S, S->RootComponent, ERFEShape::Sphere, FVector(-Size * 0.75f * i, FMath::FRandRange(-4.f, 4.f), FMath::FRandRange(-4.f, 4.f)), FVector(Size * 0.8f, Size * 0.6f, Size * 0.6f) * (1.f - 0.24f * i), FRotator(FMath::FRand() * 60.f, 0, 0), RFEParts::Skin(TEXT("M_AcidSac"))); } }
		break;
	}
	}
	return S;
}

void ARFEShot::Land(const FHitResult& Hit, AActor* Person)
{
	const URFETuning& T = URFETuning::Get();
	const bool bAcid = Kind == ERFEShot::Spray || Kind == ERFEShot::Lob;
	const FVector At = Hit.ImpactPoint;
	float People = 0.f, Wall = 0.f;
	switch (Kind)
	{
	case ERFEShot::Spray: People = T.SprayDamage; Wall = T.AcidHit; break;
	case ERFEShot::Lob: People = T.LobDamage; Wall = T.AcidHit; break;
	case ERFEShot::Needle: People = T.NeedleDamage; Wall = T.HusherHit / 4.f; break;
	case ERFEShot::Bolt: People = T.BoltDamage; Wall = T.BoltHit; break;
	default: Wall = T.AnchorShell; break;
	}
	if (Person && People > 0.f) { Siege->Hurt(Person, People, Source); }
	const int32 Side = Person ? 0 : Siege->GetMap()->WallAt(At);
	if (Side != 0) { Siege->GetMap()->Site(Side)->Hit(Wall, At); }
	else if (!Person) { Siege->HitOutworks(At, Wall * URFETuning::Get().RaidScale * 0.5f); }
	ARFEFx* Fx = ARFEFx::Get(this);
	if (Kind == ERFEShot::Shell)
	{
		Siege->Blast(At, 320.f, T.BlastDamage, Source);
		ARFEFx::Play(this, TEXT("S_Blast"), At, 1.f, FMath::FRandRange(0.92f, 1.06f));
		if (Fx)
		{
			Fx->Flash(At + FVector(0, 0, 60), RFEColor::Jade(), 90000.f, 0.35f);
			Fx->Mark(At, Hit.ImpactNormal, 230.f, ERFEMark::Blast, 90.f);
			for (int32 i = 0; i < 14; ++i)
			{
				const FVector D = (Hit.ImpactNormal + FMath::VRand()).GetSafeNormal();
				Fx->Fire(At + D * 20.f, D * FMath::FRandRange(200.f, 620.f), 60.f, 210.f, 0.45f, 2.f);
				Fx->Smoke(At + D * 40.f, D * 190.f + FVector(0, 0, 170), 70.f, 380.f, FMath::FRandRange(1.2f, 2.4f), RFEColor::Salt() * 0.6f, 0.5f);
				Fx->Chip(At, D * 700.f + FVector(0, 0, 260), FMath::FRandRange(5.f, 18.f), 1.3f, RFEColor::Salt() * 0.6f);
			}
		}
	}
	else if (bAcid)
	{
		ARFEFx::Play(this, TEXT("S_Splash"), At, 0.9f, FMath::FRandRange(0.9f, 1.1f));
		if (Fx)
		{
			for (int32 i = 0; i < 12; ++i) { Fx->Spark(At, (Hit.ImpactNormal + FMath::VRand()).GetSafeNormal() * FMath::FRandRange(120.f, 420.f), 2.2f, FMath::FRandRange(0.3f, 0.7f), RFEColor::Acid(), 3.f, 900.f); }
			Fx->Smoke(At, FVector(0, 0, 90), 40.f, 170.f, 1.1f, FLinearColor(0.45f, 0.5f, 0.25f), 0.35f);
			if (!Person) { Fx->Mark(At, Hit.ImpactNormal, Kind == ERFEShot::Lob ? 120.f : 62.f, ERFEMark::Acid, 30.f); }
		}
		// Only level ground outside the bunkers holds a pool.
		if (Side == 0) { Siege->Pool(Person ? Person->GetActorLocation() - FVector(0, 0, 60) : At); }
	}
	else
	{
		const FLinearColor C = Kind == ERFEShot::Bolt ? RFEColor::Jade() : RFEColor::Coral();
		ARFEFx::Play(this, Kind == ERFEShot::Bolt ? TEXT("S_BoltHit") : TEXT("S_SpikeHit"), At, 0.8f, FMath::FRandRange(0.9f, 1.1f));
		if (Fx)
		{
			Fx->Impact(At, Hit.ImpactNormal, C, 4);
			if (!Person) { Fx->Mark(At, Hit.ImpactNormal, 16.f, ERFEMark::Shot); }
			if (Kind == ERFEShot::Bolt) { Fx->Flash(At + Hit.ImpactNormal * 20.f, C, 6000.f, 0.12f); }
		}
	}
	Destroy();
}

void ARFEShot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Siege) { return; }
	Age += DeltaSeconds;
	const FVector From = GetActorLocation();
	const FVector To = From + Velocity * DeltaSeconds - FVector(0, 0, 0.5f * Gravity * DeltaSeconds * DeltaSeconds);
	Velocity.Z -= Gravity * DeltaSeconds;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFEShotFly), false, this);
	bool bHit = false;
	while (GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_RFEWeapon, Params))
	{
		// Enemies never thin their own ranks.
		if (Hit.GetActor() && Hit.GetActor()->IsA<ARFETarget>()) { Params.AddIgnoredActor(Hit.GetActor()); continue; }
		bHit = true;
		break;
	}
	AActor* Person = bHit ? Cast<ARFESoldier>(Hit.GetActor()) : nullptr;
	const FVector End = bHit ? Hit.ImpactPoint : To;
	if (!Person && Kind != ERFEShot::Shell)
	{
		// Soldiers have no collision of their own, so a shot asks them directly. A fat glob also catches the player's side.
		const float Reach = Gravity > 0.f ? 58.f : 34.f;
		if (AActor* Near = Siege->PersonAlong(From, End, Reach, Gravity > 0.f)) { Person = Near; Hit.ImpactPoint = Near->GetActorLocation(); Hit.ImpactNormal = -Velocity.GetSafeNormal(); bHit = true; }
	}
	if (bHit) { Land(Hit, Person); return; }
	SetActorLocationAndRotation(To, Velocity.Rotation());

	const ARFESoldier* Me = Siege->Player();
	const float Gap = Me ? FVector::DistSquared(To, Me->GetPawnViewLocation()) : 1.e12f;
	if (ARFEFx* Fx = ARFEFx::Get(this); Fx && Gap > FMath::Square(420.f))
	{
		Trail += DeltaSeconds;
		if (Kind == ERFEShot::Needle) { Fx->Streak(From - Velocity * 0.015f, To, 1.8f, 0.10f, RFEColor::Coral(), 3.f); }
		else if (Kind == ERFEShot::Bolt) { Fx->Spark(To, Velocity * 0.05f, 4.f, 0.16f, RFEColor::Jade(), 5.f, 0.f); }
		else if (Trail > 0.03f)
		{
			Trail = 0.f;
			if (Kind == ERFEShot::Shell) { Fx->Smoke(To, FVector(0, 0, 20), 26.f, 120.f, 1.1f, FLinearColor(0.20f, 0.42f, 0.34f), 0.4f); Fx->Spark(To, FMath::VRand() * 80.f, 5.f, 0.4f, RFEColor::Jade(), 5.f); }
			else { Fx->Spark(To, Velocity * 0.2f + FMath::VRand() * 60.f, 2.2f, 0.4f, RFEColor::Acid(), 3.f, 900.f); }
		}
	}
	if (!bPassed && Gap < FMath::Square(280.f)) { bPassed = true; ARFEFx::Play(this, TEXT("S_SpikePass"), To, 0.7f, Gravity > 0.f ? 0.7f : 1.f); }
	if (Age > 8.f || To.Z < -900.f) { Destroy(); }
}

// Shared behaviour

const TCHAR* ARFEFoe::Name(ERFEFoe InKind)
{
	static const TCHAR* Names[] = { TEXT("Skirl"), TEXT("Weeper"), TEXT("Spitter"), TEXT("Borer"), TEXT("Husher"), TEXT("Shrike"), TEXT("Sliver"), TEXT("Nest"), TEXT("Glut"), TEXT("Strider"), TEXT("Anchor"), TEXT("Skiff") };
	return Names[static_cast<int32>(InKind)];
}

void ARFEFoe::Deploy(ARFESiege* InSiege, int32 InSide, ARFEBurrow* InBurrow, const FVector& At, float InDelay)
{
	Siege = InSiege;
	Side = InSide;
	Burrow = InBurrow;
	StartAt = At;
	Delay = InDelay;
	Strikes = 0;
	SetDormant(false);
	SetActorRotation(((InSiege->GetMap()->Center(InSide) - At) * FVector(1, 1, 0)).Rotation());
	Restart();
}

void ARFEFoe::OnArrived()
{
	Raid = nullptr;
	RaidLook = FMath::FRand();
	Prey = nullptr;
	DropSlot();
	Drift = Spot = FVector::ZeroVector;
	Look = FMath::FRand() * 0.2f;
	Unseen = Notice = Bored = Clock = Run = Moved = Lift = FallSpeed = 0.f;
	Rest = FMath::FRandRange(0.5f, 1.5f);
	Stride = FMath::FRand();
}

void ARFEFoe::OnBroken()
{
	Raid = nullptr;
	DropSlot();
	Prey = nullptr;
	if (Siege) { Siege->NoteBroken(*this); }
}

void ARFEFoe::DropSlot()
{
	if (Slot != INDEX_NONE && Siege) { Siege->FreeSlot(Slot, this); }
	Slot = INDEX_NONE;
}

void ARFEFoe::TickUp(float DeltaSeconds)
{
	if (!Siege) { return; }
	const FVector Before = GetActorLocation();
	if (!TickRaid(DeltaSeconds)) { Fight(DeltaSeconds); }
	Moved = FVector::Dist2D(Before, GetActorLocation()) / FMath::Max(DeltaSeconds, 1.e-4f);
	// A spot it cannot get to is no spot. Pick another.
	Stall = Moved < 25.f && !Spot.IsZero() ? Stall + DeltaSeconds : 0.f;
	if (Stall > 0.8f) { Stall = 0.f; Spot = FVector::ZeroVector; }
}

bool ARFEFoe::Sees(const AActor* Person) const
{
	if (!Person) { return false; }
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RFESees), false, this);
	FHitResult Hit;
	const FVector Eye = EyeAt();
	for (const FVector& Point : { Siege->ChestOf(Person), Siege->HeadOf(Person) })
	{
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, Eye, Point, Static, Params)) { return true; }
	}
	return false;
}

ARFESite* ARFEFoe::Quarry()
{
	ARFESite* Mine = Siege->GetMap()->Site(Side);
	if (Mine->IsStanding()) { return Mine; }
	ARFESite* Other = Siege->GetMap()->Site(-Side);
	if (!Other->IsStanding()) { return nullptr; }
	DropSlot();
	Side = -Side;
	return Other;
}

void ARFEFoe::Hunt(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	ARFESoldier* Me = Siege->Player();
	const bool bOut = Me && Siege->InOpen(Me);
	Bored = FMath::Max(0.f, Bored - DeltaSeconds);
	Look -= DeltaSeconds;
	const bool bLook = Look <= 0.f;
	if (bLook) { Look = 0.2f; }

	if (Prey && !Siege->InOpen(Prey)) { Prey = nullptr; Bored = 0.f; }
	if (Prey)
	{
		// Out of sight for long enough, and it goes back to the walls.
		if (bLook) { Unseen = Sees(Prey) ? 0.f : Unseen + 0.2f; }
		if (Unseen >= T.LoseSightTime) { Prey = nullptr; Bored = 2.5f; Notice = 0.f; }
		return;
	}
	if (!bLook) { return; }
	const FVector At = GetActorLocation();
	if (bOut && Bored <= 0.f && FVector::Dist2D(At, Me->GetActorLocation()) < T.NoticeRange && Siege->Chasing(Me) < T.MaxChasers && Sees(Me))
	{
		Notice += 0.2f;
		if (Notice >= T.NoticeTime) { Prey = Me; Unseen = Notice = 0.f; DropSlot(); }
		return;
	}
	Notice = 0.f;
	// Soldiers caught in the open are fair game too, two at a time.
	for (ARFETrooper* Man : Siege->GetSquad())
	{
		if (Siege->InOpen(Man) && FVector::DistSquared2D(At, Man->GetActorLocation()) < FMath::Square(1300.f) && Siege->Chasing(Man) < 2 && Sees(Man))
		{
			Prey = Man;
			Unseen = 0.f;
			DropSlot();
			return;
		}
	}
}

bool ARFEFoe::TickRaid(float DeltaSeconds)
{
	if (RaidHit() <= 0.f) { return false; }
	const URFETuning& T = URFETuning::Get();
	RaidLook -= DeltaSeconds;
	if (!Raid)
	{
		if (RaidLook > 0.f || Prey || !IsCalm()) { return false; }
		RaidLook = FMath::FRandRange(0.6f, 1.1f);
		ARFEOutwork* W = Siege->RaidNear(GetActorLocation(), 2300.f);
		if (!W || Siege->Raiding(W) >= W->Most() || FMath::FRand() > W->Pull()) { return false; }
		Raid = W;
		RaidAge = 0.f;
		RaidClock = RaidStuck = 0.f;
		DropSlot();
	}
	// A person in reach is still worth more than a gun.
	Hunt(DeltaSeconds);
	// It holds them up. It does not hold them for good.
	const bool bBored = (RaidAge += DeltaSeconds) > Raid->Patience();
	if (Prey || bBored || !Raid->IsTarget() || RaidStuck > 2.5f) { Raid = nullptr; RaidLook = bBored ? 40.f : 6.f; Spot = FVector::ZeroVector; return false; }
	const FVector To = Raid->GetActorLocation();
	const float Gap = FVector::Dist2D(GetActorLocation(), To) - Raid->Reach - Radius * 0.6f;
	if (Gap > RaidRange())
	{
		RaidClock = 0.f;
		RaidStuck = Moved < 25.f ? RaidStuck + DeltaSeconds : 0.f;
		Walk(To, RaidSpeed(), DeltaSeconds);
		RaidPose(DeltaSeconds, 0.f);
		return true;
	}
	RaidStuck = 0.f;
	Face(To, DeltaSeconds);
	RaidClock += DeltaSeconds;
	if (RaidClock >= 2.f)
	{
		RaidClock = 0.f;
		++Strikes;
		const FVector At = To + ((GetActorLocation() - To) * FVector(1, 1, 0)).GetSafeNormal() * Raid->Reach * 0.8f + FVector(0, 0, 110);
		if (RaidRange() > 100.f)
		{
			ARFEFx::Play(this, TEXT("S_Bolt"), EyeAt(), 0.9f);
			if (ARFEFx* Fx = ARFEFx::Get(this)) { Fx->Streak(EyeAt(), At, 5.f, 0.12f, RFEColor::Jade(), 9.f); Fx->Flash(At, RFEColor::Jade(), 9000.f, 0.12f); }
		}
		else { ARFEFx::Play(this, TEXT("S_Claw"), At, 0.8f, FMath::FRandRange(0.85f, 1.15f)); }
		Raid->Hit(RaidHit() * T.RaidScale, At);
	}
	RaidPose(DeltaSeconds, RaidClock > 1.4f ? 1.f : RaidClock < 0.15f ? -0.5f : 0.f);
	return true;
}

float ARFEFoe::Walk(const FVector& Toward, float Speed, float DeltaSeconds, bool bTurn)
{
	const FRFENav& Ways = Siege->GetMap()->Ways();
	// Rain makes the living ones bold.
	if (!IsMachine(Kind) && Siege->GetWeather()) { Speed *= 1.f + 0.12f * Siege->GetWeather()->GetRain(); }
	const FVector At = GetActorLocation();
	const FVector To = (Toward - At) * FVector(1, 1, 0);
	const float Left = To.Size();
	FVector Dir = To.GetSafeNormal();
	const FVector Push = Siege->Crowding(*this);
	if (Left > 1.f || !Push.IsNearlyZero()) { Dir = (Dir + Push).GetClampedToMaxSize(1.f); }
	const FVector Step = Dir * FMath::Min(Speed * DeltaSeconds, FMath::Max(Left, Speed * DeltaSeconds * 0.5f));
	FVector Next = At + Step;
	const int32 Node = Ways.NodeAt(At);
	const bool bSalt = Node != INDEX_NONE && !Ways.IsDeck(Node) && !Ways.IsTrench(Node);
	if (bSalt && At.Z < 100.f && !Ways.IsOpen(Next) && Ways.IsOpen(At))
	{
		// Slide along whatever is in the way.
		const FVector AlongX(At.X + Step.X, At.Y, At.Z), AlongY(At.X, At.Y + Step.Y, At.Z);
		Next = Ways.IsOpen(AlongX) && FMath::Abs(Step.X) > 0.1f ? AlongX : Ways.IsOpen(AlongY) ? AlongY : At;
		// The foot of a ramp and the trench mouth are not open salt, but they are ways.
		const int32 Then = Ways.NodeAt(At + Dir * 120.f);
		if (Then != INDEX_NONE && (Ways.IsDeck(Then) || Ways.IsTrench(Then))) { Next = At + Step; }
	}
	// Never inside a bunker, whatever pushed it there.
	if (Siege->GetMap()->WallAt(Next, 20.f) != 0 && Siege->GetMap()->WallAt(At, 20.f) == 0) { Next = At; }
	// The wet ones leave a trail that shines when the light catches it.
	if (const float Wide = Kind == ERFEFoe::Glut ? 210.f : Kind == ERFEFoe::Borer || Kind == ERFEFoe::Weeper ? 58.f : Kind == ERFEFoe::Sliver ? 36.f : 0.f; Wide > 0.f && bSalt && At.Z < 30.f)
	{
		Smeared += (Next - At).Size2D();
		if (Smeared > Wide * 1.3f)
		{
			Smeared = 0.f;
			if (ARFEFx* Fx = ARFEFx::Get(this)) { Fx->Print(FVector(At.X, At.Y, 0.f), (Next - At).Rotation().Yaw, Wide, ERFEMark::Trail); }
		}
	}
	// Reads the ground a stride ahead, so it climbs onto cover instead of popping up when it arrives.
	float Floor = FMath::Max(GroundZ(Next), Left > 60.f ? GroundZ(Next + To.GetSafeNormal() * FMath::Min(170.f, Left)) : -1000.f);
	// Lids over the trench have gaps that feet step across.
	if (bSalt && Floor < 0.f && !(Toward.Z < -30.f)) { Floor = 0.f; }
	Next.Z = At.Z + FMath::Clamp(FMath::FInterpTo(At.Z, Floor, DeltaSeconds, 18.f) - At.Z, -640.f * DeltaSeconds, 560.f * DeltaSeconds);
	SetActorLocation(Next);
	if (bTurn && Left > 5.f) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), To.Rotation(), DeltaSeconds, 9.f)); }
	return Left;
}

bool ARFEFoe::Travel(const FRFEField& Field, float Speed, float DeltaSeconds)
{
	FVector Next;
	if (!Siege->GetMap()->Ways().Ahead(Field, GetActorLocation(), Next)) { return false; }
	Walk(Next, Speed, DeltaSeconds);
	return true;
}

bool ARFEFoe::TakeSlot(ARFESite& Site, float Speed, float DeltaSeconds)
{
	const FVector At = GetActorLocation();
	const float Gap = FVector::Dist2D(At, Site.GetActorLocation());
	if (Slot == INDEX_NONE && Gap < 1500.f) { Slot = Siege->TakeSlot(Site.GetSide(), At, this); }
	if (Slot == INDEX_NONE)
	{
		// The wall is full. Prowl a ring behind the first rank until someone falls.
		if (Gap > 1050.f) { Travel(Siege->WallField(Site.GetSide()), Speed, DeltaSeconds); return false; }
		if (Spot.IsZero() || FVector::Dist2D(At, Spot) < 90.f) { Spot = Siege->RingSpot(Site.GetSide(), At, 820.f); }
		Walk(Spot, Speed * 0.5f, DeltaSeconds);
		return false;
	}
	const FVector Goal = Siege->SlotAt(Slot);
	const float Left = FVector::Dist2D(At, Goal);
	if (Left < 34.f) { return true; }
	if (Left > 700.f && Travel(Siege->WallField(Site.GetSide()), Speed, DeltaSeconds)) { return false; }
	Walk(Goal, Speed, DeltaSeconds);
	return false;
}

/** Both bunkers are down. Come in and circle the wreck. */
void ARFEFoe::Prowl(float Speed, float DeltaSeconds)
{
	const FVector At = GetActorLocation();
	if (FVector::Dist2D(At, Siege->GetMap()->Center(Side)) > 1300.f && Travel(Siege->WallField(Side), Speed, DeltaSeconds)) { return; }
	if (Spot.IsZero() || FVector::Dist2D(At, Spot) < 90.f) { Spot = Siege->RingSpot(Side, At, 700.f); }
	Walk(Spot, Speed, DeltaSeconds);
}

void ARFEFoe::Face(const FVector& At, float DeltaSeconds, float Rate)
{
	const FVector To = (At - GetActorLocation()) * FVector(1, 1, 0);
	if (!To.IsNearlyZero()) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), To.Rotation(), DeltaSeconds, Rate)); }
}

void ARFEFoe::Fly(const FVector& Toward, float Speed, float DeltaSeconds)
{
	const FVector At = GetActorLocation();
	Look -= DeltaSeconds;
	if (Look <= 0.f)
	{
		Look = 0.15f;
		FHitResult Hit;
		const FVector Ahead = At + Drift * 0.7f;
		Lift = GetWorld()->LineTraceSingleByObjectType(Hit, FVector(Ahead.X, Ahead.Y, 4000.f), FVector(Ahead.X, Ahead.Y, -100.f), FCollisionObjectQueryParams(ECC_WorldStatic)) ? static_cast<float>(Hit.ImpactPoint.Z) + 330.f : 330.f;
	}
	FVector Goal = Toward;
	Goal.Z = FMath::Max(Goal.Z, static_cast<double>(Lift));
	Drift = FMath::VInterpTo(Drift, (Goal - At).Size() < Speed ? (Goal - At) : (Goal - At).GetSafeNormal() * Speed, DeltaSeconds, 1.6f);
	SetActorLocation(At + Drift * DeltaSeconds);
}

void ARFEFoe::Fall(float DeltaSeconds, float RestAt)
{
	const FVector At = GetActorLocation();
	if (Depth > 0.f) { return; }
	FHitResult Hit;
	const float Floor = (GetWorld()->LineTraceSingleByObjectType(Hit, At, At - FVector(0, 0, 4000), FCollisionObjectQueryParams(ECC_WorldStatic)) ? static_cast<float>(Hit.ImpactPoint.Z) : 0.f) + RestAt;
	if (At.Z <= Floor + 1.f) { return; }
	FallSpeed += 1300.f * DeltaSeconds;
	const float Z = FMath::Max(Floor, static_cast<float>(At.Z) - FallSpeed * DeltaSeconds);
	SetActorLocation(FVector(At.X + Drift.X * DeltaSeconds * 0.6f, At.Y + Drift.Y * DeltaSeconds * 0.6f, Z));
	if (Z <= Floor)
	{
		ARFEFx::Play(this, TEXT("S_Crack"), At, 1.f, 0.7f);
		if (ARFEFx* Fx = ARFEFx::Get(this)) { for (int32 i = 0; i < 10; ++i) { const FVector D = FRotator(0, i * 36.f, 0).Vector(); Fx->Smoke(FVector(At.X, At.Y, Floor) + D * 60.f, D * 260.f + FVector(0, 0, 60), 60.f, 280.f, 1.6f, RFEColor::Salt(), 0.4f); } }
	}
}

FVector ARFEFoe::WallPoint(const ARFESite& Site, float Low, float High) const
{
	const FVector C = Site.GetActorLocation(), D = GetActorLocation() - C;
	// Whichever wall faces this enemy, at a random place along it.
	const float Z = FMath::FRandRange(Low, High);
	if (FMath::Abs(D.X) / 330.f >= FMath::Abs(D.Y) / 410.f) { return C + FVector(FMath::Sign(D.X) * 290.f, FMath::FRandRange(-300.f, 300.f), Z); }
	return C + FVector(FMath::FRandRange(-220.f, 220.f), FMath::Sign(D.Y) * 370.f, Z);
}

// Skirl

float ARFEHuntSkirl::MaxHealth() const { return URFETuning::Get().SkirlHealth; }

void ARFEHuntSkirl::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Skirl;
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_SkirlBody"), FVector(0, 0, 78)));
	for (int32 i = 0; i < 4; ++i)
	{
		const float Front = i < 2 ? 1.f : -1.f, Out = i % 2 ? 1.f : -1.f;
		FRFELegs::FLeg L;
		L.Hip = FVector(Front > 0.f ? 34.f : -26.f, Out * 17.f, 80.f);
		L.Rest = FVector(Front > 0.f ? 82.f : -72.f, Out * 92.f, 0.f);
		L.Phase = (i == 0 || i == 3) ? 0.f : 0.5f;
		L.Thigh = RFEParts::Asset(this, Figure, TEXT("SM_SkirlThigh"), FVector::ZeroVector);
		L.Shin = RFEParts::Asset(this, Figure, TEXT("SM_SkirlShin"), FVector::ZeroVector);
		Shells.Add(L.Thigh);
		Shells.Add(L.Shin);
		Limbs.Legs.Add(L);
	}
	BuildSail(FVector(-10, 0, 96), 172.f);
	BuildHitVolumes(FVector(62, 24, 24), FVector(4, 0, 76), 15.f, FVector(-8, 0, 103));
	SetDormant(true);
}

void ARFEHuntSkirl::OnArrived()
{
	Super::OnArrived();
	Open = Reared = 0.f;
	Leap = -1.f;
}

void ARFEHuntSkirl::PoseUnder(float DeltaSeconds, float Alpha)
{
	Open = FMath::FInterpTo(Open, 0.f, DeltaSeconds, 8.f);
	SetSail(Open);
	Stride += DeltaSeconds * 1.6f;
	if (Phase == EPhase::Broken)
	{
		Figure->SetRelativeLocationAndRotation(FVector(0, 0, -46.f * (1.f - Alpha)), FRotator(-6.f * (1.f - Alpha), 0, 24.f * (1.f - Alpha)));
		Limbs.Pose(Stride, 0.f, (1.f - Alpha) * 0.8f, Figure->GetRelativeLocation().Z);
		return;
	}
	const float Steep = 1.f - FMath::Square(Alpha);
	Figure->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(62.f * Steep, 0, 0));
	Limbs.Pose(Stride, 22.f, FMath::Clamp(Steep * 1.4f, 0.f, 1.f), 0.f);
}

void ARFEHuntSkirl::PoseUp(float DeltaSeconds, float SailTo, float Rear)
{
	Run = FMath::FInterpTo(Run, FMath::Clamp(Moved / 600.f, 0.f, 1.f), DeltaSeconds, 8.f);
	Open = FMath::FInterpTo(Open, SailTo, DeltaSeconds, 9.f);
	Reared = FMath::FInterpTo(Reared, Rear, DeltaSeconds, 11.f);
	SetSail(Open);
	Stride += DeltaSeconds * FMath::Lerp(0.25f, 3.3f, Run);
	const float Beat = Stride * 4.f * PI;
	Figure->SetRelativeLocationAndRotation(FVector(-16.f * Reared, 0, FMath::Lerp(2.f * FMath::Sin(Stride * 2.f), 5.f * FMath::Sin(Beat) - 6.f, Run) + 14.f * Reared),
		FRotator(FMath::Lerp(4.f * Open, -5.f + 2.f * FMath::Cos(Beat), Run) + 24.f * Reared, 0, 2.5f * Run * FMath::Sin(Beat * 0.5f)));
	Limbs.Pose(Stride, FMath::Lerp(3.f, 58.f, Run), 0.f, Figure->GetRelativeLocation().Z);
}

void ARFEHuntSkirl::Fight(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	if (Leap >= 0.f)
	{
		// In the air. It goes where it aimed, so a step aside beats it.
		Leap += DeltaSeconds;
		FVector At = GetActorLocation() + LeapVelocity * DeltaSeconds;
		LeapVelocity.Z -= 1500.f * DeltaSeconds;
		const FRFENav& Ways = Siege->GetMap()->Ways();
		if (Siege->GetMap()->WallAt(At, 25.f) != 0 || (At.Z < 60.f && At.Z > -30.f && !Ways.IsOpen(At) && Ways.IsOpen(GetActorLocation())))
		{
			LeapVelocity.X = LeapVelocity.Y = 0.f;
			At.X = GetActorLocation().X;
			At.Y = GetActorLocation().Y;
		}
		const float Floor = FMath::Max(GroundZ(At), At.Z > -30.f && Ways.IsOpen(At) ? 0.f : -1000.f);
		const bool bDown = Leap > 0.12f && At.Z <= Floor;
		At.Z = FMath::Max(At.Z, static_cast<double>(Floor));
		SetActorLocation(At);
		if (!bBit && Prey && Siege->InOpen(Prey) && FVector::Dist(At + FVector(0, 0, 70), Siege->ChestOf(Prey)) < 118.f)
		{
			bBit = true;
			++Strikes;
			Siege->Hurt(Prey, T.LeapDamage, At);
			ARFEFx::Play(this, TEXT("S_Claw"), At, 1.f);
		}
		if (bDown || Leap > 1.2f) { Leap = -1.f; Rest = FMath::FRandRange(0.7f, 1.2f); }
		PoseUp(DeltaSeconds, 1.f, 0.4f);
		return;
	}
	if (Clock <= 0.f) { Hunt(DeltaSeconds); }
	if (Prey)
	{
		const FVector At = GetActorLocation(), Feet = Siege->FeetOf(Prey);
		const float Gap = FVector::Dist2D(At, Feet);
		if (Clock > 0.f)
		{
			Clock += DeltaSeconds;
			Face(Feet, DeltaSeconds, 14.f);
			if (Clock > 0.45f)
			{
				Clock = 0.f;
				const float Air = FMath::Clamp(Gap / 900.f, 0.2f, 0.42f);
				const FVector Aim = Feet + Prey->GetVelocity() * Air * 0.7f;
				LeapVelocity = (Aim - At) * FVector(1, 1, 0) / Air + FVector(0, 0, 0.5f * 1500.f * Air + (Feet.Z - At.Z) / Air);
				LeapVelocity = LeapVelocity.GetClampedToMaxSize(1300.f);
				Leap = 0.f;
				bBit = false;
			}
			PoseUp(DeltaSeconds, 1.f, 1.f);
			return;
		}
		if (Gap < 330.f && Rest <= 0.f && FMath::Abs(Feet.Z - At.Z) < 170.f && Sees(Prey))
		{
			Clock = 0.001f;
			ARFEFx::Play(this, TEXT("S_Leap"), At, 0.9f, FMath::FRandRange(0.9f, 1.15f));
			return;
		}
		// Close in along the ways, then straight at them.
		if (Gap > 240.f || FMath::Abs(Feet.Z - At.Z) > 120.f)
		{
			const bool bStraight = Gap < 600.f && FMath::Abs(Feet.Z - At.Z) < 60.f && Unseen <= 0.f;
			if (bStraight || !Travel(Siege->FieldTo(Prey), T.SkirlSpeed, DeltaSeconds)) { Walk(Feet, T.SkirlSpeed, DeltaSeconds); }
			Dust(DeltaSeconds, 12.f, 140.f);
		}
		else { Face(Feet, DeltaSeconds); Walk(At, 200.f, DeltaSeconds, false); }
		PoseUp(DeltaSeconds, Gap < 700.f ? 0.8f : 0.3f, 0.f);
		return;
	}
	if (ARFESite* Site = Quarry())
	{
		if (!TakeSlot(*Site, T.SkirlSpeed, DeltaSeconds))
		{
			Clock = 0.f;
			Dust(DeltaSeconds, 12.f, 140.f);
			PoseUp(DeltaSeconds, 0.3f, 0.f);
			return;
		}
		Face(Site->GetActorLocation() + FVector(0, FMath::Clamp(GetActorLocation().Y - Site->GetActorLocation().Y, -330.0, 330.0), 0), DeltaSeconds);
		Clock += DeltaSeconds;
		// Two seconds a blow, the last half second of it drawn back with the sail up.
		if (Clock >= 2.f)
		{
			Clock = 0.001f;
			++Strikes;
			const FVector At = GetActorLocation() + GetActorForwardVector() * 100.f + FVector(0, 0, 100);
			Site->Hit(T.SkirlClaw, At);
			ARFEFx::Play(this, TEXT("S_Claw"), At, 0.7f, FMath::FRandRange(0.85f, 1.2f));
			if (ARFEFx* Fx = ARFEFx::Get(this)) { for (int32 i = 0; i < 4; ++i) { Fx->Spark(At, FMath::VRand() * 260.f - GetActorForwardVector() * 160.f, 1.f, 0.3f, RFEColor::Amber(), 7.f); } }
		}
		const float Strike = Clock > 1.4f ? 1.f : Clock < 0.15f ? -0.5f : 0.f;
		PoseUp(DeltaSeconds, Clock > 1.3f ? 1.f : 0.15f, Strike);
		return;
	}
	Prowl(T.SkirlSpeed * 0.6f, DeltaSeconds);
	PoseUp(DeltaSeconds, 0.6f, 0.f);
}

float ARFEHuntSkirl::RaidHit() const { return URFETuning::Get().SkirlClaw; }
float ARFEHuntSkirl::RaidSpeed() const { return URFETuning::Get().SkirlSpeed; }
float ARFEWeeper::RaidHit() const { return URFETuning::Get().AcidHit * 0.7f; }
float ARFEWeeper::RaidSpeed() const { return URFETuning::Get().WeeperSpeed; }
float ARFEBorer::RaidHit() const { return URFETuning::Get().BorerPulse * 0.5f; }
float ARFEBorer::RaidSpeed() const { return URFETuning::Get().BorerSpeed; }

// Weeper

float ARFEWeeper::MaxHealth() const { return URFETuning::Get().WeeperHealth; }
FVector ARFEWeeper::Mouth() const { return Figure->GetComponentTransform().TransformPosition(FVector(112, 0, 124)); }

void ARFEWeeper::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Weeper;
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_WeeperBody"), FVector(0, 0, 86)));
	Sac = RFEParts::Asset(this, Figure, TEXT("SM_WeeperSac"), FVector(-14, 0, 98));
	for (int32 i = 0; i < 4; ++i)
	{
		const float Front = i < 2 ? 1.f : -1.f, Out = i % 2 ? 1.f : -1.f;
		FRFELegs::FLeg L;
		L.Hip = FVector(Front > 0.f ? 26.f : -28.f, Out * 17.f, 86.f);
		L.Rest = FVector(Front > 0.f ? 66.f : -70.f, Out * 78.f, 0.f);
		L.Phase = (i == 0 || i == 3) ? 0.f : 0.5f;
		L.Thigh = RFEParts::Asset(this, Figure, TEXT("SM_SkirlThigh"), FVector::ZeroVector);
		L.Shin = RFEParts::Asset(this, Figure, TEXT("SM_SkirlShin"), FVector::ZeroVector);
		Shells.Add(L.Thigh);
		Shells.Add(L.Shin);
		Limbs.Legs.Add(L);
	}
	BuildHitVolumes(FVector(56, 26, 26), FVector(6, 0, 88), 30.f, FVector(-14, 0, 124));
	SetDormant(true);
}

void ARFEWeeper::PoseUnder(float DeltaSeconds, float Alpha)
{
	Stride += DeltaSeconds * 1.6f;
	Swell = FMath::FInterpTo(Swell, Phase == EPhase::Broken ? -0.75f : 0.f, DeltaSeconds, 9.f);
	Sac->SetRelativeScale3D(FVector(1.f + Swell * 0.4f, 1.f + Swell * 0.4f, 1.f + Swell * 0.55f));
	const float Steep = 1.f - FMath::Square(Alpha);
	const bool bBroken = Phase == EPhase::Broken;
	Figure->SetRelativeLocationAndRotation(FVector(0, 0, bBroken ? -54.f * (1.f - Alpha) : 0.f), FRotator(bBroken ? -10.f * (1.f - Alpha) : 60.f * Steep, 0, bBroken ? -28.f * (1.f - Alpha) : 0.f));
	Limbs.Pose(Stride, bBroken ? 0.f : 20.f, bBroken ? (1.f - Alpha) * 0.8f : FMath::Clamp(Steep * 1.4f, 0.f, 1.f), Figure->GetRelativeLocation().Z);
}

void ARFEWeeper::PoseUp(float DeltaSeconds, bool)
{
	Run = FMath::FInterpTo(Run, FMath::Clamp(Moved / 480.f, 0.f, 1.f), DeltaSeconds, 8.f);
	Swell = FMath::FInterpTo(Swell, Clock > 0.f && Jets == 0 ? 1.f : 0.f, DeltaSeconds, Clock > 0.f ? 5.f : 9.f);
	Stride += DeltaSeconds * FMath::Lerp(0.2f, 2.9f, Run);
	const float Beat = Stride * 4.f * PI, Throb = 0.03f * FMath::Sin(GetWorld()->GetTimeSeconds() * 5.f);
	Sac->SetRelativeScale3D(FVector(1.f + 0.4f * Swell + Throb, 1.f + 0.4f * Swell + Throb, 1.f + 0.6f * Swell - Throb));
	Sac->SetCustomPrimitiveDataFloat(1, 0.35f + 0.9f * FMath::Max(0.f, Swell) + HitGlow);
	Figure->SetRelativeLocationAndRotation(FVector(0, 0, 4.f * FMath::Sin(Beat) * Run - 6.f * Swell), FRotator(8.f * Swell - 4.f * Run, 0, 3.f * Run * FMath::Sin(Beat * 0.5f)));
	Limbs.Pose(Stride, FMath::Lerp(3.f, 50.f, Run), 0.f, Figure->GetRelativeLocation().Z);
}

void ARFEWeeper::Fight(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	constexpr float Range = 1200.f;
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	if (Clock <= 0.f) { Hunt(DeltaSeconds); }
	ARFESite* Site = Prey ? nullptr : Quarry();
	const FVector At = GetActorLocation();
	const FVector Goal = Prey ? Siege->FeetOf(Prey) : Site ? Site->GetActorLocation() : At;
	const float Gap = FVector::Dist2D(At, Goal);
	if (Clock > 0.f)
	{
		Clock += DeltaSeconds;
		Face(Goal, DeltaSeconds, 10.f);
		// Swell, then one long squirt. Three globs at a person, one that counts at a wall.
		const int32 Want = Prey ? 3 : 1;
		if (Clock > 0.65f + Jets * 0.14f && Jets < Want)
		{
			++Jets;
			++Strikes;
			const float Flight = FMath::Clamp(Gap / 1500.f, 0.3f, 0.9f);
			const FVector Aim = Prey ? Siege->ChestOf(Prey) + Prey->GetVelocity() * Flight * 0.6f + FMath::VRand() * (18.f + 22.f * Jets) : Site ? WallPoint(*Site) : At + GetActorForwardVector() * 500.f;
			ARFEShot::Launch(*Siege, ERFEShot::Spray, Mouth(), Aim, Flight);
			if (Jets == 1) { ARFEFx::Play(this, TEXT("S_Spray"), Mouth(), 1.f, FMath::FRandRange(0.9f, 1.1f)); }
			if (ARFEFx* Fx = ARFEFx::Get(this)) { for (int32 i = 0; i < 7; ++i) { Fx->Spark(Mouth(), (Aim - At).GetSafeNormal() * FMath::FRandRange(400.f, 1100.f) + FMath::VRand() * 110.f, 1.8f, 0.4f, RFEColor::Acid(), 3.f, 900.f); } }
		}
		if (Clock > 1.25f) { Clock = 0.f; Jets = 0; Rest = FMath::FRandRange(1.6f, 2.4f); Spot = FVector::ZeroVector; }
		PoseUp(DeltaSeconds, false);
		return;
	}
	if (!Prey && !Site)
	{
		Prowl(T.WeeperSpeed * 0.6f, DeltaSeconds);
		PoseUp(DeltaSeconds, true);
		return;
	}
	const bool bClose = Gap < Range && FMath::Abs(Goal.Z - At.Z) < 260.f && (Prey ? Unseen <= 0.f : true);
	if (bClose && Rest <= 0.f && (Prey || Site))
	{
		Clock = 0.001f;
		Jets = 0;
		ARFEFx::Play(this, TEXT("S_SpikeWarn"), Mouth(), 0.7f, 0.7f);
	}
	else if (bClose)
	{
		// Between squirts it is never where it was.
		if (Spot.IsZero())
		{
			const FVector Across = FVector::CrossProduct((Goal - At).GetSafeNormal2D(), FVector::UpVector) * (FMath::RandBool() ? 1.f : -1.f);
			Spot = At + Across * FMath::FRandRange(380.f, 640.f) + (Goal - At).GetSafeNormal2D() * (Gap - Range * 0.75f);
			if (!Siege->GetMap()->Ways().IsOpen(Spot)) { Spot = At - Across * 400.f; }
		}
		if (FVector::Dist2D(At, Spot) > 70.f) { Walk(Spot, T.WeeperSpeed, DeltaSeconds); } else { Face(Goal, DeltaSeconds); }
		Dust(DeltaSeconds, 8.f, 120.f);
	}
	else
	{
		Spot = FVector::ZeroVector;
		if (Prey) { if (!Travel(Siege->FieldTo(Prey), T.WeeperSpeed, DeltaSeconds)) { Walk(Goal, T.WeeperSpeed, DeltaSeconds); } }
		else { Travel(Siege->WallField(Side), T.WeeperSpeed, DeltaSeconds); }
		Dust(DeltaSeconds, 10.f, 130.f);
	}
	PoseUp(DeltaSeconds, true);
}

// Spitter

float ARFELobber::MaxHealth() const { return URFETuning::Get().SpitterHealth; }

void ARFELobber::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Spitter;
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_Spitter"), FVector::ZeroVector));
	BuildSail(FVector(-6, 0, 208), 190.f);
	BuildHitVolumes(FVector(32, 32, 48), FVector(0, 0, 178), 26.f, FVector(0, 0, 220));
	SetDormant(true);
}

void ARFELobber::PoseUnder(float DeltaSeconds, float Alpha)
{
	SetSail(0.f);
	if (Phase == EPhase::Broken) { Figure->SetRelativeLocationAndRotation(FVector(0, 0, -20.f * (1.f - Alpha)), FRotator(0, 0, 78.f * FMath::Square(1.f - Alpha))); }
}

void ARFELobber::Fight(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	ARFESoldier* Me = Siege->Player();
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	Look -= DeltaSeconds;
	if (Clock <= 0.f && Look <= 0.f)
	{
		// Whoever stands in the open. Otherwise the wall.
		Look = 0.25f;
		Prey = Me && Siege->InOpen(Me) && FVector::Dist2D(Me->GetActorLocation(), GetActorLocation()) < 6500.f && Sees(Me) ? static_cast<AActor*>(Me) : Siege->NearestInOpen(GetActorLocation(), 4200.f);
	}
	ARFESite* Site = Quarry();
	const FVector Goal = Prey ? Siege->FeetOf(Prey) : Site ? Site->GetActorLocation() : GetActorLocation() + GetActorForwardVector() * 100.f;
	Face(Goal, DeltaSeconds, 4.f);
	if (Clock > 0.f)
	{
		Clock += DeltaSeconds;
		SetSail(FMath::Clamp(Clock / 0.6f, 0.f, 1.f));
		Figure->SetRelativeRotation(FRotator(-9.f * FMath::Min(1.f, Clock), 0, 0));
		// The last bunker can fall between the wind-up and the throw.
		if (!Prey && !Site) { Clock = 0.f; return; }
		if (Clock >= T.SpikeWindup + 0.25f)
		{
			++Strikes;
			const float Gap = FVector::Dist2D(GetActorLocation(), Goal);
			const float Flight = FMath::Clamp(0.9f + Gap / 4200.f, 1.f, 2.2f);
			const FVector Aim = Prey ? Goal + FVector(0, 0, 40) + Prey->GetVelocity() * Flight * 0.45f : WallPoint(*Site, 90.f, 260.f);
			ARFEShot::Launch(*Siege, ERFEShot::Lob, EyeAt(), Aim, Flight);
			ARFEFx::Play(this, TEXT("S_Lob"), EyeAt(), 1.f, FMath::FRandRange(0.92f, 1.08f));
			Clock = 0.f;
			Rest = FMath::FRandRange(T.SpikeRestMin, T.SpikeRestMax);
		}
		return;
	}
	SetSail(0.f);
	Stride += DeltaSeconds;
	Figure->SetRelativeRotation(FRotator(1.2f * FMath::Sin(Stride * 1.3f), 0, 0.8f * FMath::Cos(Stride * 0.9f)));
	if (Rest <= 0.f && (Prey || Site)) { Clock = 0.001f; ARFEFx::Play(this, TEXT("S_SpikeWarn"), EyeAt(), 0.9f, 0.85f); }
}

// Borer

float ARFEBorer::MaxHealth() const { return URFETuning::Get().BorerHealth; }

void ARFEBorer::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Borer;
	Radius = 105.f;
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_BorerBody"), FVector(0, 0, 62)));
	Cap = RFEParts::Asset(this, Figure, TEXT("SM_BorerHinge"), FVector(-30, 0, 100));
	Limbs.ThighLength = 74.f * 0.9f;
	Limbs.ShinLength = 118.f * 0.9f;
	Limbs.Lift = 0.5f;
	for (int32 i = 0; i < 6; ++i)
	{
		const float Out = i % 2 ? 1.f : -1.f, X = 46.f - (i / 2) * 52.f;
		FRFELegs::FLeg L;
		L.Hip = FVector(X, Out * 40.f, 58.f);
		L.Rest = FVector(X + 18.f - (i / 2) * 18.f, Out * 118.f, 0.f);
		L.Phase = ((i / 2) + i) % 2 ? 0.5f : 0.f;
		L.Thigh = RFEParts::Asset(this, Figure, TEXT("SM_SkirlThigh"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.9f, 1.3f, 1.3f));
		L.Shin = RFEParts::Asset(this, Figure, TEXT("SM_SkirlShin"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.9f, 1.4f, 1.4f));
		Shells.Add(L.Thigh);
		Shells.Add(L.Shin);
		Limbs.Legs.Add(L);
	}
	BuildHitVolumes(FVector(88, 46, 40), FVector(0, 0, 62), 24.f, FVector(-30, 0, 112));
	SetDormant(true);
}

void ARFEBorer::PoseUnder(float DeltaSeconds, float Alpha)
{
	Stride += DeltaSeconds;
	const bool bBroken = Phase == EPhase::Broken;
	const float Steep = 1.f - FMath::Square(Alpha);
	Figure->SetRelativeLocationAndRotation(FVector(0, 0, bBroken ? -30.f * (1.f - Alpha) : 0.f), FRotator(bBroken ? 0.f : 45.f * Steep, 0, bBroken ? 34.f * (1.f - Alpha) : 0.f));
	Limbs.Pose(Stride, bBroken ? 0.f : 14.f, bBroken ? (1.f - Alpha) * 0.7f : FMath::Clamp(Steep * 1.3f, 0.f, 1.f), Figure->GetRelativeLocation().Z);
}

void ARFEBorer::PoseUp(float DeltaSeconds, float Rear)
{
	Run = FMath::FInterpTo(Run, FMath::Clamp(Moved / 240.f, 0.f, 1.f), DeltaSeconds, 6.f);
	Reared = FMath::FInterpTo(Reared, Rear, DeltaSeconds, Rear > Reared ? 3.f : 20.f);
	Stride += DeltaSeconds * FMath::Lerp(0.1f, 1.5f, Run);
	const float Shake = Reared > 0.3f ? FMath::FRandRange(-1.f, 1.f) * 1.6f * Reared : 0.f;
	Figure->SetRelativeLocationAndRotation(FVector(-34.f * Reared, Shake, 12.f * Reared), FRotator(13.f * Reared, 0, Shake * 0.6f));
	// The pale hinge lifts clear while it draws back, and that is the moment to hit it.
	const FVector At(-30, 0, 100.f + 34.f * FMath::Clamp(Reared, 0.f, 1.f));
	Cap->SetRelativeLocation(At);
	Hinge->SetRelativeLocation(At + FVector(-10, 0, 8));
	Limbs.Pose(Stride, FMath::Lerp(2.f, 34.f, Run), 0.f, Figure->GetRelativeLocation().Z);
}

void ARFEBorer::Fight(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	ARFESite* Site = Quarry();
	if (!Site)
	{
		if (Spot.IsZero() || FVector::Dist2D(GetActorLocation(), Spot) < 120.f) { Spot = Siege->RingSpot(Side, GetActorLocation(), 700.f); }
		Walk(Spot, T.BorerSpeed, DeltaSeconds);
		PoseUp(DeltaSeconds, 0.f);
		return;
	}
	if (!TakeSlot(*Site, T.BorerSpeed, DeltaSeconds))
	{
		Clock = 0.f;
		Dust(DeltaSeconds, 14.f, 170.f);
		PoseUp(DeltaSeconds, 0.f);
		return;
	}
	Face(Site->GetActorLocation() + FVector(0, FMath::Clamp(GetActorLocation().Y - Site->GetActorLocation().Y, -330.0, 330.0), 0), DeltaSeconds, 4.f);
	const float Before = Clock;
	Clock += DeltaSeconds;
	const FVector Bite = GetActorLocation() + GetActorForwardVector() * 110.f + FVector(0, 0, 70);
	if (Before < 2.6f && Clock >= 2.6f) { ARFEFx::Play(this, TEXT("S_Grind"), Bite, 1.f, FMath::FRandRange(0.94f, 1.04f)); }
	if (Clock >= 4.f)
	{
		Clock = 0.f;
		++Strikes;
		Site->Hit(T.BorerPulse, Bite);
		if (ARFEFx* Fx = ARFEFx::Get(this))
		{
			Fx->Flash(Bite, RFEColor::Coral(), 22000.f, 0.25f);
			for (int32 i = 0; i < 12; ++i) { Fx->Spark(Bite, FMath::VRand() * 420.f, 1.6f, 0.6f, RFEColor::Amber(), 8.f); }
			for (int32 i = 0; i < 5; ++i) { Fx->Smoke(Bite, FMath::VRand() * 160.f + FVector(0, 0, 60), 40.f, 230.f, 1.4f, RFEColor::Salt() * 0.6f, 0.4f); }
		}
	}
	PoseUp(DeltaSeconds, Clock > 2.6f ? 1.f : Clock < 0.12f ? -0.6f : 0.f);
}

// Husher

float ARFEHusher::MaxHealth() const { return URFETuning::Get().HusherHealth; }
FVector ARFEHusher::EyeAt() const { return Figure->GetComponentTransform().TransformPosition(FVector(60, 0, -90)); }

void ARFEHusher::BeginPlay()
{
	Super::BeginPlay();
	Kind = ERFEFoe::Husher;
	Radius = 260.f;
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_HusherBody"), FVector::ZeroVector));
	// Two great ribbons of unequal size, never quite in time with each other.
	Wings.Add(RFEParts::Asset(this, Figure, TEXT("SM_HusherSail"), FVector(-6, 6, -4)));
	Wings.Add(RFEParts::Asset(this, Figure, TEXT("SM_HusherSail"), FVector(-6, -6, -4), FRotator::ZeroRotator, FVector(0.86f, -0.86f, 0.86f)));
	for (UStaticMeshComponent* W : Wings) { W->SetCustomPrimitiveDataFloat(1, 0.6f); }
	BuildHitVolumes(FVector(95, 30, 42), FVector(-6, 0, -36), 74.f, FVector(-40, 0, 40));
	SetDormant(true);
}

void ARFEHusher::Sails(float Beat, float Glow)
{
	const float T = GetWorld()->GetTimeSeconds();
	const float Flap = FMath::Sin(T * Beat);
	Wings[0]->SetRelativeRotation(FRotator(4.f * FMath::Cos(T * Beat), 5.f * FMath::Sin(T * 0.9f), 13.f * Flap));
	Wings[1]->SetRelativeRotation(FRotator(4.f * FMath::Cos(T * Beat + 0.7f), 5.f * FMath::Sin(T * 0.8f + 1.f), -13.f * FMath::Sin(T * Beat + 0.7f)));
	for (UStaticMeshComponent* W : Wings) { W->SetCustomPrimitiveDataFloat(1, Glow + HitGlow); }
	Figure->SetRelativeLocation(FVector(0, 0, -16.f * Flap));
}

void ARFEHusher::PoseUnder(float DeltaSeconds, float Alpha)
{
	if (Phase != EPhase::Broken) { return; }
	Fall(DeltaSeconds, 70.f);
	Figure->SetRelativeRotation(FRotator(-30.f * (1.f - Alpha), 0, 50.f * (1.f - Alpha)));
	for (int32 i = 0; i < 2; ++i) { Wings[i]->SetRelativeRotation(FMath::RInterpTo(Wings[i]->GetRelativeRotation(), FRotator(10, i ? -40 : 40, i ? 34 : -34), DeltaSeconds, 2.f)); Wings[i]->SetCustomPrimitiveDataFloat(1, 0.1f); }
}

void ARFEHusher::Fight(float DeltaSeconds)
{
	const FVector At = GetActorLocation();
	ARFESoldier* Me = Siege->Player();
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	ARFESite* Site = Quarry();
	const FVector Center = Site ? Site->GetActorLocation() : Siege->GetMap()->Center(Side);
	// A slow ring round the bunker, high enough to look down on the roof.
	const float Gap = FVector::Dist2D(At, Center);
	if (Gap < 2600.f) { Circle += DeltaSeconds * 0.16f; } else { Circle = 0.f; }
	const FVector Out = Gap < 2600.f ? FRotator(0, (At - Center).Rotation().Yaw + 14.f, 0).Vector() : (At - Center).GetSafeNormal2D();
	FVector Goal = Center + Out * 1350.f + FVector(0, 0, 900.f + 90.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 0.7f));
	// Stays over the open side, where rifles can reach it.
	Goal.X = FMath::Max(Goal.X, Center.X - 500.f);
	Fly(Goal, Gap > 3000.f ? 1500.f : 300.f, DeltaSeconds);
	Sails(Gap > 3000.f ? 3.4f : 2.1f, 0.6f + (Clock > 0.f ? 0.9f : 0.f));

	if (Clock > 0.f)
	{
		Clock += DeltaSeconds;
		Face(Aim, DeltaSeconds, 3.f);
		if (Clock > 0.95f + Needles * 0.11f && Needles < 4)
		{
			++Needles;
			if (Needles == 1) { ++Strikes; }
			// Follows a person a little. A wall gets the same four needles.
			const FVector Lead = bAtWall || !Prey ? Aim : Siege->ChestOf(Prey) + Prey->GetVelocity() * 0.2f;
			ARFEShot::Launch(*Siege, ERFEShot::Needle, EyeAt(), Lead + FMath::VRand() * (bAtWall ? 40.f : 34.f));
			ARFEFx::Play(this, TEXT("S_Needle"), EyeAt(), 1.f, FMath::FRandRange(0.9f, 1.1f));
		}
		if (Needles >= 4) { Clock = 0.f; Needles = 0; Rest = FMath::FRandRange(3.f, 4.4f); }
		return;
	}
	Face(Center, DeltaSeconds, 1.5f);
	if (Rest > 0.f || Gap > 2400.f) { return; }
	// Welding light first, then anyone it can see, then the roof.
	Prey = nullptr;
	bAtWall = true;
	FVector Sparks;
	if (Siege->WeldingLight(Sparks) && FVector::Dist2D(Sparks, At) < 3200.f) { Aim = Sparks; bAtWall = !(Me && Siege->InOpen(Me) && FVector::Dist(Sparks, Me->GetActorLocation()) < 400.f); Prey = bAtWall ? nullptr : Me; }
	else if (Me && !Me->IsDown() && (Siege->InOpen(Me) || Me->IsPeeking()) && Sees(Me)) { Prey = Me; bAtWall = false; Aim = Siege->ChestOf(Me); }
	else if (AActor* Man = Siege->NearestInOpen(At, 2600.f); Man && Sees(Man)) { Prey = Man; bAtWall = false; Aim = Siege->ChestOf(Man); }
	else if (Site) { Aim = Center + FVector(FMath::FRandRange(-150.f, 200.f), FMath::FRandRange(-250.f, 250.f), 270); }
	else { return; }
	Clock = 0.001f;
	Needles = 0;
	ARFEFx::Play(this, TEXT("S_Hush"), EyeAt(), 1.f);
	ARFEFx::Play(this, TEXT("S_SpikeWarn"), EyeAt(), 0.8f, 1.2f);
}
