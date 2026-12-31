#include "RFESite.h"
#include "RFEVoices.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFESiege.h"
#include "RFESoldier.h"
#include "RFETargets.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	ARFEGameMode* GameOf(const AActor* A) { return A->GetWorld()->GetAuthGameMode<ARFEGameMode>(); }
	void Say(const AActor* A, const FString& Line, const FLinearColor& Color) { if (ARFEGameMode* G = GameOf(A)) { G->Say(Line, Color); } }
	bool HasPatcher(const ARFESoldier& S) { return S.Kit->GetKind() == ERFEKit::Patcher; }
	FString Key(ERFEAction A) { return URFEProfile::Get().KeyName(A); }
}

// A damaged spot

void ARFEPatch::Setup(ARFESite* InSite, float HalfDepth, bool bSkirt)
{
	Site = InSite;
	Depth = HalfDepth;
	bSloped = bSkirt;
	HalfSize = bSkirt ? FVector(44, 50, 50) : FVector(34, 50, 50);
	Looks.Add(RFEParts::Asset(this, RootComponent, TEXT("SM_Crack"), FVector(HalfDepth + (bSkirt ? 18.f : 15.f), 0, 0), FRotator(bSkirt ? 20.f : 0.f, 0, 0)));
	Looks.Add(RFEParts::Asset(this, RootComponent, TEXT("SM_Crack"), FVector(-HalfDepth - (bSkirt ? 17.f : 0.f), 0, 0), FRotator(0, 180, 0)));
	for (UStaticMeshComponent* Part : Looks)
	{
		const int32 Slot = FMath::Max(0, Part->GetMaterialIndex(TEXT("M_Weld")));
		if (!Glow) { Glow = Part->CreateDynamicMaterialInstance(Slot); }
		Part->SetMaterial(Slot, Glow);
	}
	Show(0.f);
}

void ARFEPatch::Show(float Heat)
{
	const float Now = Site && !Site->IsStanding() ? 0.f : FMath::Clamp(FMath::Max(Damage / 14.f, Scar), 0.f, 1.f);
	if (FMath::Abs(Now - Shown) > 0.01f)
	{
		Shown = Now;
		for (UStaticMeshComponent* Part : Looks)
		{
			Part->SetVisibility(Now > 0.02f);
			Part->SetRelativeScale3D(FVector(1.f, 0.45f + 0.75f * Now, 0.45f + 0.75f * Now));
		}
	}
	// An old scar is cold metal. Only fresh damage glows.
	if (Now > 0.02f && Glow) { Glow->SetScalarParameterValue(TEXT("Glow"), Damage < 0.5f ? 0.03f : 1.2f + 1.0f * FMath::Sin(GetWorld()->GetTimeSeconds() * 3.f + GetActorLocation().Y) + Heat * 6.f); }
}

bool ARFEPatch::CanWeld(const ARFESoldier&) const { return Site && (!Site->IsStanding() || Damage > 0.01f); }

void ARFEPatch::WeldFor(float DeltaSeconds, bool bOutside, float Skill)
{
	const URFETuning& T = URFETuning::Get();
	if (!Site->IsStanding()) { Site->Build(DeltaSeconds * Skill); return; }
	Site->WorkOn(*this, (bOutside ? T.RepairOutside : T.RepairInside) * Skill * DeltaSeconds);
}

FVector ARFEPatch::SparkPoint() const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bOut = Pawn && GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation()).X > 0.f;
	const float T = GetWorld()->GetTimeSeconds();
	return GetActorTransform().TransformPosition(FVector(bOut ? (bSloped ? 42.f : Depth + 19.f) : -Depth - (bSloped ? 21.f : 4.f), FMath::Sin(T * 2.3f) * 24.f, FMath::Cos(T * 1.7f) * 20.f));
}

float ARFEPatch::WeldAlpha() const { return Site->IsStanding() ? Site->StructureAlpha() : Site->BuildAlpha(); }

FString ARFEPatch::WeldLabel() const
{
	if (Site->IsStanding()) { return FString::Printf(TEXT("%s %d"), *FString(Site->GetName2()).ToUpper(), FMath::CeilToInt32(Site->GetStructure())); }
	return Site->IsContested() ? FString(TEXT("CONTESTED")) : Site->ClearAlpha() < 1.f ? FString(TEXT("CLEARING")) : FString::Printf(TEXT("REBUILD %d%%"), FMath::FloorToInt32(Site->BuildAlpha() * 100.f));
}

