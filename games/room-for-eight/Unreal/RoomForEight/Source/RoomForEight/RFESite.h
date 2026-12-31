#pragma once

#include "CoreMinimal.h"
#include "RFELane.h"
#include "RFESite.generated.h"

class ARFESite;

/** One damaged spot on a bunker wall. A Patcher works on it from either side. */
UCLASS(NotPlaceable)
class ARFEPatch : public ARFEInteractable
{
	GENERATED_BODY()

public:
	/** Out is the wall's outward axis. SkirtOffset moves the outer look onto a sloped skirt. */
	void Setup(ARFESite* InSite, float HalfDepth, bool bSkirt);
	virtual bool CanUse(const ARFESoldier& Soldier) const override { return false; }
	virtual bool CanWeld(const ARFESoldier& Soldier) const override;
	virtual void WeldFor(float DeltaSeconds, bool bOutside, float Skill) override;
	virtual FVector SparkPoint() const override;
	virtual float WeldAlpha() const override;
	virtual FString WeldLabel() const override;
	void Show(float Heat);
	/** Structure missing here. */
	float Damage = 0.f;
	/** How much of the look stays for good. */
	float Scar = 0.f;
	float Smoke = 0.f;

private:
	UPROPERTY(Transient) TObjectPtr<ARFESite> Site;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Looks;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Glow;
	float Shown = -1.f, Depth = 0.f;
	bool bSloped = false;
};

/** The yellow box on the outside wall. Recharges the shield, takes new shield levels and starts a rebuild. */
UCLASS(NotPlaceable)
class ARFEJunction : public ARFEInteractable
{
	GENERATED_BODY()

public:
	void Setup(ARFESite* InSite);
	virtual void Tick(float DeltaSeconds) override;
	virtual float HoldTime() const override;
	virtual bool CanUse(const ARFESoldier& Soldier) const override;
	virtual FString Refusal(const ARFESoldier& Soldier) const override;
	virtual FString Prompt(const ARFESoldier& Soldier) const override;
	virtual void Use(ARFESoldier& Soldier) override;
	virtual bool CanWeld(const ARFESoldier& Soldier) const override;
	virtual void WeldFor(float DeltaSeconds, bool bOutside, float Skill) override;
	virtual FVector SparkPoint() const override;
	virtual float WeldAlpha() const override;
	virtual FString WeldLabel() const override;

private:
	UPROPERTY(Transient) TObjectPtr<ARFESite> Site;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Beacon;
};

/** An outdoor stand that always holds a Patcher, so a fallen bunker can be raised again. Nobody is protected here. */
UCLASS(NotPlaceable)
class ARFELocker : public ARFEInteractable
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual float HoldTime() const override;
	virtual FString Refusal(const ARFESoldier& Soldier) const override;
	virtual FString Prompt(const ARFESoldier& Soldier) const override;
	virtual void Use(ARFESoldier& Soldier) override;
};

/** One bunker's health, shield, damage, collapse and rebuild. */
UCLASS(NotPlaceable)
class ARFESite : public AActor
{
	GENERATED_BODY()

public:
	ARFESite();
	virtual void Tick(float DeltaSeconds) override;
	void Setup(ARFESingingCut* InMap, int32 InSide);
	/** Whole again, no shield. */
	void Restore();

	/** Shield first, the rest to the structure at the nearest spot. */
	void Hit(float Amount, const FVector& At);
	bool IsStanding() const { return bStanding; }
	float GetStructure() const { return Structure; }
	/** What it can be mended to. Every scar takes a little off for the rest of the level. */
	float StructureMax() const;
	float StructureAlpha() const { return Structure / StructureMax(); }
	int32 GetScars() const { return Scars; }
	void AddScar();
	float GetShield() const { return Shield; }
	float ShieldMax() const;
	int32 GetLevel() const { return Level; }
	int32 GetSide() const { return Side; }
	const TCHAR* GetName2() const { return Side < 0 ? TEXT("Reed") : TEXT("Bell"); }
	float SinceHit() const { return HitAge; }
	/** 0 fine, 1 worth a repair, 2 urgent. */
	int32 Need() const { return !bStanding || StructureAlpha() <= 0.35f ? 2 : StructureAlpha() < 0.75f || (Level > 0 && Shield < ShieldMax() * 0.35f) ? 1 : 0; }
	FVector LastHitAt() const { return HitAt; }

	/** Work from builders, summed at the end of the frame with the builder rates. */
	void WorkOn(ARFEPatch& Patch, float Amount);
	void Recharge(float Amount);
	void Build(float Seconds);
	bool Install();

	/** Rebuild state, for the screen. */
	bool IsContested() const { return !bStanding && Clear < 0.f; }
	float ClearAlpha() const;
	float BuildAlpha() const;
	const TArray<TObjectPtr<ARFEPatch>>& GetPatches() const { return Patches; }
	ARFEPatch* WorstPatch() const;
	ARFEJunction* GetJunction() const { return Junction; }
	ARFESingingCut* GetMap() const { return Map; }
	/** Free ground behind the bunker for the nth person out. */
	FVector ExitSpot(int32 Index) const;

private:
	void Collapse();
	void Raise();
	void SetWreck(bool bOn);
	void Crumble(float Amount, const FVector& At);

	UPROPERTY(Transient) TObjectPtr<ARFESingingCut> Map;
	UPROPERTY(Transient) TArray<TObjectPtr<ARFEPatch>> Patches;
	UPROPERTY(Transient) TObjectPtr<ARFEJunction> Junction;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Skin;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Emitters;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WreckLook;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> WreckSolid;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Bulb;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> BulbLight;
	int32 Side = -1, Level = 0;
	int32 Scars = 0;
	float Neglected = 0.f;
	float Structure = 130.f, Shield = 0.f, Flash = 0.f, HitAge = 100.f, Clear = 0.f, Built = 0.f, Puff = 0.f, SoundRest = 0.f;
	bool bStanding = true;
	FVector HitAt = FVector::ZeroVector;
	struct FWork { ARFEPatch* Patch; float Amount; int32 Kind; };
	TArray<FWork> Work;
};
