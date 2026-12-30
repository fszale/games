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

ARFETarget::ARFETarget()
{
	PrimaryActorTick.bCanEverTick = true;
	Base = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	RootComponent = Base;
	Figure = CreateDefaultSubobject<USceneComponent>(TEXT("Figure"));
	Figure->SetupAttachment(Base);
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
	PleatLength = Length;
	SailMid = RFEParts::Material(this, RFEColor::Coral(), 0.4f);
	for (int32 i = 0; i < 7; ++i)
	{
		USceneComponent* Root = NewObject<USceneComponent>(this);
		Root->SetupAttachment(Figure);
		Root->SetRelativeLocation(Pivot);
		Root->RegisterComponent();
		const float L = Length * (1.f - 0.05f * FMath::Abs(i - 3));
		Pleats.Add(RFEParts::Add(this, Root, ERFEShape::Cube, FVector(0, 0, L * 0.5f), FVector(5.f, L * 0.2f, L), FRotator::ZeroRotator, SailMid));
	}
	SetSail(0.f);
}

void ARFETarget::SetSail(float Open)
{
	for (int32 i = 0; i < Pleats.Num(); ++i)
	{
		const float Side = (i - 3) / 3.f;
		// Closed pleats lie back along the shell. Open pleats stand and spread.
		Pleats[i]->GetAttachParent()->SetRelativeRotation(FRotator(FMath::Lerp(72.f, 8.f, Open), 0.f, Side * FMath::Lerp(5.f, 68.f, Open)));
	}
	if (SailMid) { SailMid->SetScalarParameterValue(TEXT("Glow"), FMath::Lerp(0.1f, 0.9f, Open)); }
}

bool ARFETarget::IsHinge(const UPrimitiveComponent* Component) const { return Component && Component == Hinge; }
FVector ARFETarget::Center() const { return Body ? Body->GetComponentLocation() : GetActorLocation(); }

float ARFETarget::ApplyHit(float Damage, bool bHinge)
{
	if (!IsUp()) { return 0.f; }
	const float Dealt = FMath::Min(Health, Damage * (bHinge ? URFETuning::Get().HingeMultiplier : 1.f));
	Health -= Dealt;
	HitGlow = 1.f;
	if (Health <= 0.f)
	{
		Health = 0.f;
		DownTime = 0.f;
		BurnLeft = 0.f;
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hinge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ARFEFx::Play(this, TEXT("S_Break"), Center(), 0.9f, FMath::FRandRange(0.92f, 1.08f));
		if (ARFEFx* Fx = ARFEFx::Get(this)) { Fx->Impact(Center(), FVector::UpVector, RFEColor::Coral(), 12); }
		OnBroken();
	}
	return Dealt;
}

void ARFETarget::Ignite(float PerSecond, float Seconds)
{
	if (IsUp()) { BurnRate = PerSecond; BurnLeft = Seconds; }
}

void ARFETarget::Revive()
{
	Health = MaxHealth();
	BurnLeft = 0.f;
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Hinge->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Figure->SetVisibility(true, true);
	Figure->SetRelativeScale3D(FVector::OneVector);
	Figure->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	OnRevived();
}

void ARFETarget::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Body) { return; }
	HitGlow = FMath::Max(0.f, HitGlow - DeltaSeconds * 7.f);
	if (BodyMid) { BodyMid->SetScalarParameterValue(TEXT("Glow"), HitGlow * 3.f); }

	if (!IsUp())
	{
		DownTime += DeltaSeconds;
		const float Fold = FMath::Clamp(DownTime / 0.35f, 0.f, 1.f);
		Figure->SetRelativeScale3D(FVector(1.f, 1.f, FMath::Lerp(1.f, 0.18f, Fold)));
		Figure->SetRelativeRotation(FRotator(0.f, 0.f, 25.f * Fold));
		SetSail(0.f);
		if (DownTime > 1.4f) { Figure->SetVisibility(false, true); }
		if (DownTime > URFETuning::Get().TargetReturnTime) { Revive(); }
		return;
	}
	if (BurnLeft > 0.f)
	{
		BurnLeft -= DeltaSeconds;
		BurnPuff -= DeltaSeconds;
		if (BurnPuff <= 0.f)
		{
			BurnPuff = 0.07f;
			if (ARFEFx* Fx = ARFEFx::Get(this))
			{
				Fx->Puff(Center() + FMath::VRand() * 35.f, FVector(0, 0, 160.f), 18.f, 4.f, 0.4f, RFEColor::Amber(), 5.f);
			}
		}
		ApplyHit(BurnRate * DeltaSeconds, false);
		if (!IsUp()) { return; }
	}
	TickUp(DeltaSeconds);
}

// Skirl

float ARFESkirl::MaxHealth() const { return URFETuning::Get().SkirlHealth; }