// The yellow box

void ARFEJunction::Setup(ARFESite* InSite)
{
	Site = InSite;
	HalfSize = FVector(26, 34, 42);
	RFEParts::Asset(this, RootComponent, TEXT("SM_Junction"), FVector::ZeroVector);
	Beacon = NewObject<UPointLightComponent>(this);
	Beacon->SetupAttachment(RootComponent);
	Beacon->SetRelativeLocation(FVector(60, 0, 20));
	Beacon->SetLightColor(RFEColor::Mint());
	Beacon->SetAttenuationRadius(600.f);
	Beacon->SetCastShadows(false);
	Beacon->SetIntensity(0.f);
	Beacon->RegisterComponent();
}

void ARFEJunction::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ARFEGameMode* Game = GameOf(this);
	const bool bReady = Game && Site && Game->Upgrades > 0 && Site->IsStanding() && Site->GetLevel() < 2;
	Beacon->SetIntensity(bReady ? 5500.f * (0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 4.f)) : Site && !Site->IsStanding() ? 1400.f : 0.f);
}

float ARFEJunction::HoldTime() const { return URFETuning::Get().InstallTime; }
bool ARFEJunction::CanUse(const ARFESoldier&) const { const ARFEGameMode* Game = GameOf(this); return Site && Game && (Game->Upgrades > 0 || !Site->IsStanding() || Site->ShieldMax() > Site->GetShield()); }

FString ARFEJunction::Refusal(const ARFESoldier& Soldier) const
{
	const ARFEGameMode* Game = GameOf(this);
	if (!HasPatcher(Soldier)) { return !Site->IsStanding() ? TEXT("Bring a Patcher to rebuild") : TEXT("Bring a Patcher"); }
	if (!Site->IsStanding()) { return FString::Printf(TEXT("Hold %s to rebuild %s"), *Key(ERFEAction::Fire), Site->GetName2()); }
	if (Game->Upgrades <= 0) { return FString::Printf(TEXT("Hold %s to recharge the shield"), *Key(ERFEAction::Fire)); }
	if (Site->GetLevel() >= 2) { return FString::Printf(TEXT("%s already has both shield levels"), Site->GetName2()); }
	return FString();
}

FString ARFEJunction::Prompt(const ARFESoldier& Soldier) const
{
	const FString No = Refusal(Soldier);
	return No.Len() > 0 ? No : FString::Printf(TEXT("Hold %s   Install shield level %d on %s"), *Key(ERFEAction::Interact), Site->GetLevel() + 1, Site->GetName2());
}

void ARFEJunction::Use(ARFESoldier&)
{
	ARFEGameMode* Game = GameOf(this);
	if (Game && Game->Upgrades > 0 && Site->Install()) { --Game->Upgrades; }
}

bool ARFEJunction::CanWeld(const ARFESoldier&) const { return Site && (!Site->IsStanding() || Site->GetShield() < Site->ShieldMax()); }

void ARFEJunction::WeldFor(float DeltaSeconds, bool, float Skill)
{
	if (!Site->IsStanding()) { Site->Build(DeltaSeconds * Skill); }
	else { Site->Recharge(URFETuning::Get().RechargePerSecond * Skill * DeltaSeconds); }
}

FVector ARFEJunction::SparkPoint() const { return GetActorTransform().TransformPosition(FVector(20, FMath::Sin(GetWorld()->GetTimeSeconds() * 2.f) * 14.f, -20)); }
float ARFEJunction::WeldAlpha() const { return !Site->IsStanding() ? Site->BuildAlpha() : Site->ShieldMax() > 0.f ? Site->GetShield() / Site->ShieldMax() : 0.f; }

FString ARFEJunction::WeldLabel() const
{
	if (!Site->IsStanding()) { return Site->IsContested() ? FString(TEXT("CONTESTED")) : Site->ClearAlpha() < 1.f ? FString(TEXT("CLEARING")) : FString::Printf(TEXT("REBUILD %d%%"), FMath::FloorToInt32(Site->BuildAlpha() * 100.f)); }
	return FString::Printf(TEXT("SHIELD %d"), FMath::FloorToInt32(Site->GetShield()));
}

