#include "RFETargets.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFESoldier.h"
#include "RFETuning.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr int32 PleatCount = 9;
	/** Deep enough to hide a folded body under the crust plates. */
	constexpr float PitDepth = 260.f;
}

// Burrow

ARFEBurrow::ARFEBurrow()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARFEBurrow::BeginPlay()
{
	Super::BeginPlay();
	RFEParts::Asset(this, RootComponent, TEXT("SM_Burrow"), FVector::ZeroVector);
	for (int32 i = 0; i < 6; ++i)
	{
		const FRotator Turn(0, i * 60.f, 0);
		Plates.Add(RFEParts::Asset(this, RootComponent, TEXT("SM_BurrowPlate"), Turn.RotateVector(FVector(Radius, 0, 0)), Turn));
	}
	Roots = RFEParts::Asset(this, RootComponent, TEXT("SM_Creep"), FVector::ZeroVector);
	Roots->SetVisibility(false);
	for (int32 i = 0; i < 5; ++i)
	{
		const float A = i * 1.257f + 0.5f, R = 230.f + 95.f * (i % 3);
		Eggs.Add(RFEParts::Asset(this, RootComponent, TEXT("SM_EggSac"), FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0.f), FRotator(0, i * 77.f, 0)));
		Eggs.Last()->SetVisibility(false);
	}
}

void ARFEBurrow::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Grown != Grow)
	{
		// Creeps out in the quiet, and the eggs swell last.
		Grown = Grown < 0.f ? Grow : FMath::FInterpConstantTo(Grown, Grow, DeltaSeconds, Grown > Grow ? 10.f : 0.02f);
		Roots->SetVisibility(Grown > 0.01f);
		Roots->SetRelativeScale3D(FVector(0.25f + 0.85f * Grown, 0.25f + 0.85f * Grown, 0.3f + 0.8f * Grown));
		for (int32 i = 0; i < Eggs.Num(); ++i)
		{
			const float E = FMath::Clamp((Grown - 0.35f - 0.09f * i) * 4.f, 0.f, 1.f);
			Eggs[i]->SetVisibility(E > 0.01f);
			Eggs[i]->SetRelativeScale3D(FVector((0.6f + 0.13f * (i % 3)) * FMath::Max(0.02f, E)));
		}
	}
	const float Before = Open;
	Open = FMath::FInterpTo(Open, Wanted, DeltaSeconds, Wanted > 0.f ? 7.f : 2.2f);
	Wanted = 0.f;
	if (Before < 0.03f && Open >= 0.03f) { ARFEFx::Play(this, TEXT("S_Crust"), GetActorLocation(), 1.f, FMath::FRandRange(0.9f, 1.1f)); }
	if (FMath::Abs(Open - Before) < 0.0005f) { return; }
	for (int32 i = 0; i < Plates.Num(); ++i)
	{
		// Each plate has its own hinge angle and starts a little after its neighbour.
		const float Lag = FMath::Clamp(Open * 1.25f - (i % 3) * 0.08f, 0.f, 1.f);
		Plates[i]->SetRelativeRotation(FQuat(FRotator(0, i * 60.f, 0)) * FQuat(FRotator(-(96.f + 11.f * ((i * 5) % 3)) * Lag, 0, 0)));
	}
	Shed += DeltaSeconds * (Open - Before > 0.f ? 45.f : 0.f);
	while (Shed > 1.f)
	{
		Shed -= 1.f;
		if (ARFEFx* Fx = ARFEFx::Get(this))
		{
			const FVector Out = FRotator(0, FMath::FRand() * 360.f, 0).Vector();
			Fx->Smoke(GetActorLocation() + Out * Radius * 0.8f + FVector(0, 0, 15), Out * 90.f + FVector(0, 0, 150), 50.f, 230.f, FMath::FRandRange(1.f, 1.9f), RFEColor::Salt(), 0.4f);
			Fx->Chip(GetActorLocation() + Out * Radius * 0.6f, Out * 150.f + FVector(0, 0, FMath::FRandRange(220.f, 480.f)), FMath::FRandRange(4.f, 13.f), 1.1f, RFEColor::Salt());
		}
	}
}

// Shared body

ARFETarget::ARFETarget()
{
	PrimaryActorTick.bCanEverTick = true;
	Base = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	RootComponent = Base;
	Figure = CreateDefaultSubobject<USceneComponent>(TEXT("Figure"));
	Jolt = CreateDefaultSubobject<USceneComponent>(TEXT("Jolt"));
	Jolt->SetupAttachment(Base);
	Figure->SetupAttachment(Jolt);
}

void ARFETarget::BuildHitVolumes(const FVector& BodyExtent, const FVector& BodyAt, float HingeRadius, const FVector& HingeAt)
{
	Body = NewObject<UBoxComponent>(this);
	Body->SetupAttachment(Base);
	Body->SetBoxExtent(BodyExtent);
	Body->SetRelativeLocation(BodyAt);
	Hinge = NewObject<USphereComponent>(this);
	Hinge->SetupAttachment(Base);
	Hinge->SetSphereRadius(HingeRadius);
	Hinge->SetRelativeLocation(HingeAt);
	for (UPrimitiveComponent* Volume : { static_cast<UPrimitiveComponent*>(Body), static_cast<UPrimitiveComponent*>(Hinge) })
	{
		Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Volume->SetCollisionObjectType(ECC_WorldDynamic);
		Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
		Volume->SetCollisionResponseToChannel(ECC_RFEWeapon, ECR_Block);
		Volume->SetCanEverAffectNavigation(false);
		Volume->RegisterComponent();
	}
}