void ARFESkirl::BeginPlay()
{
	Super::BeginPlay();
	BodyMid = RFEParts::Material(this, RFEColor::Basalt(), 0.f, 0.f, 0.45f);
	RFEParts::Add(this, Figure, ERFEShape::Sphere, FVector(0, 0, 78), FVector(120, 44, 40), FRotator(-8, 0, 0), BodyMid);
	RFEParts::Add(this, Figure, ERFEShape::Cone, FVector(66, 0, 64), FVector(30, 30, 62), FRotator(-108, 0, 0), BodyMid);
	RFEParts::Add(this, Figure, ERFEShape::Cone, FVector(-78, 0, 96), FVector(14, 14, 90), FRotator(58, 0, 0), BodyMid);
	RFEParts::Add(this, Figure, ERFEShape::Sphere, FVector(-8, 0, 101), FVector(26), FRotator::ZeroRotator, RFEParts::Material(this, FLinearColor(1.f, 0.93f, 0.8f), 1.6f));
	for (int32 i = 0; i < 4; ++i)
	{
		USceneComponent* Hip = NewObject<USceneComponent>(this);
		Hip->SetupAttachment(Figure);
		Hip->SetRelativeLocation(FVector(i < 2 ? 32.f : -28.f, i % 2 ? 18.f : -18.f, 78.f));
		Hip->RegisterComponent();
		const float Out = i % 2 ? 1.f : -1.f;
		RFEParts::Add(this, Hip, ERFEShape::Cube, FVector(0, Out * 26.f, 14.f), FVector(7, 62, 7), FRotator(0, 0, Out * -32.f), BodyMid);
		RFEParts::Add(this, Hip, ERFEShape::Cube, FVector(0, Out * 62.f, -26.f), FVector(6, 6, 108), FRotator(0, 0, Out * 14.f), BodyMid);
		Legs.Add(Hip);
	}
	BuildSail(FVector(-8, 0, 92), 105.f);
	BuildHitVolumes(FVector(62, 24, 24), FVector(4, 0, 76), 15.f, FVector(-8, 0, 103));
	Revive();
}

void ARFESkirl::SetRoute(const TArray<FVector>& InRoute, float StartDelay)
{
	Route = InRoute;
	OnRevived();
	Wait = StartDelay;
}

void ARFESkirl::OnRevived()
{
	Leg = 1;
	Wait = 0.f;
	Open = 0.f;
	if (Route.Num() > 0) { SetActorLocation(Route[0]); }
	if (Route.Num() > 1) { SetActorRotation((Route[1] - Route[0]).GetSafeNormal2D().Rotation()); }
}

void ARFESkirl::OnBroken() {}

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
		Target = Leg >= Route.Num() ? 1.f : 0.f;
		if (Wait <= 0.f && Leg >= Route.Num()) { OnRevived(); }
	}
	else if (Leg < Route.Num())
	{
		bRunning = true;
		const FVector To = Route[Leg] - GetActorLocation();
		const float Step = URFETuning::Get().SkirlSpeed * DeltaSeconds;
		if (To.Size() <= Step)
		{
			SetActorLocation(Route[Leg]);
			if (++Leg >= Route.Num()) { Wait = 3.f; }
		}
		else
		{
			SetActorLocation(GetActorLocation() + To.GetSafeNormal() * Step);
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), To.GetSafeNormal2D().Rotation(), DeltaSeconds, 9.f));
		}
		// The sail lifts on the last stretch, just before the leap.
		Target = (Leg >= Route.Num() - 1 && FVector::Dist(GetActorLocation(), Route.Last()) < 900.f) ? 1.f : 0.25f;
	}
	Open = FMath::FInterpTo(Open, Target, DeltaSeconds, 7.f);
	SetSail(Open);
	Stride += DeltaSeconds * (bRunning ? 17.f : 1.5f);
	for (int32 i = 0; i < Legs.Num(); ++i)
	{
		const float Phase = Stride + (i == 0 || i == 3 ? 0.f : PI);
		Legs[i]->SetRelativeRotation(FRotator(FMath::Sin(Phase) * (bRunning ? 30.f : 3.f), 0.f, 0.f));
	}
	Figure->SetRelativeLocation(FVector(0, 0, bRunning ? FMath::Abs(FMath::Sin(Stride)) * 9.f : 0.f));
}

// Spitter

float ARFESpitter::MaxHealth() const { return URFETuning::Get().SpitterHealth; }
FVector ARFESpitter::Muzzle() const { return GetActorLocation() + FVector(0, 0, 215); }

void ARFESpitter::BeginPlay()
{
	Super::BeginPlay();
	BodyMid = RFEParts::Material(this, RFEColor::Basalt(), 0.f, 0.f, 0.45f);
	for (int32 i = 0; i < 3; ++i)
	{
		const FRotator Spread(0, i * 120.f, 0);
		RFEParts::Add(this, Figure, ERFEShape::Cube, Spread.RotateVector(FVector(45, 0, 75)), FVector(12, 12, 175), FRotator(28, i * 120.f, 0), BodyMid);
	}
	RFEParts::Add(this, Figure, ERFEShape::Sphere, FVector(0, 0, 185), FVector(70, 70, 95), FRotator::ZeroRotator, BodyMid);
	RFEParts::Add(this, Figure, ERFEShape::Sphere, FVector(0, 0, 215), FVector(44), FRotator::ZeroRotator, RFEParts::Material(this, FLinearColor(1.f, 0.93f, 0.8f), 2.f));
	BuildSail(FVector(0, 0, 205), 170.f);
	BuildHitVolumes(FVector(32, 32, 48), FVector(0, 0, 178), 26.f, FVector(0, 0, 220));
	Revive();
}

void ARFESpitter::OnRevived()
{
	Windup = -1.f;
	Rest = FMath::FRandRange(2.f, 4.f);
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
	RFEParts::Add(this, RootComponent, ERFEShape::Cone, FVector::ZeroVector, FVector(9, 9, 75), FRotator(-90, 0, 0), RFEParts::Material(this, RFEColor::Coral(), 7.f));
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