// The outdoor stand

void ARFELocker::BeginPlay()
{
	Super::BeginPlay();
	HalfSize = FVector(30, 52, 60);
	RFEParts::Asset(this, RootComponent, TEXT("SM_Locker"), FVector(0, 0, -110));
	RFEParts::Asset(this, RootComponent, TEXT("SM_Spindle"), FVector(-2, -10, 4), FRotator(0, 90, 0), FVector(1.05f));
	RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(-8, 0, -20), FVector(24, 100, 180), FRotator::ZeroRotator, nullptr, true)->SetVisibility(false);
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(40, 0, 50));
	Light->SetLightColor(FLinearColor(1.f, 0.62f, 0.32f));
	Light->SetIntensity(1800.f);
	Light->SetAttenuationRadius(420.f);
	Light->SetCastShadows(false);
	Light->MaxDrawDistance = 3600.f;
	Light->RegisterComponent();
}

float ARFELocker::HoldTime() const { return URFETuning::Get().RackExchangeTime; }
FString ARFELocker::Refusal(const ARFESoldier& Soldier) const { return HasPatcher(Soldier) ? FString(TEXT("Patcher already in hand")) : FString(); }

FString ARFELocker::Prompt(const ARFESoldier& Soldier) const
{
	const FString No = Refusal(Soldier);
	return No.Len() > 0 ? No : FString::Printf(TEXT("Hold %s   Take the Patcher   Same tool as inside. No cover out here"), *Key(ERFEAction::Interact));
}

void ARFELocker::Use(ARFESoldier& Soldier)
{
	Soldier.Kit->Equip(ERFEKit::Patcher);
	ARFEFx::Play2D(this, TEXT("S_Equip"), 0.8f);
}

// The bunker

ARFESite::ARFESite()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARFESite::Setup(ARFESingingCut* InMap, int32 InSide)
{
	Map = InMap;
	Side = InSide;
	UWorld* World = GetWorld();
	const FVector C = GetActorLocation();
	auto Patch = [&](const FVector& At, float Yaw, bool bSkirt)
	{
		ARFEPatch* P = World->SpawnActor<ARFEPatch>(C + At, FRotator(0, Yaw, 0));
		P->Setup(this, bSkirt ? 18.f : 15.f, bSkirt);
		Patches.Add(P);
	};
	Patch(FVector(303, -270, 98), 0, true);
	Patch(FVector(303, -90, 98), 0, true);
	Patch(FVector(303, 90, 98), 0, true);
	for (const float Y : { -365.f, 365.f })
	{
		Patch(FVector(-130, Y, 105), Y < 0 ? -90 : 90, false);
		Patch(FVector(110, Y, 105), Y < 0 ? -90 : 90, false);
	}
	Junction = World->SpawnActor<ARFEJunction>(C + FVector(-301, 190, 118), FRotator(0, 180, 0));
	Junction->Setup(this);
	// On the side away from the trench ramp, clear of falling walls.
	World->SpawnActor<ARFELocker>(C + FVector(-600, Side * 430.f, 110), FRotator(0, 0, 0));

	Skin = RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(0, 0, 150), FVector(780, 930, 340), FRotator::ZeroRotator, RFEParts::Skin(TEXT("M_Shield")));
	Skin->SetCastShadow(false);
	for (const float Y : { -340.f, 340.f }) { Emitters.Add(RFEParts::Asset(this, RootComponent, TEXT("SM_Emitter"), FVector(250, Y, 272))); }
	// A lamp on the roof tells its state from across the field: mint, amber, or beating coral.
	Bulb = RFEParts::Material(this, RFEColor::Mint(), 6.f, 0.3f);
	RFEParts::Add(this, RootComponent, ERFEShape::Cylinder, FVector(-230, 330, 345), FVector(7, 7, 130), FRotator::ZeroRotator, RFEParts::Material(this, RFEColor::Basalt()));
	RFEParts::Add(this, RootComponent, ERFEShape::Sphere, FVector(-230, 330, 418), FVector(26), FRotator::ZeroRotator, Bulb);
	BulbLight = NewObject<UPointLightComponent>(this);
	BulbLight->SetupAttachment(RootComponent);
	BulbLight->SetRelativeLocation(FVector(-230, 330, 440));
	BulbLight->SetAttenuationRadius(700.f);
	BulbLight->SetCastShadows(false);
	BulbLight->RegisterComponent();
	WreckLook = RFEParts::Asset(this, RootComponent, TEXT("SM_Wreck"), FVector::ZeroVector);
	WreckSolid.Add(RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(-290, 0, 108), FVector(60, 160, 216), FRotator::ZeroRotator, nullptr, true));
	WreckSolid.Add(RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(290, -70, 198), FVector(24, 480, 36), FRotator::ZeroRotator, nullptr, true));
	for (const float Y : { -365.f, 365.f }) { WreckSolid.Add(RFEParts::Add(this, RootComponent, ERFEShape::Cube, FVector(85, Y, 198), FVector(256, 24, 36), FRotator::ZeroRotator, nullptr, true)); }
	for (UStaticMeshComponent* Part : WreckSolid) { Part->SetVisibility(false); }
	Restore();
}

