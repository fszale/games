#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFETargets.generated.h"

class UBoxComponent;
class USphereComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class ARFESoldier;

/**
 * A hole in the salt under six plates of crust. Every practice enemy enters the lane through one.
 * The plates lift when something climbs out and settle again behind it.
 */
UCLASS(NotPlaceable)
class ARFEBurrow : public AActor
{
	GENERATED_BODY()

public:
	ARFEBurrow();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	/** Call every frame while something is climbing out. The plates close by themselves. */
	void HoldOpen() { Wanted = 1.f; }
	bool IsClosed() const { return Open < 0.02f; }

	static constexpr float Radius = 130.f;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Plates;
	float Open = 0.f, Wanted = 0.f, Shed = 0.f;
};

/**
 * Anything on the lane that takes rifle or flame damage. It climbs out of a burrow, fights, and leaves through the
 * salt. It only ever changes place while it is underground.
 */
UCLASS(Abstract, NotPlaceable)
class ARFETarget : public AActor
{
	GENERATED_BODY()

public:
	enum class EPhase : uint8 { Under, Emerging, Active, Leaving, Broken };

	ARFETarget();
	virtual void Tick(float DeltaSeconds) override;

	/** Returns the damage dealt. bHinge marks the pale weak spot. */
	float ApplyHit(float Damage, bool bHinge);
	void Ignite(float PerSecond, float Seconds);
	bool IsUp() const { return Health > 0.f; }
	bool IsHinge(const UPrimitiveComponent* Component) const;
	float GetHealth() const { return Health; }
	FVector Center() const;
	EPhase GetPhase() const { return Phase; }
	/** How far the feet are below the salt. */
	float GetDepth() const { return Depth; }
	void SetBurrow(ARFEBurrow* InBurrow) { Burrow = InBurrow; }
	const ARFEBurrow* GetBurrow() const { return Burrow; }
	/** Back to the opening layout, for a lane restart. The player moves in the same frame. */
	void Restart();

protected:
	void BuildHitVolumes(const FVector& BodyExtent, const FVector& BodyAt, float HingeRadius, const FVector& HingeAt);
	/** Pleats around a pivot. Closed reads as armour, open reads as danger. */
	void BuildSail(const FVector& Pivot, float Length);
	void SetSail(float Open);
	virtual float MaxHealth() const PURE_VIRTUAL(ARFETarget::MaxHealth, return 1.f;);
	/** Where it stands at a lane restart, and whether it is already up there. */
	virtual bool StartsUp() const { return true; }
	virtual float StartDelay() const { return 0.f; }
	virtual FVector Post() const { return Home; }
	virtual void OnArrived() {}
	virtual void TickUp(float DeltaSeconds) {}
	/** Pose while climbing out, going under or lying broken. Alpha 1 is standing. */
	virtual void PoseUnder(float DeltaSeconds, float Alpha) {}
	void Leave();

	UPROPERTY() TObjectPtr<USceneComponent> Base;
	/** Visual root, so a broken target can fold without moving its path. */
	UPROPERTY() TObjectPtr<USceneComponent> Figure;
	UPROPERTY(Transient) TObjectPtr<UBoxComponent> Body;
	UPROPERTY(Transient) TObjectPtr<USphereComponent> Hinge;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Pleats;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SailMid;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BodyMid;
	UPROPERTY(Transient) TObjectPtr<ARFEBurrow> Burrow;

	/** The surface under this spot. */
	float GroundZ(const FVector& At) const;
	void SetDepth(float NewDepth);
	void SetHittable(bool bOn);
	void Dust(float DeltaSeconds, float PerSecond, float Size);

	EPhase Phase = EPhase::Under;
	FVector Home = FVector::ZeroVector;
	float PhaseTime = 0.f, UnderFor = 0.f, Depth = 0.f, DustDebt = 0.f;
	float Health = 0.f, BurnLeft = 0.f, BurnRate = 0.f, HitGlow = 0.f, BurnPuff = 0.f;
};

/** Practice Skirl. It follows a fixed route or stands still, and never thinks. */
UCLASS(NotPlaceable)
class ARFESkirl : public ARFETarget
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	/** One point stands still. Two or more run from the burrow at the first to the wall at the last, then dig in. */
	void SetRoute(const TArray<FVector>& InRoute, float StartDelay = 0.f);
	/** Salt lifts here before the runner comes into view. */
	void SetCue(const FVector& At) { Cue = At; }

protected:
	virtual float MaxHealth() const override;
	virtual bool StartsUp() const override { return Route.Num() < 2; }
	virtual float StartDelay() const override { return Delay; }
	virtual FVector Post() const override { return Route.IsEmpty() ? GetActorLocation() : Route[0]; }
	virtual void OnArrived() override;
	virtual void TickUp(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;

	struct FLimb { TObjectPtr<UStaticMeshComponent> Thigh, Shin; FVector Hip, Rest; float Phase = 0.f; };
	void PoseLegs(float Reach, float Fold);
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> LegParts;
	TArray<FLimb> Limbs;
	TArray<FVector> Route;
	FVector Cue = FVector::ZeroVector;
	int32 Leg = 0;
	float Wait = 0.f, Stride = 0.f, Open = 0.f, Delay = 0.f, CuePuff = 0.f, Run = 0.f;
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
	virtual void OnArrived() override;
	virtual void TickUp(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;

	float Rest = 3.f, Windup = -1.f, Breath = 0.f;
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
