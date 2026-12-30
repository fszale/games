#include "RFEKit.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFELane.h"
#include "RFESoldier.h"
#include "RFETargets.h"
#include "RFETuning.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

URFEKit::URFEKit() { PrimaryComponentTick.bCanEverTick = false; }
ARFESoldier* URFEKit::Soldier() const { return CastChecked<ARFESoldier>(GetOwner()); }

const TCHAR* URFEKit::Name(ERFEKit InKind)
{
	switch (InKind)
	{
	case ERFEKit::Tine: return TEXT("Tine rifle");
	case ERFEKit::Kiln: return TEXT("Kiln flame projector");
	default: return TEXT("Spindle rig");
	}
}

void URFEKit::BeginPlay()
{
	Super::BeginPlay();
	Model = NewObject<USceneComponent>(GetOwner());
	Model->SetupAttachment(Soldier()->Eyes);
	Model->RegisterComponent();
	Loop = NewObject<UAudioComponent>(GetOwner());
	Loop->bAutoActivate = false;
	Loop->SetupAttachment(Soldier()->Eyes);
	Loop->RegisterComponent();
	Equip(ERFEKit::Tine);
}

void URFEKit::Equip(ERFEKit InKind)
{
	Interrupt();
	Kind = InKind;
	Restock();
	EquipRise = 1.f;
	AimAlpha = 0.f;
	BuildModel();
}

void URFEKit::Restock()
{
	Magazine = URFETuning::Get().TineMagazine;
	Reserve = URFETuning::Get().TineReserve;
	Heat = 0.f;
	bOverheated = false;
	ReloadLeft = 0.f;
}

void URFEKit::Interrupt()
{
	ReloadLeft = 0.f;
	bFlaming = bVenting = bWelding = false;
	BraceHeld = 0.f;
	SetLoop(nullptr, false, 0.f);
}

bool URFEKit::TriggerDown() const { return Soldier()->Held(ERFEAction::Fire) && !Soldier()->IsVaulting() && EquipRise < 0.35f; }
bool URFEKit::AlternateDown() const { return Soldier()->Held(ERFEAction::Alternate) && !Soldier()->IsVaulting(); }
bool URFEKit::WantsAim() const { return Kind == ERFEKit::Tine && AlternateDown() && !IsReloading() && !Soldier()->IsDown(); }

bool URFEKit::IsBusy() const
{
	return (Kind == ERFEKit::Tine && TriggerDown() && !IsReloading() && Magazine > 0) || bFlaming || bVenting || bWelding || BraceHeld > 0.f;
}

float URFEKit::GetReloadAlpha() const { return IsReloading() ? 1.f - ReloadLeft / URFETuning::Get().TineReloadTime : 0.f; }
float URFEKit::GetBraceAlpha() const { return FMath::Clamp(BraceHeld / URFETuning::Get().BraceTime, 0.f, 1.f); }

float URFEKit::GetSpread() const
{
	const URFETuning& T = URFETuning::Get();
	const float Moving = FMath::Clamp(Soldier()->SpeedXY() / T.WalkSpeed, 0.f, 1.5f) * 0.9f;
	return FMath::Lerp(T.HipSpread + Moving, T.AimSpread + Moving * 0.12f, AimAlpha) + Bloom;
}

FVector URFEKit::MuzzlePoint() const
{
	const UCameraComponent* Eyes = Soldier()->Eyes;
	// Shouldered while aiming or peeking, so the barrel rises into the slit with the eyes.
	const float Up = FMath::Max(AimAlpha, Soldier()->GetPeekAlpha());
	return Eyes->GetComponentTransform().TransformPositionNoScale(FVector(70.f, FMath::Lerp(13.f, 3.f, Up), FMath::Lerp(-13.f, -5.f, Up)));
}