void ARFETarget::BuildSail(const FVector& Pivot, float Length)
{
	for (int32 i = 0; i < PleatCount; ++i)
	{
		const float Side = (i - (PleatCount - 1) * 0.5f) / ((PleatCount - 1) * 0.5f);
		const float L = Length * (1.f - 0.16f * FMath::Square(Side));
		UStaticMeshComponent* Pleat = RFEParts::Asset(this, Figure, TEXT("SM_SailPleat"), Pivot, FRotator::ZeroRotator, FVector(L / 100.f));
		Pleats.Add(Pleat);
	}
	SetSail(0.f);
}

void ARFETarget::SetSail(float Open)
{
	const float Glow = FMath::Lerp(0.25f, 1.f, Open);
	for (int32 i = 0; i < Pleats.Num(); ++i)
	{
		Pleats[i]->SetCustomPrimitiveDataFloat(1, Glow);
		const float Side = (i - (PleatCount - 1) * 0.5f) / ((PleatCount - 1) * 0.5f);
		// Half raised on the run, so a pack shows from far off. Before a strike it stands up, spreads into one fan and lights up.
		Pleats[i]->SetRelativeRotation(FRotator(FMath::Lerp(30.f, 14.f + 9.f * FMath::Abs(Side), Open), 0.f, Side * FMath::Lerp(50.f, 76.f, Open)));
	}
}

bool ARFETarget::IsHinge(const UPrimitiveComponent* Component) const { return Component && Component == Hinge; }
FVector ARFETarget::Center() const { return Body ? Body->GetComponentLocation() : GetActorLocation(); }

float ARFETarget::ApplyHit(float Damage, bool bHinge)
{
	if (!IsUp()) { return 0.f; }
	const float Through = Absorb(Damage * (bHinge ? HingeScale() : 1.f), bHinge);
	bArmoured = Through <= 0.f;
	const float Dealt = FMath::Min(Health, Through);
	Health -= Dealt;
	HitGlow = 1.f;
	{
		// Small ones are thrown off balance, big ones barely notice.
		FVector From = Blow;
		if (From.IsNearlyZero()) { if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0)) { From = (GetActorLocation() - Pawn->GetActorLocation()).GetSafeNormal2D(); } }
		const float Give = FMath::Clamp(Damage / FMath::Max(60.f, MaxHealth()) * 60.f, 0.f, 15.f) * (bArmoured ? 0.3f : 1.f);
		Knock = GetActorRotation().UnrotateVector(From.GetSafeNormal2D()) * FMath::Max(Give, static_cast<float>(Knock.Size()));
	}
	if (Health <= 0.f)
	{
		Health = 0.f;
		bScorched = BurnLeft > 0.f;
		BurnLeft = 0.f;
		Phase = EPhase::Broken;
		PhaseTime = 0.f;
		SetHittable(false);
		ARFEFx::Play(this, TEXT("S_Break"), Center(), 0.9f, FMath::FRandRange(0.92f, 1.08f));
		if (ARFEFx* Fx = ARFEFx::Get(this))
		{
			Fx->Impact(Center(), FVector::UpVector, RFEColor::Coral(), 9);
			for (int32 i = 0; i < 16; ++i) { Fx->Spark(Center() + FMath::VRand() * 25.f, FMath::VRand() * FMath::FRandRange(120.f, 420.f) + FVector(0, 0, 220), FMath::FRandRange(1.6f, 3.6f), FMath::FRandRange(0.5f, 0.9f), FLinearColor(0.75f, 0.07f, 0.06f), 1.3f, 900.f); }
			for (int32 i = 0; i < 4; ++i) { Fx->Dust(FVector(Center().X, Center().Y, GetActorLocation().Z), FMath::VRand() * FVector(260, 260, 40), 200.f); }
			if (!IsMetal()) { Fx->Mark(Center(), FVector::UpVector, FMath::FRandRange(80.f, 125.f), ERFEMark::Ichor, 170.f); }
			for (int32 i = 0; i < 8; ++i) { Fx->Chip(Center(), FMath::VRand() * 260.f + FVector(0, 0, 260), FMath::FRandRange(4.f, 11.f), 1.2f, RFEColor::Basalt()); }
		}
		ChooseEnd();
		if (bByPlayer) { if (const ARFESoldier* Me = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0))) { Me->Kit->NoteKill(); } }
		OnBroken();
	}
	Blow = FVector::ZeroVector;
	return Dealt;
}