float ARFESite::ShieldMax() const { return Level * URFETuning::Get().ShieldPerLevel; }
float ARFESite::StructureMax() const { const URFETuning& T = URFETuning::Get(); return T.BunkerStructure - Scars * T.ScarCost; }

void ARFESite::AddScar()
{
	const URFETuning& T = URFETuning::Get();
	Neglected = 0.f;
	if (Scars >= T.MostScars || Patches.Num() == 0) { return; }
	++Scars;
	// The worst spot that is not marked yet.
	ARFEPatch* Best = nullptr;
	for (ARFEPatch* P : Patches) { if (P->Scar <= 0.f && (!Best || P->Damage > Best->Damage)) { Best = P; } }
	if (Best) { Best->Scar = 0.55f; }
	Structure = FMath::Min(Structure, StructureMax());
	Say(this, FString::Printf(TEXT("%s was left too long. It will never be whole again: %.0f at most"), GetName2(), StructureMax()), RFEColor::Coral());
}

float ARFESite::ClearAlpha() const { return FMath::Clamp(Clear / URFETuning::Get().RebuildClearTime, 0.f, 1.f); }
float ARFESite::BuildAlpha() const { return FMath::Clamp(Built / URFETuning::Get().RebuildTime, 0.f, 1.f); }

void ARFESite::SetWreck(bool bOn)
{
	WreckLook->SetVisibility(bOn);
	for (UStaticMeshComponent* Part : WreckSolid) { Part->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); }
	Map->SetLamps(Side, !bOn);
}

void ARFESite::Restore()
{
	Scars = 0;
	Neglected = 0.f;
	Structure = StructureMax();
	Shield = Flash = Clear = Built = 0.f;
	Level = 0;
	HitAge = 100.f;
	bStanding = true;
	Work.Reset();
	for (ARFEPatch* P : Patches) { P->Damage = P->Scar = 0.f; P->Show(0.f); }
	SetWreck(false);
	Map->SetWorking(Side, true);
}

void ARFESite::Hit(float Amount, const FVector& At)
{
	if (!bStanding || Amount <= 0.f) { return; }
	HitAge = 0.f;
	HitAt = At;
	const float Soak = FMath::Min(Shield, Amount);
	if (Soak > 0.f)
	{
		Shield -= Soak;
		Flash = 1.f;
		if (Shield <= 0.f)
		{
			ARFEFx::Play(this, TEXT("S_ShieldDown"), GetActorLocation(), 1.f);
			Say(this, FString::Printf(TEXT("%s has lost its shield"), GetName2()), RFEColor::Mint());
		}
		else if (SoundRest <= 0.f) { SoundRest = 0.2f; ARFEFx::Play(this, TEXT("S_ShieldHit"), At, 0.7f, FMath::FRandRange(0.92f, 1.08f)); }
	}
	if (Amount > Soak) { Crumble(Amount - Soak, At); }
}