bool URFEKit::Trace(const FVector& Direction, float Range, FHitResult& OutHit) const
{
	const FVector From = Soldier()->Eyes->GetComponentLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFEShot), false, GetOwner());
	const bool bEye = GetWorld()->LineTraceSingleByChannel(OutHit, From, From + Direction * Range, ECC_RFEWeapon, Params);
	if (bEye && OutHit.Distance < 95.f) { return true; }
	const FVector Aim = bEye ? OutHit.ImpactPoint : From + Direction * Range;
	const FVector Muzzle = MuzzlePoint();
	FHitResult Near;
	// First the barrel itself, then the short gap between the sight line and the bore.
	if (GetWorld()->LineTraceSingleByChannel(Near, From, Muzzle, ECC_RFEWeapon, Params)
		|| GetWorld()->LineTraceSingleByChannel(Near, Muzzle, Muzzle + (Aim - Muzzle).GetSafeNormal() * 400.f, ECC_RFEWeapon, Params))
	{
		if (!bEye || Near.GetComponent() != OutHit.GetComponent()) { OutHit = Near; }
		return true;
	}
	return bEye;
}

void URFEKit::Reload()
{
	if (Kind != ERFEKit::Tine || IsReloading() || Reserve <= 0 || Magazine >= URFETuning::Get().TineMagazine) { return; }
	ReloadLeft = URFETuning::Get().TineReloadTime;
	ARFEFx::Play2D(this, TEXT("S_Reload"), 0.8f);
}

void URFEKit::Advance(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	HitMark = FMath::Max(0.f, HitMark - DeltaSeconds * 4.5f);
	Cooldown -= DeltaSeconds;
	EquipRise = FMath::FInterpTo(EquipRise, 0.f, DeltaSeconds, 9.f);
	AimAlpha = FMath::FInterpConstantTo(AimAlpha, WantsAim() ? 1.f : 0.f, DeltaSeconds, 1.f / T.AimTime);
	// Unused heat bleeds off in every kit, slowly.
	if (!bFlaming && !bVenting) { Heat = FMath::Max(0.f, Heat - T.KilnCoolPerSecond * DeltaSeconds); }
	switch (Kind)
	{
	case ERFEKit::Tine: AdvanceTine(DeltaSeconds); break;
	case ERFEKit::Kiln: AdvanceKiln(DeltaSeconds); break;
	default: AdvanceSpindle(DeltaSeconds); break;
	}
	AnimateModel(DeltaSeconds);
}

// Tine

void URFEKit::AdvanceTine(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	Bloom = FMath::Max(0.f, Bloom - DeltaSeconds * 2.6f);
	if (IsReloading())
	{
		ReloadLeft -= DeltaSeconds;
		if (ReloadLeft <= 0.f)
		{
			ReloadLeft = 0.f;
			const int32 Take = FMath::Min(T.TineMagazine - Magazine, Reserve);
			Magazine += Take;
			Reserve -= Take;
		}
		return;
	}
	if (!TriggerDown())
	{
		BurstIndex = 0;
		bDryClick = false;
		Cooldown = FMath::Max(Cooldown, -DeltaSeconds);
		return;
	}
	if (Magazine <= 0)
	{
		if (!bDryClick) { bDryClick = true; ARFEFx::Play2D(this, TEXT("S_Dry"), 0.7f); }
		if (Reserve > 0) { Reload(); }
		return;
	}
	// Catch up inside long frames so the rate of fire does not depend on frame rate.
	Cooldown = FMath::Max(Cooldown, -2.f * T.TineInterval);
	while (Cooldown <= 0.f && Magazine > 0)
	{
		FireTine();
		Cooldown += T.TineInterval;
	}
}