void ARFETarget::ChooseEnd()
{
	const URFETuning& T = URFETuning::Get();
	static TWeakObjectPtr<UWorld> SeenIn;
	static float LastBurst = -100.f;
	const float Now = GetWorld()->GetTimeSeconds();
	if (SeenIn != GetWorld()) { SeenIn = GetWorld(); LastBurst = -100.f; }
	const bool bBlast = Blow.Size() > 1.5f;
	EndPush = Blow.IsNearlyZero() ? GetActorRotation().RotateVector(Knock).GetSafeNormal2D() : Blow.GetSafeNormal2D();
	if (EndPush.IsNearlyZero()) { EndPush = -GetActorForwardVector(); }
	EndSpin = FMath::FRandRange(0.75f, 1.3f) * (FMath::RandBool() ? 1.f : -1.f);
	Hop = HopSpeed = Slid = 0.f;
	if (FMath::FRand() < (bBlast ? T.BurstChanceBlast : T.BurstChance) && Now - LastBurst > T.BurstRest) { LastBurst = Now; End = EEnd::Burst; Splatter(); return; }
	if (!CanTumble()) { End = FMath::RandBool() ? EEnd::Fold : EEnd::Shudder; return; }
	if (bBlast) { End = EEnd::Fling; }
	else if (bScorched) { End = FMath::FRand() < 0.6f ? EEnd::Shudder : EEnd::Topple; }
	else
	{
		static const EEnd Any[] = { EEnd::Fold, EEnd::Topple, EEnd::Topple, EEnd::Fling, EEnd::Slide, EEnd::Shudder };
		End = Any[FMath::RandRange(0, UE_ARRAY_COUNT(Any) - 1)];
		// Nothing that heavy leaves the ground for a rifle.
		if (End == EEnd::Fling && MaxHealth() > 250.f) { End = EEnd::Topple; }
	}
	if (End == EEnd::Fling) { HopSpeed = bBlast ? FMath::FRandRange(420.f, 620.f) : FMath::FRandRange(230.f, 340.f); Hop = 0.1f; }
}

/** Gone in one wet instant, or one hot one. */
void ARFETarget::Splatter()
{
	ARFEFx* Fx = ARFEFx::Get(this);
	const FVector At = Center();
	const bool bMetal = IsMetal();
	ARFEFx::Play(this, bMetal ? TEXT("S_Grenade") : TEXT("S_Splat"), At, 1.f, FMath::FRandRange(0.88f, 1.1f));
	Figure->SetVisibility(false, true);
	if (ARFESoldier* Me = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0)); Me && !bMetal)
	{
		const float Gap = FVector::Dist(Me->GetPawnViewLocation(), At);
		if (Gap < 650.f) { Me->Splash(FLinearColor(0.42f, 0.03f, 0.035f), 1.f - Gap / 750.f); }
	}
	if (!Fx) { return; }
	const FLinearColor Wet(0.5f, 0.035f, 0.035f);
	for (int32 i = 0; i < 34; ++i)
	{
		const FVector Way = (FMath::VRand() + FVector(0, 0, 0.55f) + EndPush * 0.4f).GetSafeNormal();
		if (bMetal)
		{
			Fx->Spark(At, Way * FMath::FRandRange(500.f, 1500.f), 1.8f, FMath::FRandRange(0.4f, 0.9f), RFEColor::Jade(), 9.f, 700.f);
			if (i < 12) { Fx->Fire(At + Way * 30.f, Way * FMath::FRandRange(200.f, 640.f), 70.f, 260.f, FMath::FRandRange(0.3f, 0.6f), 2.6f); Fx->Smoke(At, Way * 240.f + FVector(0, 0, 150), 70.f, 380.f, 2.f, FLinearColor(0.06f, 0.06f, 0.07f), 0.5f); }
		}
		else { Fx->Spark(At + Way * 15.f, Way * FMath::FRandRange(260.f, 900.f), FMath::FRandRange(2.f, 5.5f), FMath::FRandRange(0.7f, 1.4f), Wet, 1.1f, 1000.f); if (i < 9) { Fx->Smoke(At, Way * 210.f, 30.f, 190.f, 0.7f, Wet, 0.45f); } }
		if (i < 18) { Fx->Chip(At + Way * 20.f, Way * FMath::FRandRange(300.f, 760.f) + FVector(0, 0, 160), FMath::FRandRange(6.f, bMetal ? 26.f : 19.f), 2.4f, bMetal ? RFEColor::Violet() * 0.35f : i % 3 ? Wet * 0.5f : RFEColor::Basalt()); }
	}
	if (bMetal) { Fx->Flash(At, RFEColor::Jade(), 70000.f, 0.3f); }
	// What flies out leaves a mark where it lands, on the ground, a wall or a rock.
	for (int32 i = 0; i < 7; ++i)
	{
		const FVector Way = i == 0 ? FVector(0, 0, -1) : (FMath::VRand() * FVector(1, 1, 0.5f) + FVector(0, 0, -0.35f)).GetSafeNormal();
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, At, At + Way * 480.f, FCollisionObjectQueryParams(ECC_WorldStatic))) { Fx->Mark(Hit.ImpactPoint, Hit.ImpactNormal, i == 0 ? 190.f : FMath::FRandRange(35.f, 95.f), bMetal ? ERFEMark::Blast : ERFEMark::Ichor, 40.f); }
	}
}