void ARFESite::Crumble(float Amount, const FVector& At)
{
	const float Before = Structure;
	const float Taken = FMath::Min(Structure, Amount);
	Structure -= Taken;
	// A spot that is already full of holes passes the damage along the wall.
	ARFEPatch* Best = nullptr;
	float BestScore = 1.e9f;
	for (ARFEPatch* P : Patches)
	{
		const float Score = FVector::Dist2D(P->GetActorLocation(), At) + P->Damage * 9.f;
		if (Score < BestScore) { Best = P; BestScore = Score; }
	}
	if (Best) { Best->Damage += Taken; }
	if (ARFEFx* Fx = ARFEFx::Get(this))
	{
		for (int32 i = 0; i < FMath::Clamp(FMath::CeilToInt32(Amount), 1, 7); ++i)
		{
			Fx->Chip(At, FMath::VRand() * 220.f + FVector(0, 0, 180), FMath::FRandRange(3.f, 3.f + Amount * 1.6f), 1.f, i % 2 ? RFEColor::Bone() * 0.5f : RFEColor::Petrol() * 0.4f);
		}
		if (Amount >= 3.f) { Fx->Smoke(At, FVector(0, 0, 110), 40.f, 190.f, 1.2f, FLinearColor(0.16f, 0.16f, 0.17f), 0.4f); }
	}
	if (SoundRest <= 0.f || Amount >= 5.f) { SoundRest = 0.35f; ARFEFx::Play(this, TEXT("S_Crack"), At, FMath::Clamp(0.3f + Amount * 0.09f, 0.3f, 1.f), FMath::FRandRange(0.9f, 1.1f)); }
	for (const float Part : { 0.5f, 0.25f })
	{
		const float Mark = Part * StructureMax();
		const bool bHalf = Part > 0.3f;
		if (Before > Mark && Structure <= Mark && Structure > 0.f)
		{
			ARFEFx::Play2D(this, TEXT("S_Alarm"), 0.8f);
			ARFEVoices::Cue(this, Side < 0 ? (bHalf ? TEXT("ReedHalf") : TEXT("ReedLow")) : (bHalf ? TEXT("BellHalf") : TEXT("BellLow")));
			Say(this, bHalf ? FString::Printf(TEXT("%s is down to half. A wall has split"), GetName2()) : FString::Printf(TEXT("%s is about to fall"), GetName2()), RFEColor::Coral());
			// Half gone, and the low corner opens. Shots come through until someone welds or braces it.
			if (bHalf && Map->Seams.IsValidIndex(Side > 0 ? 1 : 0)) { Map->Seams[Side > 0 ? 1 : 0]->Break(); }
		}
	}
	if (Structure <= 0.001f) { Collapse(); }
}

FVector ARFESite::ExitSpot(int32 Index) const
{
	// Two rows behind the bunker, clear of the hatch rubble and the trench ramp.
	const FRFENav& Ways = Map->Ways();
	int32 Found = -1;
	for (int32 Row = 0; Row < 4; ++Row)
	{
		for (int32 i = 0; i < 7; ++i)
		{
			const FVector At = GetActorLocation() + FVector(-480.f - Row * 110.f, ((i + 1) / 2) * (i % 2 ? 100.f : -100.f), 0.f);
			if (Ways.IsOpen(At) && ++Found == Index) { return At; }
		}
	}
	return GetActorLocation() + FVector(-520.f, 0, 0);
}

void ARFESite::Collapse()
{
	Structure = Shield = 0.f;
	bStanding = false;
	Clear = Built = 0.f;
	Work.Reset();
	// Everyone inside comes out alive, each to their own spot, before the walls close.
	int32 Out = 0;
	if (ARFESoldier* Me = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0)); Me && Map->ShelterAt(Me->Feet()) == Side) { Me->Eject(ExitSpot(Out++)); }
	for (TActorIterator<ARFETrooper> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive() && It->IsInside(Side)) { It->Eject(ExitSpot(Out++)); }
	}
	Map->SetWorking(Side, false);
	SetWreck(true);
	for (ARFEPatch* P : Patches) { P->Show(0.f); }
	ARFEFx::Play2D(this, TEXT("S_Collapse"), 0.9f);
	ARFEVoices::Cue(this, Side < 0 ? TEXT("ReedDown") : TEXT("BellDown"));
	Say(this, FString::Printf(TEXT("%s has fallen. Clear the ground and rebuild it with a Patcher"), GetName2()), RFEColor::Coral());
	if (ARFEFx* Fx = ARFEFx::Get(this))
	{
		for (int32 i = 0; i < 40; ++i)
		{
			const FVector At = GetActorLocation() + FVector(FMath::FRandRange(-340.f, 340.f), FMath::FRandRange(-420.f, 420.f), FMath::FRandRange(20.f, 280.f));
			Fx->Smoke(At, (At - GetActorLocation()).GetSafeNormal2D() * 240.f + FVector(0, 0, 90), 90.f, 520.f, FMath::FRandRange(1.8f, 3.6f), RFEColor::Salt() * 0.7f, 0.5f);
			Fx->Chip(At, FMath::VRand() * 420.f + FVector(0, 0, 420), FMath::FRandRange(8.f, 26.f), 1.8f, i % 2 ? RFEColor::Bone() * 0.5f : RFEColor::Petrol() * 0.4f);
		}
		Fx->Flash(GetActorLocation() + FVector(0, 0, 300), RFEColor::Amber(), 60000.f, 0.5f);
	}
}

