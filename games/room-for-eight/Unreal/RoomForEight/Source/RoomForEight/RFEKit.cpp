#include "RFEKit.h"
#include "RoomForEight.h"
#include "RFEWorks.h"
#include "RFEWeather.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFEGrenade.h"
#include "RFELane.h"
#include "RFESiege.h"
#include "RFEVoices.h"
#include "RFESoldier.h"
#include "RFETargets.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

/** Training from the radio makes every weld faster. */
static float WeldBoost(const UObject* Context)
{
	const ARFEGameMode* G = Context->GetWorld()->GetAuthGameMode<ARFEGameMode>();
	return G && G->GetSiege() ? G->GetSiege()->WeldBoost() : 1.f;
}

URFEKit::URFEKit() { PrimaryComponentTick.bCanEverTick = false; }
ARFESoldier* URFEKit::Soldier() const { return CastChecked<ARFESoldier>(GetOwner()); }

const TCHAR* URFEKit::Name(ERFEKit InKind)
{
	switch (InKind)
	{
	case ERFEKit::Rattler: return TEXT("Rattler");
	case ERFEKit::Scorcher: return TEXT("Scorcher");
	default: return TEXT("Patcher");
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
	Equip(ERFEKit::Rattler);
}

void URFEKit::Equip(ERFEKit InKind)
{
	Interrupt();
	Kind = InKind;
	if (Soldier()->IsSupplied()) { Resupply(); }
	EquipRise = 1.f;
	AimAlpha = 0.f;
	BuildModel();
}

void URFEKit::Issue()
{
	Magazine = URFETuning::Get().RattlerMagazine;
	Heat = 0.f;
	bOverheated = false;
	ReloadLeft = 0.f;
	ResupplyNote = Refill = ThrowRest = 0.f;
	for (int32 i = 0; i < 3; ++i) { Pouch[i] = GrenadesFor(static_cast<ERFEKit>(i)); }
	Resupply();
}

void URFEKit::Resupply()
{
	Reserve = URFETuning::Get().RattlerReserve;
	Fuel = URFETuning::Get().ScorcherFuelSeconds;
}

float URFEKit::GetFuel() const { return FMath::Clamp(Fuel / FMath::Max(0.1f, URFETuning::Get().ScorcherFuelSeconds), 0.f, 1.f); }

bool URFEKit::IsSpent() const
{
	return !bSupplied && ((Kind == ERFEKit::Rattler && Magazine <= 0 && Reserve <= 0) || (Kind == ERFEKit::Scorcher && Fuel <= 0.f));
}

void URFEKit::Interrupt()
{
	ReloadLeft = 0.f;
	bFlaming = bVenting = bWelding = bMending = false;
	Patient = nullptr;
	BraceHeld = 0.f;
	SetLoop(nullptr, false, 0.f);
}

bool URFEKit::TriggerDown() const { return Soldier()->Held(ERFEAction::Fire) && !Soldier()->IsVaulting() && !Soldier()->IsExchanging() && EquipRise < 0.35f; }
bool URFEKit::AlternateDown() const { return Soldier()->Held(ERFEAction::Alternate) && !Soldier()->IsVaulting() && !Soldier()->IsExchanging(); }
bool URFEKit::WantsAim() const { return Kind == ERFEKit::Rattler && AlternateDown() && !IsReloading() && !Soldier()->IsDown(); }

bool URFEKit::IsBusy() const
{
	return (Kind == ERFEKit::Rattler && TriggerDown() && !IsReloading() && Magazine > 0) || bFlaming || bVenting || bWelding || bMending || BraceHeld > 0.f;
}

float URFEKit::GetReloadAlpha() const { return IsReloading() ? 1.f - ReloadLeft / URFETuning::Get().RattlerReloadTime : 0.f; }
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
	if (Kind != ERFEKit::Rattler || IsReloading() || (Reserve <= 0 && !bSupplied) || Magazine >= URFETuning::Get().RattlerMagazine) { return; }
	ReloadLeft = URFETuning::Get().RattlerReloadTime;
	// The latch in the sound was cut for 1.5 seconds and follows the tuned time.
	ARFEFx::Play2D(this, TEXT("S_Reload"), 0.8f, 1.5f / FMath::Max(0.5f, URFETuning::Get().RattlerReloadTime));
}