/** Moves the whole body for the chosen death. The pose underneath only decides how far the legs fold. */
void ARFETarget::PoseEnd(float DeltaSeconds)
{
	const float T = PhaseTime;
	const FVector Push = GetActorRotation().UnrotateVector(EndPush);
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, Push).GetSafeNormal();
	auto Fold = [&](float Seconds, float To) { PoseUnder(DeltaSeconds, 1.f - FMath::Clamp(T / Seconds, 0.f, 1.f) * (1.f - To)); };
	switch (End)
	{
	case EEnd::Topple:
	{
		// Slow to start, fast to land, one small bounce.
		const float A = FMath::Clamp(T / 0.62f, 0.f, 1.f), Bounce = T > 0.62f ? FMath::Sin(FMath::Clamp((T - 0.62f) / 0.22f, 0.f, 1.f) * PI) * 6.f : 0.f;
		Jolt->SetRelativeRotation(FQuat(Axis, FMath::DegreesToRadians(84.f * A * A * A - Bounce)) * FQuat(FVector::UpVector, 0.35f * EndSpin * A));
		Jolt->SetRelativeLocation(FVector(0, 0, 14.f * A * A));
		Fold(0.8f, 0.55f);
		if (T >= 0.62f && T - DeltaSeconds < 0.62f) { Dust(1.f, 9.f, 170.f); ARFEFx::Play(this, TEXT("S_Land"), GetActorLocation(), 0.8f, 0.75f); }
		break;
	}
	case EEnd::Fling:
		if (Hop > 0.f)
		{
			HopSpeed -= 1250.f * DeltaSeconds;
			Hop = FMath::Max(0.f, Hop + HopSpeed * DeltaSeconds);
			Slid += 430.f * DeltaSeconds;
			if (Hop <= 0.f) { Dust(1.f, 11.f, 190.f); ARFEFx::Play(this, TEXT("S_Land"), GetActorLocation(), 0.9f, 0.7f); }
			Jolt->SetRelativeRotation(FQuat(Axis, FMath::DegreesToRadians(FMath::Min(T * 330.f, 178.f))) * FQuat(FVector::UpVector, 1.6f * EndSpin * T));
		}
		Jolt->SetRelativeLocation(Push * Slid + FVector(0, 0, Hop + 60.f * FMath::Clamp(T * 2.f, 0.f, 1.f)));
		Fold(0.35f, 0.25f);
		break;
	case EEnd::Slide:
	{
		// Face first, carried on by its own speed.
		const float A = FMath::Clamp(T / 0.32f, 0.f, 1.f), Gone = 1.f - FMath::Exp(-3.2f * T);
		Jolt->SetRelativeLocationAndRotation(FVector(190.f * Gone, 0, 6.f * A), FRotator(-58.f * A * A, 26.f * EndSpin * Gone, 0));
		Fold(0.3f, 0.35f);
		if (T < 0.7f) { Dust(DeltaSeconds, 26.f, 130.f); }
		break;
	}
	case EEnd::Shudder:
	{
		const float Hold = 0.75f;
		if (T < Hold)
		{
			const float K = 1.f - 0.4f * T / Hold;
			Jolt->SetRelativeRotation(FRotator(FMath::Sin(T * 47.f) * 7.f * K, FMath::Sin(T * 31.f) * 9.f * K, FMath::Sin(T * 39.f) * 8.f * K));
			PoseUnder(DeltaSeconds, CanTumble() ? 1.f - 0.25f * T / Hold : 1.f);
			if (ARFEFx* Fx = ARFEFx::Get(this); Fx && FMath::FRand() < DeltaSeconds * 34.f)
			{
				if (bScorched) { Fx->Fire(Center() + FMath::VRand() * 30.f, FVector(0, 0, 210), 60.f, 25.f, 0.4f, 1.6f); }
				else { Fx->Spark(Center(), FMath::VRand() * 240.f + FVector(0, 0, 260), 2.4f, 0.7f, IsMetal() ? RFEColor::Jade() : FLinearColor(0.6f, 0.05f, 0.05f), IsMetal() ? 9.f : 1.3f, 900.f); }
			}
		}
		else
		{
			const float A = FMath::Clamp((T - Hold) / 0.3f, 0.f, 1.f);
			Jolt->SetRelativeRotation(FMath::RInterpTo(Jolt->GetRelativeRotation(), FRotator(0, 0, 12.f * EndSpin), DeltaSeconds, 12.f));
			PoseUnder(DeltaSeconds, (CanTumble() ? 0.75f : 1.f) * (1.f - A));
		}
		break;
	}
	case EEnd::Burst: break;
	default: Fold(0.35f, 0.f); break;
	}
}

float ARFETarget::ArrivalDepth() const { return PitDepth; }
float ARFETarget::ArrivalTime() const { return URFETuning::Get().EmergeTime; }
float ARFETarget::HingeScale() const { return URFETuning::Get().HingeMultiplier; }

void ARFETarget::SetDormant(bool bNow)
{
	bDormant = bNow;
	SetActorHiddenInGame(bNow);
	SetActorTickEnabled(!bNow);
	if (bNow)
	{
		Health = BurnLeft = 0.f;
		Phase = EPhase::Under;
		SetHittable(false);
	}
}