void ARFESite::Raise()
{
	const URFETuning& T = URFETuning::Get();
	AddScar();
	bStanding = true;
	Structure = T.RebuildStructure;
	Shield = 0.f;
	Clear = Built = 0.f;
	HitAge = 100.f;
	for (ARFEPatch* P : Patches) { P->Damage = (StructureMax() - Structure) / Patches.Num(); }
	if (Map->Seams.IsValidIndex(Side > 0 ? 1 : 0)) { Map->Seams[Side > 0 ? 1 : 0]->Close(); }
	SetWreck(false);
	Map->SetWorking(Side, true);
	ARFEFx::Play2D(this, TEXT("S_Rebuilt"), 0.9f);
	ARFEVoices::Cue(this, TEXT("Rebuilt"));
	Say(this, FString::Printf(TEXT("%s stands again"), GetName2()), RFEColor::Mint());
}

bool ARFESite::Install()
{
	if (!bStanding || Level >= 2) { return false; }
	++Level;
	Shield = FMath::Min(ShieldMax(), Shield + URFETuning::Get().ShieldPerLevel);
	Flash = 1.f;
	ARFEFx::Play2D(this, TEXT("S_Rebuilt"), 0.8f, 1.2f);
	Say(this, FString::Printf(TEXT("%s shield level %d is up"), GetName2(), Level), RFEColor::Mint());
	return true;
}

void ARFESite::WorkOn(ARFEPatch& Patch, float Amount) { Work.Add({ &Patch, Amount, 0 }); }
void ARFESite::Recharge(float Amount) { Work.Add({ nullptr, Amount, 1 }); }
void ARFESite::Build(float Seconds) { Work.Add({ nullptr, Seconds, 2 }); }

ARFEPatch* ARFESite::WorstPatch() const
{
	ARFEPatch* Best = nullptr;
	for (ARFEPatch* P : Patches) { if (P->Damage > 0.01f && (!Best || P->Damage > Best->Damage)) { Best = P; } }
	return Best;
}