void URFEKit::NoteKill() { KillMark = 1.f; ARFEFx::Play2D(this, TEXT("S_Kill"), 0.6f, FMath::FRandRange(0.97f, 1.03f)); }

int32 URFEKit::GrenadesFor(ERFEKit InKind) { const URFETuning& T = URFETuning::Get(); return InKind == ERFEKit::Rattler ? T.RattlerGrenades : InKind == ERFEKit::Scorcher ? T.ScorcherGrenades : 0; }

bool URFEKit::Throw()
{
	const URFETuning& T = URFETuning::Get();
	ARFESoldier* Me = Soldier();
	int32& Left = Pouch[static_cast<int32>(Kind)];
	if (ThrowRest > 0.f || Me->IsDown() || Me->IsVaulting() || Me->IsExchanging()) { return false; }
	const FVector Eye = Me->Eyes->GetComponentLocation();
	const FVector Look = Me->GetControlRotation().Vector();
	// A little above the sight line, but flat enough to pass the firing slit from a peek.
	const FVector Dir = (Look + FVector(0, 0, Me->GetPeekAlpha() > 0.5f ? 0.05f : 0.16f)).GetSafeNormal();
	FHitResult Near;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFEThrow), false, GetOwner());
	const bool bWall = GetWorld()->SweepSingleByChannel(Near, Eye, Eye + Dir * 170.f, FQuat::Identity, ECC_RFEWeapon, FCollisionShape::MakeSphere(ARFEGrenade::Size), Params) && !Cast<ARFETarget>(Near.GetActor());
	if (Left <= 0 || (bWall && Look.Z > -0.5f)) { ThrowRest = 0.3f; ARFEFx::Play2D(this, TEXT("S_Deny"), 0.5f); return false; }
	--Left;
	ThrowRest = T.GrenadeRest;
	KickBack = FMath::Max(KickBack, 4.f);
	KickUp = FMath::Max(KickUp, 2.5f);
	ARFEGrenade::Throw(*Me, Eye + Dir * 45.f, Dir * T.GrenadeSpeed + Me->GetVelocity() * 0.5f, 1.f, true);
	ARFEFx::Play2D(this, TEXT("S_Throw"), 0.7f, FMath::FRandRange(0.95f, 1.06f));
	return true;
}

void URFEKit::Advance(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	HitMark = FMath::Max(0.f, HitMark - DeltaSeconds * 4.5f);
	KillMark = FMath::Max(0.f, KillMark - DeltaSeconds * 2.6f);
	Cooldown -= DeltaSeconds;
	ResupplyNote = FMath::Max(0.f, ResupplyNote - DeltaSeconds);
	const bool bWasSupplied = bSupplied;
	bSupplied = Soldier()->IsSupplied();
	if (bSupplied)
	{
		// Spares are topped up on the way in and stay full for the way out.
		if (!bWasSupplied && (Reserve < T.RattlerReserve || Fuel < T.ScorcherFuelSeconds * 0.98f))
		{
			ResupplyNote = 2.f;
			ARFEFx::Play2D(this, TEXT("S_Resupply"), 0.6f);
		}
		Resupply();
		Refill += DeltaSeconds;
		if (Refill >= T.GrenadeRefill)
		{
			Refill = 0.f;
			for (int32 i = 0; i < 3; ++i) { Pouch[i] = FMath::Min(Pouch[i] + 1, GrenadesFor(static_cast<ERFEKit>(i))); }
		}
	}
	else { Refill = 0.f; }
	ThrowRest = FMath::Max(0.f, ThrowRest - DeltaSeconds);
	EquipRise = FMath::FInterpTo(EquipRise, 0.f, DeltaSeconds, 9.f);
	AimAlpha = FMath::FInterpConstantTo(AimAlpha, WantsAim() ? 1.f : 0.f, DeltaSeconds, 1.f / T.AimTime);
	// Heat leaves at one steady rate in every kit, so a short burst is forgiven at once and a long one is not.
	SinceFlame = bFlaming ? 0.f : SinceFlame + DeltaSeconds;
	if (!bVenting && SinceFlame > T.ScorcherCoolDelay) { Heat = FMath::Max(0.f, Heat - T.ScorcherCoolPerSecond * DeltaSeconds); }
	if (ARFEMountedGun* Mount = Soldier()->GetMount())
	{
		// Both hands are on the outpost's gun. The kit hangs out of sight.
		Interrupt();
		if (Model) { Model->SetVisibility(false, true); }
		Mount->Work(*Soldier(), Soldier()->Held(ERFEAction::Fire), DeltaSeconds);
		return;
	}
	if (Model && !Model->IsVisible()) { Model->SetVisibility(true, true); EquipRise = 1.f; }
	switch (Kind)
	{
	case ERFEKit::Rattler: AdvanceRattler(DeltaSeconds); break;
	case ERFEKit::Scorcher: AdvanceScorcher(DeltaSeconds); break;
	default: AdvancePatcher(DeltaSeconds); break;
	}
	AnimateModel(DeltaSeconds);
}

