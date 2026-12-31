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
	/** How far the growth round the hole has crept, 0 to 1. It gets there slowly. */
	void Creep(float To, bool bNow = false) { Grow = To; if (bNow) { Grown = -1.f; } }

	static constexpr float Radius = 130.f;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Plates;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Roots;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Eggs;
	float Open = 0.f, Wanted = 0.f, Shed = 0.f, Grow = 0.f, Grown = 0.f;
};

/** Two bone legs that plant, push back, then swing high and forward. */
struct FRFELegs
{
	struct FLeg { UStaticMeshComponent* Thigh = nullptr; UStaticMeshComponent* Shin = nullptr; FVector Hip, Rest; float Phase = 0.f; };
	TArray<FLeg> Legs;
	float ThighLength = 74.f, ShinLength = 118.f, Lift = 0.75f;
	/** Which way the knees point. Y is outward. */
	FVector Pole = FVector(0.f, 0.35f, 1.f);
	/** People: knees and toes face this way. Zero leaves them turned out like an insect's. */
	FVector Front = FVector::ZeroVector;
	/** Fold runs from standing to tucked tight. FigureZ is how far the body itself has moved. */
	void Pose(float Stride, float Reach, float Fold, float FigureZ) const;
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
	virtual bool IsHinge(const UPrimitiveComponent* Component) const;
	float GetHealth() const { return Health; }
	FVector Center() const;
	EPhase GetPhase() const { return Phase; }
	/** How far the feet are below the salt. */
	float GetDepth() const { return Depth; }
	void SetBurrow(ARFEBurrow* InBurrow) { Burrow = InBurrow; }
	const ARFEBurrow* GetBurrow() const { return Burrow; }
	/** Back to the opening layout, for a lane restart. The player moves in the same frame. */
	void Restart();
	/** Out of the game until it is needed: hidden, silent and impossible to hit. */
	void SetDormant(bool bNow);
	bool IsDormant() const { return bDormant; }
	/** Whether the player landed the last hit. For the count at the end. */
	bool bByPlayer = false;
	/** Which way the last hit pushed. Long for explosions. Used once and forgotten. */
	FVector Blow = FVector::ZeroVector;
	/** How it went down. */
	enum class EEnd : uint8 { Fold, Topple, Fling, Slide, Shudder, Burst };
	EEnd GetEnd() const { return End; }
	/** The last hit was turned by armour. */
	bool WasArmoured() const { return bArmoured; }
	/** Flame only. Some shells take it badly. */
	virtual float BurnScale() const { return 1.f; }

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
	/** What a hit does to the health underneath, after any armour. */
	virtual float Absorb(float Damage, bool bHinge) { return Damage; }
	virtual float HingeScale() const;
	/** How far under it starts, or over when negative, and how it comes from there. Alpha runs to 1. */
	virtual float ArrivalDepth() const;
	virtual float ArrivalTime() const;
	virtual float ArrivalCurve(float Alpha) const { return FMath::InterpEaseInOut(0.f, 1.f, Alpha, 1.7f); }
	virtual void OnBroken() {}
	/** It has settled into the salt. A practice target comes back by itself. */
	virtual bool ComesBack() const { return true; }
	/** Waits for closed plates before the next one uses the same burrow. */
	virtual bool WaitsForPlates() const { return true; }
	void Leave();
	/** Things that hang in the air only shudder, fall or burst. */
	virtual bool CanTumble() const { return true; }
	virtual bool IsMetal() const { return false; }
	void ChooseEnd();
	void PoseEnd(float DeltaSeconds);
	void Splatter();

	UPROPERTY() TObjectPtr<USceneComponent> Base;
	/** Flinches and tumbles, between the path and the pose, so neither has to know. */
	UPROPERTY() TObjectPtr<USceneComponent> Jolt;
	/** Visual root, so a broken target can fold without moving its path. */
	UPROPERTY() TObjectPtr<USceneComponent> Figure;
	UPROPERTY(Transient) TObjectPtr<UBoxComponent> Body;
	UPROPERTY(Transient) TObjectPtr<USphereComponent> Hinge;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Pleats;
	/** Parts that flash when hit. The flash is primitive data, so a whole pack shares its materials. */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Shells;
	UPROPERTY(Transient) TObjectPtr<ARFEBurrow> Burrow;

	/** The surface under this spot. */
	float GroundZ(const FVector& At) const;
	void SetDepth(float NewDepth);
	void SetHittable(bool bOn);
	void Dust(float DeltaSeconds, float PerSecond, float Size);

	EPhase Phase = EPhase::Under;
	FVector Home = FVector::ZeroVector;
	float PhaseTime = 0.f, UnderFor = 0.f, Depth = 0.f, DustDebt = 0.f;
	bool bDormant = false, bArmoured = false;
	float Health = 0.f, ShownGlow = 0.f, BurnLeft = 0.f, BurnRate = 0.f, HitGlow = 0.f, BurnPuff = 0.f;
	EEnd End = EEnd::Fold;
	FVector EndPush = FVector::ZeroVector, Knock = FVector::ZeroVector;
	float EndSpin = 0.f, Hop = 0.f, HopSpeed = 0.f, Slid = 0.f;
	bool bScorched = false;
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
	bool IsRunner() const { return Route.Num() > 1; }

protected:
	virtual float MaxHealth() const override;
	virtual bool StartsUp() const override { return Route.Num() < 2; }
	virtual float StartDelay() const override { return Delay; }
	virtual FVector Post() const override { return Route.IsEmpty() ? GetActorLocation() : Route[0]; }
	virtual void OnArrived() override;
	virtual void TickUp(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;

	void PoseLegs(float Reach, float Fold);
	FRFELegs Limbs;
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
	/** Drawing back to fire. */
	bool IsWindingUp() const { return Windup >= 0.f; }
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