void URFEKit::FireTine()
{
	const URFETuning& T = URFETuning::Get();
	ARFESoldier* Me = Soldier();
	--Magazine;
	++ShotsFired;
	const FVector Dir = FMath::VRandCone(Me->GetControlRotation().Vector(), FMath::DegreesToRadians(GetSpread() * 0.5f));
	FHitResult Hit;
	const bool bHit = Trace(Dir, 30000.f, Hit);
	const FVector End = bHit ? Hit.ImpactPoint : Me->Eyes->GetComponentLocation() + Dir * 30000.f;
	const FVector Muzzle = MuzzlePoint();
	ARFEFx* Fx = ARFEFx::Get(this);
	if (bHit)
	{
		if (ARFETarget* Target = Cast<ARFETarget>(Hit.GetActor()))
		{
			bHingeMark = Target->IsHinge(Hit.GetComponent());
			Target->ApplyHit(T.TineDamage, bHingeMark);
			HitMark = 1.f;
			++ShotsHit;
			ARFEFx::Play2D(this, bHingeMark ? TEXT("S_HitHinge") : TEXT("S_HitBody"), 0.55f);
			if (Fx) { Fx->Impact(Hit.ImpactPoint, Hit.ImpactNormal, bHingeMark ? RFEColor::Bone() : RFEColor::Coral(), 5); }
		}
		else
		{
			if (Fx) { Fx->Impact(Hit.ImpactPoint, Hit.ImpactNormal, RFEColor::Salt(), 4); }
			ARFEFx::Play(this, TEXT("S_Impact"), Hit.ImpactPoint, 0.5f, FMath::FRandRange(0.85f, 1.2f));
		}
	}
	if (Fx)
	{
		if (FVector::Dist(Muzzle, End) > 300.f) { Fx->Streak(Muzzle + (End - Muzzle).GetSafeNormal() * 60.f, End, 1.3f, 0.06f, RFEColor::Amber(), 9.f); }
		Fx->Flash(Muzzle, RFEColor::Amber(), 3500.f, 0.05f);
		Fx->Puff(Muzzle, Dir * 90.f, 7.f, 3.f, 0.05f, RFEColor::Amber(), 18.f);
		// Spent case, thrown right.
		Fx->Puff(Me->Eyes->GetComponentTransform().TransformPosition(FVector(38, 12, -10)), Me->GetActorRightVector() * FMath::FRandRange(140.f, 220.f) + FVector(0, 0, 150), 0.7f, 0.7f, 0.7f, RFEColor::Copper(), 0.2f, 980.f);
	}
	ARFEFx::Play2D(this, TEXT("S_Shot"), 0.85f, FMath::FRandRange(0.96f, 1.04f));

	// The first shot kicks hardest, then a slow drift right, left, right the player can learn.
	const float Climb = BurstIndex == 0 ? 1.35f : BurstIndex < 8 ? 1.f : 0.7f;
	const float Drift = FMath::Sin(BurstIndex * 0.55f) * T.RecoilYaw + FMath::FRandRange(-0.05f, 0.05f);
	const float Steady = FMath::Lerp(1.f, 0.78f, AimAlpha) * (Me->bIsCrouched ? 0.85f : 1.f);
	Me->AddRecoil(T.RecoilPitch * Climb * Steady, Drift * Steady);
	++BurstIndex;
	Bloom = FMath::Min(T.SpreadMax, Bloom + T.SpreadPerShot * FMath::Lerp(1.f, 0.5f, AimAlpha));
	KickBack = FMath::Min(6.f, KickBack + 3.4f);
	KickUp = FMath::Min(3.5f, KickUp + 1.3f);
}

// Kiln