void ARFETarget::Ignite(float PerSecond, float Seconds)
{
	if (IsUp()) { BurnRate = PerSecond; BurnLeft = Seconds; }
}

void ARFETarget::SetHittable(bool bOn)
{
	Body->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	Hinge->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

float ARFETarget::GroundZ(const FVector& At) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFEGround), false, this);
	return GetWorld()->LineTraceSingleByObjectType(Hit, FVector(At.X, At.Y, At.Z + Depth + 160.f), FVector(At.X, At.Y, At.Z + Depth - 500.f), FCollisionObjectQueryParams(ECC_WorldStatic), Params) ? Hit.ImpactPoint.Z : 0.f;
}

void ARFETarget::SetDepth(float NewDepth)
{
	AddActorWorldOffset(FVector(0, 0, Depth - NewDepth));
	Depth = NewDepth;
}

void ARFETarget::Dust(float DeltaSeconds, float PerSecond, float Size)
{
	DustDebt += DeltaSeconds * PerSecond;
	while (DustDebt > 1.f)
	{
		DustDebt -= 1.f;
		if (ARFEFx* Fx = ARFEFx::Get(this))
		{
			const FVector Side = FRotator(0, FMath::FRand() * 360.f, 0).Vector();
			Fx->Smoke(GetActorLocation() + FVector(0, 0, Depth + 12.f) + Side * 40.f, Side * 45.f + FVector(0, 0, FMath::FRandRange(30.f, 90.f)), Size * 0.35f, Size, FMath::FRandRange(0.8f, 1.7f), RFEColor::Salt(), 0.3f);
		}
	}
}

void ARFETarget::Restart()
{
	if (bDormant) { SetDormant(false); }
	Depth = 0.f;
	BurnLeft = 0.f;
	PhaseTime = 0.f;
	SetActorLocation(Post());
	Knock = FVector::ZeroVector;
	Jolt->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	Figure->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	const bool bUp = StartsUp();
	Phase = bUp ? EPhase::Active : EPhase::Under;
	Health = bUp ? MaxHealth() : 0.f;
	UnderFor = StartDelay();
	SetHittable(bUp);
	Figure->SetVisibility(bUp, true);
	if (bUp) { OnArrived(); } else { SetDepth(ArrivalDepth()); }
}

void ARFETarget::Leave()
{
	Phase = EPhase::Leaving;
	PhaseTime = 0.f;
	ARFEFx::Play(this, TEXT("S_Crust"), GetActorLocation(), 0.7f, 0.8f);
}

void ARFETarget::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Body) { return; }
	HitGlow = FMath::Max(0.f, HitGlow - DeltaSeconds * 7.f);
	if (HitGlow != ShownGlow)
	{
		ShownGlow = HitGlow;
		for (UStaticMeshComponent* Shell : Shells) { Shell->SetCustomPrimitiveDataFloat(0, HitGlow); }
	}
	const URFETuning& T = URFETuning::Get();
	PhaseTime += DeltaSeconds;
	if (Phase != EPhase::Broken && !Knock.IsNearlyZero(0.05f))
	{
		Knock = FMath::VInterpTo(Knock, FVector::ZeroVector, DeltaSeconds, 11.f);
		Jolt->SetRelativeLocationAndRotation(Knock * 0.9f, FQuat(FVector::CrossProduct(FVector::UpVector, Knock.GetSafeNormal()), FMath::DegreesToRadians(static_cast<float>(Knock.Size()))));
	}

	if (Phase == EPhase::Under)
	{
		if (PhaseTime < UnderFor || (Burrow && WaitsForPlates() && !Burrow->IsClosed())) { return; }
		// Out of sight below closed plates, so this is the one place it may move.
		Depth = 0.f;
		SetActorLocation(Post());
		SetDepth(ArrivalDepth());
		Health = MaxHealth();
		Phase = EPhase::Emerging;
		PhaseTime = 0.f;
		OnArrived();
		Knock = FVector::ZeroVector;
		Jolt->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		Figure->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		Figure->SetVisibility(true, true);
		SetHittable(true);
	}
	if (Phase == EPhase::Broken)
	{
		// Fold and lie still. In a siege they stay a while, so the field in front of a slit fills up. Then the mud takes them.
		const float Lie = ComesBack() ? 1.6f : 11.f, Sink = ComesBack() ? 2.2f : 4.f;
		PoseEnd(DeltaSeconds);
		if (End != EEnd::Burst && PhaseTime > Lie)
		{
			SetDepth(FMath::Max(Depth, FMath::Square(FMath::Clamp((PhaseTime - Lie) / Sink, 0.f, 1.f)) * PitDepth));
			if (Depth < 110.f) { Dust(DeltaSeconds, 14.f, 130.f); }
		}
		if (PhaseTime > Lie + Sink && !ComesBack()) { SetDormant(true); return; }
		if (PhaseTime > Lie + Sink) { Phase = EPhase::Under; PhaseTime = 0.f; UnderFor = T.TargetReturnTime; Figure->SetVisibility(false, true); }
		return;
	}
	if (BurnLeft > 0.f)
	{
		BurnLeft -= DeltaSeconds;
		BurnPuff -= DeltaSeconds;
		if (BurnPuff <= 0.f)
		{
			BurnPuff = 0.05f;
			if (ARFEFx* Fx = ARFEFx::Get(this))
			{
				Fx->Fire(Center() + FMath::VRand() * 35.f, FVector(0, 0, 170.f), 55.f, 20.f, 0.4f, 1.2f);
				Fx->Smoke(Center() + FVector(0, 0, 50), FVector(0, 0, 200.f), 30.f, 120.f, 0.9f, FLinearColor(0.05f, 0.05f, 0.055f), 0.3f);
			}
		}
		ApplyHit(BurnRate * DeltaSeconds, false);
		if (!IsUp()) { return; }
	}
	if (Phase == EPhase::Emerging)
	{
		const float Takes = ArrivalTime();
		if (Burrow && PhaseTime < Takes * 0.95f) { Burrow->HoldOpen(); }
		const float A = FMath::Clamp((PhaseTime / Takes - 0.25f) / 0.75f, 0.f, 1.f);
		SetDepth(ArrivalDepth() * (1.f - ArrivalCurve(A)));
		PoseUnder(DeltaSeconds, A);
		if (A >= 1.f) { Phase = EPhase::Active; PhaseTime = 0.f; }
		return;
	}
	if (Phase == EPhase::Leaving)
	{
		const float A = FMath::Clamp(PhaseTime / T.DigInTime, 0.f, 1.f);
		SetDepth(PitDepth * FMath::Square(A));
		PoseUnder(DeltaSeconds, 1.f - A);
		if (Depth < 150.f) { Dust(DeltaSeconds, 40.f, 170.f); }
		if (A >= 1.f)
		{
			Phase = EPhase::Under;
			PhaseTime = Health = 0.f;
			UnderFor = T.TargetReturnTime;
			SetHittable(false);
			Figure->SetVisibility(false, true);
		}
		return;
	}
	TickUp(DeltaSeconds);
}

