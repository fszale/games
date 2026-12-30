#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFETargets.generated.h"

class UBoxComponent;
class USphereComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class ARFESoldier;

/** Anything on the lane that takes rifle or flame damage. */
UCLASS(Abstract, NotPlaceable)
class ARFETarget : public AActor
{
	GENERATED_BODY()

public:
	ARFETarget();
	virtual void Tick(float DeltaSeconds) override;

	/** Returns the damage dealt. bHinge marks the pale weak spot. */
	float ApplyHit(float Damage, bool bHinge);
	void Ignite(float PerSecond, float Seconds);
	bool IsUp() const { return Health > 0.f; }
	bool IsHinge(const UPrimitiveComponent* Component) const;
	float GetHealth() const { return Health; }
	FVector Center() const;
	void Revive();

protected:
	void BuildHitVolumes(const FVector& BodyExtent, const FVector& BodyAt, float HingeRadius, const FVector& HingeAt);
	/** Seven pleats around a pivot. Closed reads as armour, open reads as danger. */
	void BuildSail(const FVector& Pivot, float Length);
	void SetSail(float Open);
	virtual float MaxHealth() const PURE_VIRTUAL(ARFETarget::MaxHealth, return 1.f;);
	virtual void OnRevived() {}
	virtual void OnBroken() {}
	virtual void TickUp(float DeltaSeconds) {}

	UPROPERTY() TObjectPtr<USceneComponent> Base;
	/** Visual root, so a broken target can fold without moving its path. */
	UPROPERTY() TObjectPtr<USceneComponent> Figure;
	UPROPERTY(Transient) TObjectPtr<UBoxComponent> Body;
	UPROPERTY(Transient) TObjectPtr<USphereComponent> Hinge;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Pleats;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SailMid;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BodyMid;

	float Health = 0.f, DownTime = 0.f, BurnLeft = 0.f, BurnRate = 0.f, HitGlow = 0.f, PleatLength = 100.f, BurnPuff = 0.f;
};

/** Practice Skirl. It follows a fixed route or stands still, and never thinks. */
UCLASS(NotPlaceable)
class ARFESkirl : public ARFETarget
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	/** One point stands still. Two or more run from first to last, pause at the wall and start over. */
	void SetRoute(const TArray<FVector>& InRoute, float StartDelay = 0.f);

protected:
	virtual float MaxHealth() const override;
	virtual void OnRevived() override;
	virtual void OnBroken() override;
	virtual void TickUp(float DeltaSeconds) override;

	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Legs;
	TArray<FVector> Route;
	int32 Leg = 0;
	float Wait = 0.f, Stride = 0.f, Open = 0.f;
};

/** Practice shooter. Opens a sail, then throws one visible spike along its line of sight. */
UCLASS(NotPlaceable)
class ARFESpitter : public ARFETarget
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	/** True when a spike from here could reach the soldier's head or body. OutAim is the exposed point. */
	bool CanHit(const ARFESoldier& Soldier, FVector& OutAim) const;
	FVector Muzzle() const;
	void FireNow(const FVector& Aim);
	/** For scripted checks. Ignores the drill switch and rest timer. */
	bool bScripted = false;

protected:
	virtual float MaxHealth() const override;
	virtual void OnRevived() override;
	virtual void TickUp(float DeltaSeconds) override;

	float Rest = 3.f, Windup = -1.f;
	FVector LastAim = FVector::ZeroVector;
};

/** One spike in flight. */
UCLASS(NotPlaceable)
class ARFESpike : public AActor
{
	GENERATED_BODY()

public:
	ARFESpike();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	FVector Velocity = FVector::ZeroVector;
	FVector Source = FVector::ZeroVector;

private:
	float Age = 0.f;
	bool bPassed = false;
};