void URFEKit::AdvanceKiln(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	ARFESoldier* Me = Soldier();
	ARFEFx* Fx = ARFEFx::Get(this);
	const bool bWasVenting = bVenting;
	bVenting = Heat > 0.f && (AlternateDown() || Me->Held(ERFEAction::Reload));
	if (bVenting)
	{
		if (!bWasVenting) { ARFEFx::Play2D(this, TEXT("S_Vent"), 0.8f); }
		Heat = FMath::Max(0.f, Heat - T.KilnVentPerSecond * DeltaSeconds);
		if (Fx && FMath::FRand() < DeltaSeconds * 30.f)
		{
			Fx->Puff(MuzzlePoint() - Me->GetActorForwardVector() * 25.f, FVector(0, 0, 170) + FMath::VRand() * 60.f, 4.f, 16.f, 0.5f, RFEColor::Salt(), 0.05f);
		}
	}
	if (bOverheated && Heat <= T.KilnUnlockHeat) { bOverheated = false; }

	bFlaming = TriggerDown() && !bVenting && !bOverheated;
	SetLoop(TEXT("S_FlameLoop"), bFlaming, 0.85f);
	if (!bFlaming) { return; }

	Heat += T.KilnHeatPerSecond * DeltaSeconds;
	if (Heat >= 100.f)
	{
		Heat = 100.f;
		bOverheated = true;
		ARFEFx::Play2D(this, TEXT("S_Overheat"), 0.9f);
	}
	const FVector Dir = Me->GetControlRotation().Vector();
	const FVector Muzzle = MuzzlePoint();
	FHitResult Wall;
	const float Reach = Trace(Dir, T.KilnRange, Wall) ? FVector::Dist(Muzzle, Wall.ImpactPoint) : T.KilnRange;

	FlamePuff += DeltaSeconds;
	while (FlamePuff > 0.f)
	{
		FlamePuff -= 0.014f;
		if (!Fx) { continue; }
		const float Speed = FMath::FRandRange(1300.f, 1700.f);
		const FVector D = FMath::VRandCone(Dir, FMath::DegreesToRadians(T.KilnHalfAngle * 0.62f));
		const float Life = FMath::Clamp(Reach / Speed, 0.05f, 0.5f);
		Fx->Puff(Muzzle, D * Speed + Me->GetVelocity() * 0.6f, 5.f, FMath::Lerp(8.f, 62.f, Life / 0.5f), Life, FMath::Lerp(RFEColor::Amber(), RFEColor::Hex(TEXT("FF5A1E")), FMath::FRand()), FMath::FRandRange(1.6f, 3.6f), -160.f);
	}
	if (Fx && FMath::FRand() < DeltaSeconds * 14.f) { Fx->Flash(Muzzle + Dir * FMath::Min(Reach, 260.f), RFEColor::Amber(), 3500.f, 0.14f); }

	FlameTick += DeltaSeconds;
	constexpr float Step = 0.1f;
	while (FlameTick >= Step)
	{
		FlameTick -= Step;
		const FVector Eye = Me->Eyes->GetComponentLocation();
		for (TActorIterator<ARFETarget> It(GetWorld()); It; ++It)
		{
			if (!It->IsUp()) { continue; }
			const FVector To = It->Center() - Eye;
			// Allow for the target's own width at arm's length.
			const float Slack = FMath::RadiansToDegrees(FMath::Atan2(45.f, FMath::Max(60.f, static_cast<float>(To.Size()))));
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(To.GetSafeNormal(), Dir), -1.0, 1.0)));
			if (To.Size() > T.KilnRange || Angle > T.KilnHalfAngle + Slack) { continue; }
			// Flame needs a clear path to some part of the target, from the muzzle or from the eyes.
			bool bClear = false;
			for (const FVector& Point : { It->Center(), It->Center() + FVector(0, 0, 40), It->Center() + FVector(0, 0, 80) })
			{
				FHitResult Block;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(RFEFlame), false, GetOwner());
				Params.AddIgnoredActor(*It);
				if (!GetWorld()->LineTraceSingleByChannel(Block, Eye, Point, ECC_RFEWeapon, Params)) { bClear = true; break; }
			}
			if (!bClear) { continue; }
			It->Ignite(T.KilnBurnPerSecond, T.KilnBurnTime);
			It->ApplyHit(T.KilnDamagePerSecond * Step, false);
			HitMark = FMath::Max(HitMark, 0.6f);
			bHingeMark = false;
		}
	}
	KickBack = FMath::Max(KickBack, FMath::FRandRange(0.6f, 1.5f));
}

// Spindle