// Rattler

void URFEKit::AdvanceRattler(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	Bloom = FMath::Max(0.f, Bloom - DeltaSeconds * 2.6f);
	if (IsReloading())
	{
		ReloadLeft -= DeltaSeconds;
		if (ReloadLeft <= 0.f)
		{
			ReloadLeft = 0.f;
			// Whatever supplies the soldier at this moment pays for the rounds. Doorways change that, never the timer.
			const int32 Missing = T.RattlerMagazine - Magazine;
			const int32 Take = bSupplied ? Missing : FMath::Min(Missing, Reserve);
			Magazine += Take;
			if (!bSupplied) { Reserve -= Take; }
		}
		return;
	}
	// An empty rifle reloads itself, trigger or no trigger, unless the player prefers to do it.
	if (URFEProfile::Get().bAutoReload && Magazine <= 0 && (Reserve > 0 || bSupplied) && !Soldier()->IsExchanging() && !Soldier()->IsVaulting())
	{
		BurstIndex = 0;
		Reload();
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
		return;
	}
	// Catch up inside long frames so the rate of fire does not depend on frame rate.
	Cooldown = FMath::Max(Cooldown, -2.f * T.RattlerInterval);
	while (Cooldown <= 0.f && Magazine > 0)
	{
		FireRattler();
		Cooldown += T.RattlerInterval;
	}
}