// Skirl

float ARFESkirl::MaxHealth() const { return URFETuning::Get().SkirlHealth; }

void ARFESkirl::BeginPlay()
{
	Super::BeginPlay();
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
	BuildSail(FVector(-10, 0, 96), 138.f);
	BuildHitVolumes(FVector(62, 24, 24), FVector(4, 0, 76), 15.f, FVector(-8, 0, 103));
	PoseLegs(0.f, 0.f);
}

void FRFELegs::Pose(float Stride, float Reach, float Fold, float FigureZ) const
{
	for (const FLeg& L : Legs)
	{
		const float T = FMath::Frac(Stride + L.Phase);
		const float Swing = T < 0.55f ? 1.f - 2.f * T / 0.55f : -1.f + 2.f * (T - 0.55f) / 0.45f;
		const float Up = T < 0.55f ? 0.f : FMath::Sin((T - 0.55f) / 0.45f * PI);
		FVector Foot = L.Rest + FVector(Swing * Reach, 0, Up * Reach * Lift) - FVector(0, 0, FigureZ);
		// Folded legs tuck in tight, for the burrow and for a broken body.
		Foot = FMath::Lerp(Foot, FVector(L.Hip.X * 1.3f, L.Hip.Y * 2.2f, L.Hip.Z * 0.3f), Fold);
		const FVector To = Foot - L.Hip;
		const float D = FMath::Clamp(static_cast<float>(To.Size()), FMath::Abs(ShinLength - ThighLength) + 4.f, ShinLength + ThighLength - 4.f);
		const FVector Dir = To.GetSafeNormal();
		const float Along = (D * D + ThighLength * ThighLength - ShinLength * ShinLength) / (2.f * D);
		const float Side = FMath::Sqrt(FMath::Max(0.f, ThighLength * ThighLength - Along * Along));
		const FVector Bend(Pole.X, FMath::Sign(L.Hip.Y) * Pole.Y, Pole.Z);
		const FVector Knee = L.Hip + Dir * Along + (Bend - Dir * FVector::DotProduct(Bend, Dir)).GetSafeNormal() * Side;
		L.Thigh->SetRelativeLocationAndRotation(L.Hip, FRotationMatrix::MakeFromXZ(Knee - L.Hip, Front.IsZero() ? FVector::UpVector : Front).Rotator());
		L.Shin->SetRelativeLocationAndRotation(Knee, FRotationMatrix::MakeFromXZ(L.Hip + Dir * D - Knee, Front.IsZero() ? FVector(L.Hip.X, L.Hip.Y, 0) : Front).Rotator());
	}
}

void ARFESkirl::PoseLegs(float Reach, float Fold) { Limbs.Pose(Stride, Reach, Fold, Figure->GetRelativeLocation().Z); }

void ARFESkirl::SetRoute(const TArray<FVector>& InRoute, float StartDelay)
{
	Route = InRoute;
	Delay = StartDelay;
	Restart();
}

void ARFESkirl::OnArrived()
{
	Leg = 1;
	Wait = Run = 0.f;
	Open = 0.f;
	if (Route.Num() > 1) { SetActorRotation((Route[1] - Route[0]).GetSafeNormal2D().Rotation()); }
}