void URFEKit::AdvanceSpindle(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	ARFESoldier* Me = Soldier();
	Seam = nullptr;
	float Best = T.WeldReach;
	for (TActorIterator<ARFESeam> It(GetWorld()); It; ++It)
	{
		float Distance = 0.f;
		if (It->LookedAt(Me->Eyes->GetComponentLocation(), Me->GetControlRotation().Vector(), Best, Distance)) { Seam = *It; Best = Distance; }
	}
	bWelding = Seam && TriggerDown() && !AlternateDown() && Seam->GetIntegrity() < 100.f;
	SetLoop(TEXT("S_WeldLoop"), bWelding, 0.7f);
	if (bWelding)
	{
		Seam->Weld(T.WeldPerSecond * DeltaSeconds);
		WeldPuff -= DeltaSeconds;
		if (WeldPuff <= 0.f)
		{
			WeldPuff = 0.035f;
			if (ARFEFx* Fx = ARFEFx::Get(this))
			{
				const FVector At = Seam->WeldPoint();
				Fx->Puff(At, FMath::VRand() * 160.f + FVector(0, 0, 60), 3.f, 1.5f, 0.55f, RFEColor::Amber(), 10.f, 700.f);
				Fx->Puff(At, FVector::ZeroVector, FMath::FRandRange(5.f, 11.f), 2.f, 0.05f, FLinearColor(0.75f, 0.9f, 1.f), 40.f);
				Fx->Flash(At, FLinearColor(0.7f, 0.85f, 1.f), FMath::FRandRange(500.f, 2200.f), 0.05f);
			}
		}
		KickBack = FMath::Max(KickBack, FMath::FRandRange(0.f, 0.9f));
	}
	if (AlternateDown() && Seam && !bBraced && !Seam->HasPlate() && Seam->GetIntegrity() < 100.f)
	{
		BraceHeld += DeltaSeconds;
		if (BraceHeld >= T.BraceTime)
		{
			bBraced = true;
			BraceHeld = 0.f;
			Seam->Brace(T.PlateLifetime);
		}
	}
	else { BraceHeld = 0.f; }
	if (!AlternateDown()) { bBraced = false; }
}

void URFEKit::SetLoop(const TCHAR* Sound, bool bOn, float Volume)
{
	if (!Loop) { return; }
	if (bOn && !Loop->IsPlaying())
	{
		if (USoundBase* S = ARFEFx::Sound(Sound))
		{
			Loop->SetSound(S);
			Loop->FadeIn(0.05f, Volume);
		}
	}
	else if (!bOn && Loop->IsPlaying()) { Loop->FadeOut(0.09f, 0.f); }
}

// Graybox view model. X forward, Y right, Z up from the eyes.