void URFEKit::FireRattler()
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
			Target->bByPlayer = true;
			Target->ApplyHit(T.RattlerDamage, bHingeMark);
			bPlateMark = Target->WasArmoured();
			if (bPlateMark) { bHingeMark = false; }
			HitMark = 1.f;
			++ShotsHit;
			ARFEFx::Play2D(this, bHingeMark ? TEXT("S_HitHinge") : TEXT("S_HitBody"), 0.55f);
			if (Fx) { Fx->Impact(Hit.ImpactPoint, Hit.ImpactNormal, bHingeMark ? RFEColor::Bone() : RFEColor::Coral(), 5); }
		}
		else
		{
			if (Fx) { Fx->Impact(Hit.ImpactPoint, Hit.ImpactNormal, RFEColor::Salt(), 4); Fx->Mark(Hit.ImpactPoint, Hit.ImpactNormal, FMath::FRandRange(6.f, 10.f), ERFEMark::Shot); }
			ARFEFx::Play(this, TEXT("S_Impact"), Hit.ImpactPoint, 0.5f, FMath::FRandRange(0.85f, 1.2f));
		}
	}
	if (Fx)
	{
		if (FVector::Dist(Muzzle, End) > 300.f) { Fx->Streak(Muzzle + (End - Muzzle).GetSafeNormal() * 60.f, End, 1.3f, 0.06f, RFEColor::Amber(), 9.f); }
		Fx->Flash(Muzzle, RFEColor::Amber(), 5200.f, 0.06f);
		const FVector Out = Me->GetVelocity();
		Fx->Fire(Muzzle + Dir * 5.f, Out + Dir * 60.f, FMath::FRandRange(17.f, 25.f), 30.f, 0.055f, 9.f);
		Fx->Fire(Muzzle + Dir * 15.f, Out + Dir * 160.f, 10.f, 18.f, 0.05f, 7.f);
		for (int32 i = 0; i < 3; ++i) { Fx->Spark(Muzzle, (Dir + FMath::VRand() * 0.35f) * FMath::FRandRange(400.f, 900.f), 0.7f, 0.12f, RFEColor::Amber(), 8.f); }
		Fx->Smoke(Muzzle + Dir * 12.f, Out * 0.7f + Dir * 110.f + FVector(0, 0, 25), 6.f, 42.f, 0.6f, FLinearColor(0.5f, 0.5f, 0.52f), 0.16f);
		Fx->Case(Me->Eyes->GetComponentTransform().TransformPosition(FVector(38, 11, -9)), Out + Me->GetActorRightVector() * FMath::FRandRange(130.f, 210.f) + FVector(0, 0, FMath::FRandRange(130.f, 190.f)), Me->Feet().Z);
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

// Scorcher

void URFEKit::AdvanceScorcher(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	ARFESoldier* Me = Soldier();
	ARFEFx* Fx = ARFEFx::Get(this);
	const bool bWasVenting = bVenting;
	bVenting = Heat > 0.f && (AlternateDown() || Me->Held(ERFEAction::Reload));
	if (bVenting)
	{
		if (!bWasVenting) { ARFEFx::Play2D(this, TEXT("S_Vent"), 0.8f); }
		Heat = FMath::Max(0.f, Heat - T.ScorcherVentPerSecond * DeltaSeconds);
		if (Fx && FMath::FRand() < DeltaSeconds * 30.f)
		{
			Fx->Smoke(MuzzlePoint() - Me->GetActorForwardVector() * 25.f, FVector(0, 0, 190) + FMath::VRand() * 70.f, 6.f, 48.f, 0.8f, RFEColor::Salt(), 0.35f);
		}
	}
	if (bOverheated && Heat <= T.ScorcherUnlockHeat) { bOverheated = false; }

	if (TriggerDown() && Fuel <= 0.f && !bSupplied)
	{
		if (!bDryClick) { bDryClick = true; ARFEFx::Play2D(this, TEXT("S_Dry"), 0.7f); }
	}
	else if (!TriggerDown()) { bDryClick = false; }
	bFlaming = TriggerDown() && !bVenting && !bOverheated && (Fuel > 0.f || bSupplied);
	SetLoop(TEXT("S_FlameLoop"), bFlaming, 0.85f);
	if (!bFlaming) { return; }

	Heat += T.ScorcherHeatPerSecond * DeltaSeconds;
	if (!bSupplied) { Fuel = FMath::Max(0.f, Fuel - DeltaSeconds); }
	if (Heat >= 100.f)
	{
		Heat = 100.f;
		bOverheated = true;
		ARFEFx::Play2D(this, TEXT("S_Overheat"), 0.9f);
	}
	const FVector Dir = Me->GetControlRotation().Vector();
	const FVector Muzzle = MuzzlePoint();
	FHitResult Wall;
	const float Reach = Trace(Dir, T.ScorcherRange, Wall) ? FVector::Dist(Muzzle, Wall.ImpactPoint) : T.ScorcherRange;

	FlamePuff += DeltaSeconds;
	while (FlamePuff > 0.f)
	{
		FlamePuff -= 0.014f;
		if (!Fx) { continue; }
		const float Speed = FMath::FRandRange(1300.f, 1700.f);
		const FVector D = FMath::VRandCone(Dir, FMath::DegreesToRadians(T.ScorcherHalfAngle * 0.5f));
		const float Life = FMath::Clamp(Reach / Speed, 0.05f, 0.5f);
		// Narrow and hot at the port, wide and torn at the far end.
		Fx->Fire(Muzzle + D * 12.f, D * Speed + Me->GetVelocity() * 0.6f + FVector(0, 0, 40), 13.f, FMath::Lerp(40.f, 170.f, Life / 0.5f), Life * 1.15f, FMath::FRandRange(1.1f, 2.0f));
		if (FMath::FRand() < 0.16f) { Fx->Spark(Muzzle, D * Speed * 0.8f + FMath::VRand() * 120.f, 1.2f, 0.6f, RFEColor::Amber(), 8.f, 500.f); }
		if (FMath::FRand() < 0.14f) { Fx->Smoke(Muzzle + D * Reach * FMath::FRandRange(0.6f, 1.f), D * 160.f + FVector(0, 0, 190), 60.f, 260.f, 1.5f, FLinearColor(0.05f, 0.05f, 0.055f), 0.28f); }
	}
	if (Fx && FMath::FRand() < DeltaSeconds * 18.f) { Fx->Flash(Muzzle + Dir * FMath::Min(Reach * 0.6f, 300.f), RFEColor::Amber(), 9000.f, 0.14f); }

	// On wet ground it hisses, and steam comes off whatever it touches.
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	const ARFEWeather* Sky = Game && Game->GetSiege() ? Game->GetSiege()->GetWeather() : nullptr;
	if (Fx && Sky && Sky->GetWet() > 0.3f)
	{
		const FVector End = Muzzle + Dir * Reach;
		if (FMath::FRand() < DeltaSeconds * (12.f + 20.f * Sky->GetRain())) { Fx->Smoke(FMath::Lerp(Muzzle, End, FMath::FRandRange(0.35f, 1.f)) + FMath::VRand() * 50.f, Dir * 60.f + FVector(0, 0, 150), 40.f, 260.f, 2.f, FLinearColor(0.44f, 0.46f, 0.46f), 0.20f + 0.14f * Sky->GetRain()); }
		if (FMath::FRand() < DeltaSeconds * 2.4f) { ARFEFx::Play(this, TEXT("S_Hiss"), End, 0.7f, FMath::FRandRange(0.8f, 1.2f)); }
	}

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
			if (To.Size() > T.ScorcherRange || Angle > T.ScorcherHalfAngle + Slack) { continue; }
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
			It->Ignite(T.ScorcherBurnPerSecond, T.ScorcherBurnTime);
			It->bByPlayer = true;
			It->ApplyHit(T.ScorcherDamagePerSecond * Step * It->BurnScale(), false);
			bPlateMark = It->WasArmoured();
			HitMark = FMath::Max(HitMark, 0.6f);
			bHingeMark = false;
		}
	}
	KickBack = FMath::Max(KickBack, FMath::FRandRange(0.6f, 1.5f));
}

