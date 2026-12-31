#pragma once

#include "CoreMinimal.h"
#include "RFEOutwork.h"
#include "RFEWorks.generated.h"

class ARFEFoe;
class ARFESoldier;
class ARFETurret;

/** The outpost's machine gun. Anyone who takes it stands still and holds a belt that fills faster the fuller it is. */
UCLASS(NotPlaceable)
class ARFEMountedGun : public ARFEInteractable
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void SetThere(bool bNow);
	bool IsThere() const { return bThere; }
	virtual bool CanUse(const ARFESoldier& Soldier) const override;
	virtual FString Prompt(const ARFESoldier& Soldier) const override;
	virtual void Use(ARFESoldier& Soldier) override;
	/** One frame in the hands of the player. */
	void Work(ARFESoldier& Soldier, bool bTrigger, float DeltaSeconds);
	void LetGo();
	/** Where its gunner's feet go. */
	FVector Stand() const;
	/** 0 to 1. */
	float GetBelt() const;
	/** Rounds. */
	float GetRounds() const { return Belt; }
	void SetRounds(float Now) { Belt = Now; bDry = Belt <= 0.f; }
	/** Ran out, and is feeding a new start of the belt. */
	bool IsDry() const { return bDry; }
	int32 Fired = 0;

private:
	void Fire(ARFESoldier& Soldier);
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Swivel;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Gun;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Post;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Hot;
	float Belt = 100.f, Cooldown = 0.f, Since = 10.f, Kick = 0.f, Heat = 0.f;
	bool bThere = false, bDry = false;
};

/** Follows a flyer until it reaches it. */
UCLASS(NotPlaceable)
class ARFEMissile : public AActor
{
	GENERATED_BODY()

public:
	ARFEMissile();
	virtual void Tick(float DeltaSeconds) override;
	static void Launch(ARFETurret& From, ARFEFoe& At, const FVector& Muzzle, const FVector& Way);

private:
	void Burst();
	UPROPERTY(Transient) TObjectPtr<ARFETurret> Owner2;
	UPROPERTY(Transient) TObjectPtr<ARFEFoe> Mark;
	FVector Velocity = FVector::ZeroVector;
	float Age = 0.f, Puff = 0.f;
};

/** Built with a Patcher on one of four plots beside the bunkers. Fires missiles at flyers and at nothing else. */
UCLASS(NotPlaceable)
class ARFETurret : public ARFEOutwork
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void Setup(ARFESiege* InSiege, int32 InSide) { Siege = InSiege; Side = InSide; }
	void Remove();
	void Raise();
	bool IsStanding() const { return bStanding; }
	bool IsFree() const;
	FString Refuse() const;
	int32 GetSide() const { return Side; }
	ARFESiege* GetSiege() const { return Siege; }
	float BuildAlpha() const;
	virtual bool IsTarget() const override { return bStanding; }
	virtual const TCHAR* Title() const override { return TEXT("Missile turret"); }
	virtual float MaxHealth() const override;
	virtual bool CanWeld(const ARFESoldier& Soldier) const override;
	virtual void WeldFor(float DeltaSeconds, bool bOutside, float Skill) override;
	virtual FVector SparkPoint() const override;
	virtual float WeldAlpha() const override;
	virtual FString WeldLabel() const override;
	int32 Shots = 0, Downed = 0;

protected:
	virtual void OnBroken() override;

private:
	void Show();
	ARFEFoe* PickFlyer() const;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pad;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Swivel;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Tilt;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pods;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Solid;
	int32 Side = -1, Tube = 0;
	float Built = 0.f, Wait = 0.f, Load = 0.f, Yaw = 0.f, Pitch = 20.f, Kick = 0.f;
	bool bStanding = false;
};

/** The dropship of the fourth part. It sets down between the bunkers, unloads for a while and has to survive that. */
UCLASS(NotPlaceable)
class ARFEDropship : public ARFEOutwork
{
	GENERATED_BODY()

public:
	enum class EStage : uint8 { Away, Coming, Down, Going, Lost };
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void Setup(ARFESiege* InSiege) { Siege = InSiege; }
	void Call();
	void Remove();
	EStage GetStage() const { return Stage; }
	/** How much is unloaded, 0 to 1. */
	float GetAlpha() const;
	virtual bool IsTarget() const override { return Stage == EStage::Down; }
	virtual const TCHAR* Title() const override { return TEXT("Dropship"); }
	virtual float MaxHealth() const override;
	virtual bool CanWeld(const ARFESoldier& Soldier) const override { return Stage == EStage::Down && Health < MaxHealth(); }
	virtual void WeldFor(float DeltaSeconds, bool bOutside, float Skill) override;
	virtual FVector SparkPoint() const override;
	virtual float WeldAlpha() const override { return Health / MaxHealth(); }
	virtual FString WeldLabel() const override;

protected:
	virtual void OnBroken() override;

private:
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Hull;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Ship;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Solid;
	UPROPERTY(Transient) TArray<TObjectPtr<class UPointLightComponent>> Lamps;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Engine;
	EStage Stage = EStage::Away;
	float Time = 0.f, Wash = 0.f;
};

/** The storm's task: a signal mast that the wind and the enemy pull apart, and a Patcher holds together. */
UCLASS(NotPlaceable)
class ARFEMast : public ARFEOutwork
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void Setup(ARFESiege* InSiege) { Siege = InSiege; }
	void Begin(float Seconds);
	void Remove();
	bool IsOn() const { return bOn; }
	float GetLeft() const { return Left; }
	/** Still transmitting when the storm passed. */
	bool HasHeld() const { return bHeld; }
	virtual bool IsTarget() const override { return bOn; }
	virtual const TCHAR* Title() const override { return TEXT("Signal mast"); }
	virtual float MaxHealth() const override { return 100.f; }
	virtual bool CanWeld(const ARFESoldier& Soldier) const override { return bOn && Health < MaxHealth(); }
	virtual void WeldFor(float DeltaSeconds, bool bOutside, float Skill) override;
	virtual FVector SparkPoint() const override;
	virtual float WeldAlpha() const override { return Health / MaxHealth(); }
	virtual FString WeldLabel() const override;

protected:
	virtual void OnBroken() override;

private:
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Look;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Lamp;
	float Left = 0.f, Sway = 0.f;
	bool bOn = false, bHeld = false;
};