void URFEKit::BuildModel()
{
	TArray<USceneComponent*> Old;
	Model->GetChildrenComponents(true, Old);
	for (USceneComponent* Part : Old) { Part->DestroyComponent(); }
	MagazinePart = nullptr;
	HeatMid = nullptr;
	AActor* Me = GetOwner();
	UMaterialInstanceDynamic* Teal = RFEParts::Material(this, RFEColor::Petrol(), 0.f, 0.f, 0.55f);
	UMaterialInstanceDynamic* Dark = RFEParts::Material(this, RFEColor::Suit(), 0.f, 0.f, 0.9f);
	UMaterialInstanceDynamic* Steel = RFEParts::Material(this, FLinearColor(0.09f, 0.1f, 0.11f), 0.f, 0.f, 0.4f);
	UMaterialInstanceDynamic* Copper = RFEParts::Material(this, RFEColor::Copper(), 0.25f, 0.f, 0.35f);
	UMaterialInstanceDynamic* Bone = RFEParts::Material(this, RFEColor::Bone(), 0.f, 0.f, 0.7f);
	auto Part = [&](ERFEShape S, FVector L, FVector Size, UMaterialInstanceDynamic* M, FRotator R = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* P = RFEParts::Add(Me, Model, S, L, Size, R, M);
		P->SetCastShadow(false);
		P->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
		return P;
	};
	auto Arm = [&](FVector Hand, FVector Elbow)
	{
		const FVector Mid = (Hand + Elbow) * 0.5f;
		const FRotator R = (Hand - Elbow).Rotation();
		Part(ERFEShape::Cube, Mid, FVector(FVector::Dist(Hand, Elbow), 7.5f, 7.5f), Dark, R);
		Part(ERFEShape::Cube, Mid + R.RotateVector(FVector(0, 0, 4.2f)), FVector(13, 6.5f, 1.6f), Bone, R);
		Part(ERFEShape::Cube, Hand, FVector(9, 7, 8), Dark, R);
	};

	switch (Kind)
	{
	case ERFEKit::Tine:
		Part(ERFEShape::Cube, FVector(0, 0, 0), FVector(34, 5.2f, 7.5f), Teal);
		Part(ERFEShape::Cube, FVector(27, 0, 0.6f), FVector(24, 4.2f, 5.f), Steel);
		Part(ERFEShape::Cube, FVector(4, 0, 4.4f), FVector(30, 3.f, 1.6f), Steel);
		Part(ERFEShape::Cylinder, FVector(45, 0, 1.2f), FVector(2.4f, 2.4f, 16), Steel, FRotator(90, 0, 0));
		Part(ERFEShape::Cube, FVector(-26, 0, -1.5f), FVector(20, 4, 8), Dark);
		MagazinePart = Part(ERFEShape::Cube, FVector(4, 0, -9), FVector(7, 3.4f, 12), Steel, FRotator(8, 0, 0));
		Part(ERFEShape::Cube, FVector(-9, 0, -8), FVector(5, 3.6f, 10), Dark, FRotator(-16, 0, 0));
		// The open copper fork. Aiming puts the gap on the exact centre of view.
		Part(ERFEShape::Cube, FVector(32, -1.7f, 7.f), FVector(1.4f, 0.6f, 5.4f), Copper, FRotator(0, 0, -5));
		Part(ERFEShape::Cube, FVector(32, 1.7f, 7.f), FVector(1.4f, 0.6f, 5.4f), Copper, FRotator(0, 0, 5));
		Part(ERFEShape::Cube, FVector(32, 0, 4.6f), FVector(1.8f, 4.4f, 1.f), Copper);
		Arm(FVector(-9, 1.f, -9), FVector(-38, 12, -24));
		Arm(FVector(24, -1.5f, -4.5f), FVector(-14, -20, -26));
		break;
	case ERFEKit::Kiln:
		HeatMid = RFEParts::Material(this, RFEColor::Hex(TEXT("FF5A1E")), 0.f);
		Part(ERFEShape::Cylinder, FVector(8, 0, 0), FVector(9.5f, 9.5f, 46), Teal, FRotator(90, 0, 0));
		Part(ERFEShape::Cylinder, FVector(36, 0, 0), FVector(7, 7, 14), HeatMid, FRotator(90, 0, 0));
		Part(ERFEShape::Cone, FVector(47, 0, 0), FVector(12, 12, 13), Copper, FRotator(90, 0, 0));
		for (int32 i = 0; i < 4; ++i) { Part(ERFEShape::Cylinder, FVector(-4 + i * 9.f, 0, 0), FVector(12, 12, 2), Copper, FRotator(90, 0, 0)); }
		Part(ERFEShape::Sphere, FVector(-8, 0, -10), FVector(17, 13, 13), Bone);
		Part(ERFEShape::Cube, FVector(4, 0, 6.4f), FVector(26, 1.6f, 1.2f), HeatMid);
		Arm(FVector(-12, 2, -7), FVector(-40, 14, -24));
		Arm(FVector(20, -3, -6), FVector(-14, -22, -26));
		break;
	default:
		Part(ERFEShape::Cube, FVector(0, 0, 0), FVector(30, 11, 11), Teal);
		Part(ERFEShape::Cylinder, FVector(17, 0, 0), FVector(12, 12, 8), Steel, FRotator(90, 0, 0));
		Part(ERFEShape::Cube, FVector(30, -3.6f, 1.5f), FVector(24, 1.8f, 2.4f), Copper, FRotator(0, 5, 0));
		Part(ERFEShape::Cube, FVector(27, 3.4f, -1.5f), FVector(17, 1.8f, 2.4f), Copper, FRotator(0, -6, 0));
		Part(ERFEShape::Cube, FVector(-3, 0, 6.2f), FVector(18, 3, 1.2f), RFEParts::Material(this, RFEColor::Saffron(), 0.4f));
		Part(ERFEShape::Cylinder, FVector(-24, 3, -9), FVector(4, 4, 34), Dark, FRotator(55, 0, 0));
		Arm(FVector(-6, 5, -7), FVector(-36, 15, -24));
		// The bracing palm.
		Arm(FVector(30, -21, -3), FVector(-6, -30, -24));
		break;
	}
}