void ARFESkirl::PoseUnder(float DeltaSeconds, float Alpha)
{
	Open = FMath::FInterpTo(Open, 0.f, DeltaSeconds, 8.f);
	SetSail(Open);
	Stride += DeltaSeconds * 1.6f;
	if (Phase == EPhase::Broken)
	{
		Figure->SetRelativeLocationAndRotation(FVector(0, 0, -46.f * (1.f - Alpha)), FRotator(-6.f * (1.f - Alpha), 0, 24.f * (1.f - Alpha)));
		PoseLegs(0.f, (1.f - Alpha) * 0.8f);
		return;
	}
	// Nose up on the way out, nose down on the way in.
	const float Steep = 1.f - FMath::Square(Alpha);
	Figure->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator((Phase == EPhase::Emerging ? 62.f : -50.f) * Steep, 0, 0));
	PoseLegs(22.f, FMath::Clamp(Steep * 1.4f, 0.f, 1.f));
}

void ARFESkirl::TickUp(float DeltaSeconds)
{
	bool bRunning = false;
	float Target = 0.f;
	if (Route.Num() < 2)
	{
		// Standing targets breathe the sail open and shut so the hinge can be timed.
		Target = FMath::Sin(GetWorld()->GetTimeSeconds() * 1.1f + GetActorLocation().X) > 0.f ? 1.f : 0.f;
	}
	else if (Wait > 0.f)
	{
		Wait -= DeltaSeconds;
		Target = 1.f;
		if (Wait <= 0.f) { Leave(); return; }
	}
	else if (Leg < Route.Num())
	{
		bRunning = true;
		FVector At = GetActorLocation();
		const FVector To = (Route[Leg] - At) * FVector(1, 1, 0);
		const float Step = URFETuning::Get().SkirlSpeed * DeltaSeconds;
		At += To.GetSafeNormal() * FMath::Min(Step, static_cast<float>(To.Size()));
		// Reads the ground a stride ahead, so it climbs onto cover instead of popping up when it arrives.
		const float Floor = FMath::Max(GroundZ(At), GroundZ(At + To.GetSafeNormal() * 170.f));
		At.Z += FMath::Clamp(FMath::FInterpTo(At.Z, Floor, DeltaSeconds, 18.f) - At.Z, -520.f * DeltaSeconds, 520.f * DeltaSeconds);
		SetActorLocation(At);
		if (To.Size() <= Step) { if (++Leg >= Route.Num()) { Wait = 3.f; } }
		else { SetActorRotation(FMath::RInterpTo(GetActorRotation(), To.Rotation(), DeltaSeconds, 9.f)); }
		// The sail lifts on the last stretch, just before the leap.
		Target = (Leg >= Route.Num() - 1 && FVector::Dist2D(At, Route.Last()) < 900.f) ? 1.f : 0.3f;
		if (!Cue.IsZero() && Leg <= 2)
		{
			// The plume climbs over the crest a moment before the runner does.
			CuePuff += DeltaSeconds;
			ARFEFx* Fx = ARFEFx::Get(this);
			while (CuePuff > 0.08f)
			{
				CuePuff -= 0.08f;
				if (Fx && FVector::DistSquared2D(At, Cue) < FMath::Square(1300.f))
				{
					Fx->Smoke(Cue + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-320.f, 320.f), 20.f), FVector(-140.f, FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(120.f, 240.f)), 130.f, 620.f, FMath::FRandRange(1.6f, 2.8f), RFEColor::Salt(), 0.32f);
				}
			}
		}
		Dust(DeltaSeconds, 16.f, 150.f);
	}
	Run = FMath::FInterpTo(Run, bRunning ? 1.f : 0.f, DeltaSeconds, 8.f);
	Open = FMath::FInterpTo(Open, Target, DeltaSeconds, 7.f);
	SetSail(Open);
	Stride += DeltaSeconds * FMath::Lerp(0.25f, 3.3f, Run);
	const float Beat = Stride * 2.f * PI * 2.f;
	Figure->SetRelativeLocationAndRotation(FVector(0, 0, FMath::Lerp(2.f * FMath::Sin(Stride * 2.f), 5.f * FMath::Sin(Beat) - 6.f, Run)), FRotator(FMath::Lerp(4.f * Open, -5.f + 2.f * FMath::Cos(Beat), Run), 0, 2.5f * Run * FMath::Sin(Beat * 0.5f)));
	PoseLegs(FMath::Lerp(3.f, 58.f, Run), 0.f);
}

// Spitter

float ARFESpitter::MaxHealth() const { return URFETuning::Get().SpitterHealth; }
FVector ARFESpitter::Muzzle() const { return GetActorLocation() + FVector(0, 0, 215); }

void ARFESpitter::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	Shells.Add(RFEParts::Asset(this, Figure, TEXT("SM_Spitter"), FVector::ZeroVector));
	BuildSail(FVector(-6, 0, 208), 190.f);
	BuildHitVolumes(FVector(32, 32, 48), FVector(0, 0, 178), 26.f, FVector(0, 0, 220));
	Restart();
}

void ARFESpitter::OnArrived()
{
	Windup = -1.f;
	Rest = FMath::FRandRange(2.f, 4.f);
}

