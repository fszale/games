#pragma once

#include "CoreMinimal.h"
#include "RFELane.h"
#include "RFEOutwork.generated.h"

class ARFESiege;
class UAudioComponent;
class UBoxComponent;

/** Something of ours outside the two bunkers that enemies tear at and a Patcher mends. */
UCLASS(Abstract, NotPlaceable)
class ARFEOutwork : public ARFEInteractable
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;
	virtual bool CanUse(const ARFESoldier& Soldier) const override { return false; }
	virtual void Hit(float Amount, const FVector& At);
	/** Here, whole or not, and worth attacking. */
	virtual bool IsTarget() const { return false; }
	virtual const TCHAR* Title() const PURE_VIRTUAL(ARFEOutwork::Title, return TEXT(""););
	virtual float MaxHealth() const { return 100.f; }
	float GetHealth() const { return Health; }
	float SinceHit() const { return HitAge; }
	/** How many may tear at it at once, how readily they turn to it, and for how long each one stays. */
	virtual int32 Most() const;
	virtual float Pull() const { return 0.35f; }
	virtual float Patience() const { return 1.e6f; }
	/** How far out its walls are, for whoever comes to claw at it. */
	float Reach = 200.f;

protected:
	virtual void OnBroken() {}
	UPROPERTY(Transient) TObjectPtr<ARFESiege> Siege;
	float Health = 0.f, HitAge = 100.f, Puff = 0.f;
};

/**
 * The siege cannon. Earned by repairing and patching, dropped by an airship from the third wave on. It unfolds, plants its
 * feet and shells the thickest crowd. Every shot wears it, enemies claw at it, and at nothing it falls silent until mended.
 */
UCLASS(NotPlaceable)
class ARFECannon : public ARFEOutwork
{
	GENERATED_BODY()

public:
	enum class EStage : uint8 { Away, Coming, Falling, Unfolding, Ready };
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void Setup(ARFESiege* InSiege) { Siege = InSiege; }
	/** The airship sets off for this spot. */
	void Call(const FVector& Spot);
	void Remove();
	virtual bool IsTarget() const override { return Stage == EStage::Ready && Health > 0.f; }
	virtual const TCHAR* Title() const override { return TEXT("Siege cannon"); }
	virtual bool CanWeld(const ARFESoldier& Soldier) const override;
	virtual void WeldFor(float DeltaSeconds, bool bOutside, float Skill) override;
	virtual FVector SparkPoint() const override;
	virtual float WeldAlpha() const override { return Health / MaxHealth(); }
	virtual FString WeldLabel() const override;
	EStage GetStage() const { return Stage; }
	/** 0 just fired, 1 loaded. */
	float GetLoad() const;
	int32 Shots = 0, Reached = 0, LastReached = 0, LastCrowd = 0;

protected:
	virtual void OnBroken() override;

private:
	bool PickCrowd(FVector& Out, int32& Crowd) const;
	void Fire();
	void Land();
	void Pose(float Open);
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Ship;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Body;
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Legs;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Turn;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Lift;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Barrel;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Solid;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Lamp;
	EStage Stage = EStage::Away;
	FVector AimAt = FVector::ZeroVector, ShellAt = FVector::ZeroVector;
	float Time = 0.f, Load = 0.f, Kick = 0.f, ShellIn = -1.f, Yaw = 0.f, Pitch = 12.f, Folding = 0.f;
	bool bLoaded = false;
};

/** A forward base the player can build on three marked spots, two at once. It draws fire. A machine gun looks over its front wall. No shield. Room for four. It heals and supplies. */
UCLASS(NotPlaceable)
class ARFEOutpost : public ARFEOutwork
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void Setup(ARFESiege* InSiege, const TCHAR* InPlace) { Siege = InSiege; Place = InPlace; }
	void Remove();
	/** Straight to standing, for the checks. */
	void Raise();
	bool IsStanding() const { return bStanding; }
	/** Could be built right now. */
	bool IsFree() const;
	/** Why not, for the screen. Empty when it can, or when the spot is not worth mentioning. */
	FString Refuse() const;
	float BuildAlpha() const;
	const TCHAR* GetPlace() const { return Place; }
	bool Holds(const FVector& Feet) const;
	FVector PostAt(int32 Index) const;
	FVector Rear() const { return GetActorLocation() + FVector(-340, 0, 0); }
	virtual bool IsTarget() const override { return bStanding; }
	virtual int32 Most() const override;
	virtual float Pull() const override { return 0.45f; }
	virtual float Patience() const override;
	class ARFEMountedGun* GetGun() const { return Gun; }
	virtual const TCHAR* Title() const override { return TEXT("Outpost"); }
	virtual float MaxHealth() const override;
	virtual bool CanWeld(const ARFESoldier& Soldier) const override;
	virtual void WeldFor(float DeltaSeconds, bool bOutside, float Skill) override;
	virtual FVector SparkPoint() const override;
	virtual float WeldAlpha() const override;
	virtual FString WeldLabel() const override;

protected:
	virtual void OnBroken() override;

private:
	void Show();
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pad;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Shell;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Ghost;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Solids;
	UPROPERTY(Transient) TArray<TObjectPtr<class UPointLightComponent>> Lamps;
	UPROPERTY(Transient) TObjectPtr<class ARFEMountedGun> Gun;
	const TCHAR* Place = TEXT("");
	float Built = 0.f, Wait = 0.f;
	bool bStanding = false;
};