void ARFESite::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Map) { return; }
	const URFETuning& T = URFETuning::Get();
	HitAge += DeltaSeconds;
	SoundRest = FMath::Max(0.f, SoundRest - DeltaSeconds);
	{
		const int32 Now = Need();
		const FLinearColor C = Now == 2 ? RFEColor::Coral() : Now == 1 ? RFEColor::Saffron() : RFEColor::Mint();
		const float Beat = Now == 2 ? 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 8.f) : Now == 1 ? 0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 3.f) : 0.6f;
		Bulb->SetVectorParameterValue(TEXT("Color"), C);
		Bulb->SetScalarParameterValue(TEXT("Glow"), 12.f * Beat);
		BulbLight->SetLightColor(C);
		BulbLight->SetIntensity(4200.f * Beat);
	}
	Flash = FMath::Max(0.f, Flash - DeltaSeconds * 2.2f);
	Neglected = bStanding && StructureAlpha() < 0.34f ? Neglected + DeltaSeconds : 0.f;
	if (Neglected >= T.ScarTime) { AddScar(); }

	// Each extra pair of hands helps less than the one before.
	const float Share = Work.Num() >= 3 ? T.ThreeBuilders / Work.Num() : Work.Num() == 2 ? T.TwoBuilders / 2.f : 1.f;
	if (!bStanding)
	{
		// Anything hostile on the footprint freezes the work. Three clear seconds in a row start it again.
		bool bEnemy = false;
		for (TActorIterator<ARFETarget> It(GetWorld()); It && !bEnemy; ++It)
		{
			const FVector D = It->GetActorLocation() - GetActorLocation();
			bEnemy = It->IsUp() && FMath::Abs(D.X) < 560.f && FMath::Abs(D.Y) < 640.f && FMath::Abs(D.Z) < 320.f;
		}
		Clear = bEnemy ? -0.001f : FMath::Max(0.f, Clear) + DeltaSeconds;
		if (Clear >= T.RebuildClearTime) { for (const FWork& W : Work) { if (W.Kind == 2) { Built += W.Amount * Share; } } }
		if (Built >= T.RebuildTime) { Raise(); }
	}
	else
	{
		for (const FWork& W : Work)
		{
			if (W.Kind == 1) { Shield = FMath::Min(ShieldMax(), Shield + W.Amount * Share); }
			if (W.Kind != 0) { continue; }
			float Left = FMath::Min(W.Amount * Share, StructureMax() - Structure);
			Structure += Left;
			// This spot first, then whatever else is broken, so no weld is wasted.
			for (ARFEPatch* P = W.Patch; P && Left > 0.f; P = WorstPatch())
			{
				const float Fix = FMath::Min(P->Damage, Left);
				P->Damage -= Fix;
				Left -= Fix;
				if (P->Damage <= 0.01f) { P->Damage = 0.f; }
				if (Fix <= 0.f && WorstPatch() == P) { break; }
			}
			if (Structure > StructureMax() - 0.01f) { Structure = StructureMax(); for (ARFEPatch* P : Patches) { P->Damage = 0.f; } }
		}
	}
	const bool bWorked = Work.Num() > 0;
	Work.Reset();

	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bInside = Pawn && Map->ShelterAt(Pawn->GetActorLocation() - FVector(0, 0, 90)) == Side;
	Skin->SetVisibility(bStanding && (Shield > 0.f || Flash > 0.f));
	Skin->SetCustomPrimitiveDataFloat(0, (bInside ? 0.25f : 1.f) * (ShieldMax() > 0.f ? 0.4f + 0.6f * Shield / ShieldMax() : 0.f));
	Skin->SetCustomPrimitiveDataFloat(1, Flash * (bInside ? 0.3f : 0.8f));
	for (int32 i = 0; i < Emitters.Num(); ++i) { Emitters[i]->SetVisibility(bStanding && Level > i); }

	ARFEFx* Fx = ARFEFx::Get(this);
	for (ARFEPatch* P : Patches)
	{
		P->Show(bWorked ? 0.4f : 0.f);
		if (!bStanding || P->Damage < 6.f || !Fx) { continue; }
		P->Smoke += DeltaSeconds * FMath::Clamp(P->Damage / 6.f, 1.f, 4.f);
		if (P->Smoke > 0.5f)
		{
			P->Smoke = FMath::FRandRange(-0.3f, 0.2f);
			const FVector At = P->GetActorTransform().TransformPosition(FVector(50, FMath::FRandRange(-20.f, 20.f), 20));
			Fx->Smoke(At, FVector(0, 0, 120) + FMath::VRand() * 20.f, 25.f, 190.f, 2.4f, FLinearColor(0.09f, 0.09f, 0.10f), 0.35f);
			if (FMath::FRand() < 0.4f) { for (int32 i = 0; i < 4; ++i) { Fx->Spark(At, FMath::VRand() * 160.f, 0.9f, 0.6f, RFEColor::Amber(), 9.f); } }
		}
	}
	if (!bStanding && Fx)
	{
		Puff += DeltaSeconds;
		if (Puff > 0.22f)
		{
			Puff = 0.f;
			Fx->Smoke(GetActorLocation() + FVector(FMath::FRandRange(-260.f, 260.f), FMath::FRandRange(-330.f, 330.f), 290), FVector(30, 20, 170), 90.f, 420.f, 3.f, FLinearColor(0.07f, 0.07f, 0.08f), 0.4f);
		}
	}
}