void ARFESpitter::PoseUnder(float DeltaSeconds, float Alpha)
{
	SetSail(0.f);
	Windup = -1.f;
	if (Phase == EPhase::Broken) { Figure->SetRelativeLocationAndRotation(FVector(0, 0, -20.f * (1.f - Alpha)), FRotator(0, 0, 78.f * FMath::Square(1.f - Alpha))); }
}

bool ARFESpitter::CanHit(const ARFESoldier& Soldier, FVector& OutAim) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFESpitterSight), false, this);
	for (const FVector& Point : { Soldier.HeadPoint(), Soldier.ChestPoint() })
	{
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Muzzle(), Point, ECC_RFEWeapon, Params) && Hit.GetActor() == &Soldier)
		{
			OutAim = Point;
			return true;
		}
	}
	return false;
}

void ARFESpitter::FireNow(const FVector& Aim)
{
	const FVector From = Muzzle();
	if (ARFESpike* Spike = GetWorld()->SpawnActor<ARFESpike>(From, (Aim - From).Rotation()))
	{
		Spike->Velocity = (Aim - From).GetSafeNormal() * URFETuning::Get().SpikeSpeed;
		Spike->Source = From;
	}
	ARFEFx::Play(this, TEXT("S_SpikeFire"), From, 1.f, FMath::FRandRange(0.95f, 1.05f));
	if (ARFEFx* Fx = ARFEFx::Get(this)) { Fx->Flash(From, RFEColor::Coral(), 30000.f, 0.15f); }
}

void ARFESpitter::TickUp(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	const ARFESoldier* Soldier = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0));
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	if (!Soldier || !Game || bScripted) { SetSail(0.f); return; }

	FVector Aim;
	const bool bSees = !Soldier->IsDown() && CanHit(*Soldier, Aim);
	if (bSees)
	{
		const float Flight = FVector::Dist(Muzzle(), Aim) / T.SpikeSpeed;
		LastAim = Aim + Soldier->GetVelocity() * Flight * T.SpikeLead;
		SetActorRotation(FRotator(0.f, (Aim - GetActorLocation()).Rotation().Yaw, 0.f));
	}
	if (Windup >= 0.f)
	{
		Windup += DeltaSeconds;
		SetSail(FMath::Clamp(Windup / (T.SpikeWindup * 0.6f), 0.f, 1.f));
		if (Windup >= T.SpikeWindup)
		{
			// Losing sight mid-windup sends the spike at the last exposed point, usually into the sill.
			FireNow(LastAim);
			Windup = -1.f;
			Rest = FMath::FRandRange(T.SpikeRestMin, T.SpikeRestMax);
		}
		return;
	}
	SetSail(0.f);
	Breath += DeltaSeconds;
	Figure->SetRelativeRotation(FRotator(1.2f * FMath::Sin(Breath * 1.3f), 0, 0.8f * FMath::Cos(Breath * 0.9f)));
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	if (Rest <= 0.f && bSees && Game->IsIncomingFireOn())
	{
		Windup = 0.f;
		ARFEFx::Play(this, TEXT("S_SpikeWarn"), Muzzle(), 1.f);
	}
}

// Spike

ARFESpike::ARFESpike()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARFESpike::BeginPlay()
{
	Super::BeginPlay();
	RFEParts::Asset(this, RootComponent, TEXT("SM_Spike"), FVector::ZeroVector);
}

void ARFESpike::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const FVector From = GetActorLocation();
	const FVector To = From + Velocity * DeltaSeconds;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFESpike), false, this);
	FHitResult Hit;
	// Spikes pass through targets so practice shooters cannot thin their own lane.
	FCollisionResponseParams Response;
	while (GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_RFEWeapon, Params, Response))
	{
		if (Hit.GetActor() && Hit.GetActor()->IsA<ARFETarget>())
		{
			Params.AddIgnoredActor(Hit.GetActor());
			continue;
		}
		if (ARFESoldier* Soldier = Cast<ARFESoldier>(Hit.GetActor()))
		{
			Soldier->TakeSpike(URFETuning::Get().SpikeDamage, Source);
		}
		else
		{
			ARFEFx::Play(this, TEXT("S_SpikeHit"), Hit.ImpactPoint, 1.f, FMath::FRandRange(0.9f, 1.1f));
			if (ARFEFx* Fx = ARFEFx::Get(this)) { Fx->Impact(Hit.ImpactPoint, Hit.ImpactNormal, RFEColor::Coral(), 8); }
		}
		Destroy();
		return;
	}
	SetActorLocation(To);
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	// Trails stop short of the eyes. Seen end on, one would cover the slit.
	if (ARFEFx* Fx = ARFEFx::Get(this); Fx && Pawn && FVector::DistSquared(To, Pawn->GetPawnViewLocation()) > FMath::Square(500.f))
	{
		Fx->Streak(From - Velocity * 0.02f, To, 2.f, 0.12f, RFEColor::Coral(), 3.f);
	}
	if (Pawn && !bPassed && FVector::DistSquared(To, Pawn->GetPawnViewLocation()) < FMath::Square(260.f))
	{
		bPassed = true;
		ARFEFx::Play(this, TEXT("S_SpikePass"), To, 0.8f);
	}
	if (Age > 5.f) { Destroy(); }
}