// Patcher

void URFEKit::AdvancePatcher(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	ARFESoldier* Me = Soldier();
	Work = nullptr;
	float Best = T.WeldReach;
	for (TActorIterator<ARFEInteractable> It(GetWorld()); It; ++It)
	{
		float Distance = 0.f;
		if (It->CanWeld(*Me) && It->LookedAt(Me->Eyes->GetComponentLocation(), Me->GetControlRotation().Vector(), Best, Distance)) { Work = *It; Best = Distance; }
	}
	ARFESeam* Seam = GetSeam();
	// A wounded soldier in reach comes before the wall behind them.
	Patient = nullptr;
	if (const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>(); Game && Game->GetSiege() && Game->GetSiege()->IsOn())
	{
		ARFETrooper* Near = Game->GetSiege()->Pointed();
		if (Near && Near->GetHealth() < 100.f && FVector::Dist(Near->Chest(), Me->Eyes->GetComponentLocation()) < T.PatchReach) { Patient = Near; Work = nullptr; }
	}
	bMending = Patient && TriggerDown();
	if (bMending)
	{
		Patient->Patch(T.PatchPerSecond * DeltaSeconds);
		if (Patient->GetHealth() >= 100.f) { ARFEVoices::Cue(this, TEXT("Thanks"), Patient); }
		GetWorld()->GetAuthGameMode<ARFEGameMode>()->GetSiege()->Credit(DeltaSeconds);
		WeldPuff -= DeltaSeconds;
		if (ARFEFx* Fx = ARFEFx::Get(this); Fx && WeldPuff <= 0.f)
		{
			WeldPuff = 0.05f;
			const FVector At = Patient->Chest() + FMath::VRand() * 16.f - Me->GetActorForwardVector() * 22.f;
			for (int32 i = 0; i < 3; ++i) { Fx->Spark(At, FMath::VRand() * 70.f + FVector(0, 0, 130), FMath::FRandRange(0.8f, 1.5f), FMath::FRandRange(0.4f, 0.8f), RFEColor::Mint(), 7.f, -60.f); }
			Fx->Flash(At, RFEColor::Mint(), 1400.f, 0.08f);
		}
	}
	bWelding = Work && TriggerDown() && !AlternateDown() && Work->WeldAlpha() < 1.f;
	SetLoop(TEXT("S_WeldLoop"), bWelding || bMending, bMending ? 0.4f : 0.7f);
	if (bWelding)
	{
		Work->WeldFor(DeltaSeconds, Me->GetShelter() == 0, WeldBoost(this));
		if (ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>(); Game && Game->GetSiege()) { Game->GetSiege()->Credit(DeltaSeconds); }
		WeldPuff -= DeltaSeconds;
		if (WeldPuff <= 0.f)
		{
			WeldPuff = 0.035f;
			if (ARFEFx* Fx = ARFEFx::Get(this))
			{
				const FVector At = Work->SparkPoint();
				for (int32 i = 0; i < 3; ++i) { Fx->Spark(At, FMath::VRand() * FMath::FRandRange(90.f, 280.f) + FVector(0, 0, 90) - Me->GetActorForwardVector() * 60.f, FMath::FRandRange(0.6f, 1.3f), FMath::FRandRange(0.3f, 0.8f), RFEColor::Amber(), 12.f); }
				Fx->Spark(At, FVector::ZeroVector, FMath::FRandRange(9.f, 17.f), 0.06f, FLinearColor(0.65f, 0.82f, 1.f), 14.f, 0.f);
				Fx->Smoke(At, FVector(0, 0, 90) + FMath::VRand() * 20.f, 5.f, 45.f, 1.1f, FLinearColor(0.35f, 0.36f, 0.38f), 0.14f);
				Fx->Flash(At, FLinearColor(0.7f, 0.85f, 1.f), FMath::FRandRange(700.f, 3000.f), 0.05f);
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

ARFESeam* URFEKit::GetSeam() const { return Cast<ARFESeam>(Work.Get()); }
FVector URFEKit::WeldPoint() const { return Work ? Work->SparkPoint() : MuzzlePoint(); }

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

// View model. X forward, Y right, Z up from the eyes. Meshes come from Tools/make_art.py in the same space.

void URFEKit::BuildModel()
{
	TArray<USceneComponent*> Old;
	Model->GetChildrenComponents(true, Old);
	for (USceneComponent* Part : Old) { Part->DestroyComponent(); }
	MagazinePart = nullptr;
	HeatMid = nullptr;
	auto Part = [this](const TCHAR* Name, FVector At = FVector::ZeroVector, FRotator Turn = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* P = RFEParts::Asset(GetOwner(), Model, Name, At, Turn);
		P->SetCastShadow(false);
		P->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
		return P;
	};
	switch (Kind)
	{
	case ERFEKit::Rattler:
		// Aiming puts the gap in the copper fork on the exact centre of view.
		Part(TEXT("SM_Tine"));
		MagazinePart = Part(TEXT("SM_TineMagazine"), FVector(4, 0, -9));
		Part(TEXT("SM_TineArms"));
		break;
	case ERFEKit::Scorcher:
	{
		UStaticMeshComponent* Body = Part(TEXT("SM_Kiln"));
		HeatMid = Body->CreateDynamicMaterialInstance(FMath::Max(0, Body->GetMaterialIndex(TEXT("M_Heat"))));
		Part(TEXT("SM_KilnArms"));
		break;
	}
	default:
		Part(TEXT("SM_Spindle"));
		Part(TEXT("SM_SpindleArms"));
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
	const bool bBlocked = Kind != ERFEKit::Patcher && GetWorld()->LineTraceSingleByChannel(Near, Eye, Eye + Look.Vector() * 85.f, ECC_RFEWeapon, Params);
	const float WantLow = Me->IsVaulting() ? 1.f : Me->IsSprinting() ? 0.75f : (bBlocked && !Me->WantsPeek()) ? 0.5f : 0.f;
	Lowered = FMath::FInterpTo(Lowered, WantLow, DeltaSeconds, 11.f);

	const float Speed = Me->GetCharacterMovement() && Me->GetVelocity().Z > -50.f ? Me->SpeedXY() : 0.f;
	Bob += DeltaSeconds * (4.f + Speed * 0.017f);
	const float BobSize = FMath::Clamp(Speed / 430.f, 0.f, 1.6f) * FMath::Lerp(0.7f, 0.08f, AimAlpha) * Motion;

	const float A = FMath::InterpEaseInOut(0.f, 1.f, AimAlpha, 2.f);
	FVector Hip(50.f, 15.f, -17.f), Aimed(46.f, 0.f, -7.6f);
	if (Kind == ERFEKit::Patcher) { Hip = FVector(52.f, 16.f, -19.f); }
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

	if (HeatMid) { HeatMid->SetScalarParameterValue(TEXT("Glow"), 0.05f + FMath::Square(Heat / 100.f) * 9.f); }
	Model->SetRelativeLocationAndRotation(P, R);
}