void URFEKit::AnimateModel(float DeltaSeconds)
{
	if (!Model) { return; }
	const ARFESoldier* Me = Soldier();
	const float Motion = URFEProfile::Get().CameraMotion;
	KickBack = FMath::FInterpTo(KickBack, 0.f, DeltaSeconds, 15.f);
	KickUp = FMath::FInterpTo(KickUp, 0.f, DeltaSeconds, 12.f);

	const FRotator Look = Me->GetControlRotation();
	const FRotator Turn = (Look - LastLook).GetNormalized();
	LastLook = Look;
	const float PerSecond = DeltaSeconds > 0.f ? 1.f / DeltaSeconds : 0.f;
	Sway = FMath::Vector2DInterpTo(Sway, FVector2D(FMath::Clamp(Turn.Yaw * PerSecond, -260.f, 260.f), FMath::Clamp(Turn.Pitch * PerSecond, -260.f, 260.f)) * 0.012f, DeltaSeconds, 10.f);

	// Drop the muzzle when a wall is close, unless the sight line is clear.
	FHitResult Near;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFENear), false, GetOwner());
	const FVector Eye = Me->Eyes->GetComponentLocation();
	const bool bBlocked = Kind != ERFEKit::Spindle && GetWorld()->LineTraceSingleByChannel(Near, Eye, Eye + Look.Vector() * 85.f, ECC_RFEWeapon, Params);
	const float WantLow = Me->IsVaulting() ? 1.f : Me->IsSprinting() ? 0.75f : (bBlocked && !Me->WantsPeek()) ? 0.5f : 0.f;
	Lowered = FMath::FInterpTo(Lowered, WantLow, DeltaSeconds, 11.f);

	const float Speed = Me->GetCharacterMovement() && Me->GetVelocity().Z > -50.f ? Me->SpeedXY() : 0.f;
	Bob += DeltaSeconds * (4.f + Speed * 0.017f);
	const float BobSize = FMath::Clamp(Speed / 430.f, 0.f, 1.6f) * FMath::Lerp(0.7f, 0.08f, AimAlpha) * Motion;

	const float A = FMath::InterpEaseInOut(0.f, 1.f, AimAlpha, 2.f);
	FVector Hip(50.f, 15.f, -17.f), Aimed(46.f, 0.f, -7.6f);
	if (Kind == ERFEKit::Spindle) { Hip = FVector(52.f, 16.f, -19.f); }
	if (Me->GetPeekAlpha() > 0.f) { Hip = FMath::Lerp(Hip, FVector(48.f, 12.f, -14.f), Me->GetPeekAlpha()); }
	FVector P = FMath::Lerp(Hip, Aimed, A);
	P += FVector(-KickBack, FMath::Sin(Bob) * BobSize, -FMath::Abs(FMath::Cos(Bob)) * BobSize);
	P += FVector(0, -Sway.X, -Sway.Y) * FMath::Lerp(1.f, 0.12f, A);
	P += FVector(-6.f, 3.f, -9.f) * Lowered + FVector(0, 0, -26.f) * EquipRise;
	FRotator R(KickUp * FMath::Lerp(1.f, 0.35f, A) - 24.f * Lowered - 30.f * EquipRise, -22.f * Lowered - Sway.X * 0.8f * (1.f - A), Sway.X * (1.f - A));

	if (IsReloading())
	{
		const float T = GetReloadAlpha();
		const float Dip = FMath::Sin(FMath::Clamp(T * 1.05f, 0.f, 1.f) * PI);
		P += FVector(-3.f, -2.f, -5.f) * Dip;
		R += FRotator(16.f * Dip, 0.f, 24.f * Dip);
		if (MagazinePart)
		{
			// Out, away, then a fresh one seats at three quarters.
			const float Out = T < 0.2f ? 0.f : T < 0.4f ? (T - 0.2f) / 0.2f : T < 0.6f ? 1.f : T < 0.76f ? 1.f - (T - 0.6f) / 0.16f : 0.f;
			MagazinePart->SetRelativeLocation(FVector(4, -5.f * Out, -9.f - 20.f * Out));
		}
	}
	else if (MagazinePart) { MagazinePart->SetRelativeLocation(FVector(4, 0, -9)); }

	if (HeatMid) { HeatMid->SetScalarParameterValue(TEXT("Glow"), FMath::Square(Heat / 100.f) * 9.f); }
	Model->SetRelativeLocationAndRotation(P, R);
}
