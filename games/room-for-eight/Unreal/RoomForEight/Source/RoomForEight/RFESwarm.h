#pragma once

#include "CoreMinimal.h"
#include "RFETargets.h"
#include "RFENav.h"
#include "RFESwarm.generated.h"

class ARFESiege;
class ARFESite;

UENUM()
enum class ERFEFoe : uint8 { Skirl, Weeper, Spitter, Borer, Husher, Shrike, Sliver, Nest, Glut, Strider, Anchor, Skiff, Count UMETA(Hidden) };

/** What flies out of an enemy. One actor per shot. */
UENUM()
enum class ERFEShot : uint8 { Spray, Lob, Needle, Bolt, Shell };

UCLASS(NotPlaceable)
class ARFEShot : public AActor
{
	GENERATED_BODY()

public:
	ARFEShot();
	virtual void Tick(float DeltaSeconds) override;
	/** Straight for needles and bolts. The rest arc and land on the aim after Flight seconds. */
	static ARFEShot* Launch(ARFESiege& Siege, ERFEShot Kind, const FVector& From, const FVector& Aim, float Flight = 0.f);

private:
	void Land(const FHitResult& Hit, AActor* Person);
	UPROPERTY(Transient) TObjectPtr<ARFESiege> Siege;
	ERFEShot Kind = ERFEShot::Bolt;
	FVector Velocity = FVector::ZeroVector, Source = FVector::ZeroVector;
	float Age = 0.f, Gravity = 0.f, Trail = 0.f;
	bool bPassed = false;
};

/**
 * An enemy with a will of its own. Hunters go for people in the open and claw at bunkers otherwise, breakers want one
 * bunker down, shooters keep their distance. None of them ever steps inside a bunker.
 */
UCLASS(Abstract, NotPlaceable)
class ARFEFoe : public ARFETarget
{
	GENERATED_BODY()

public:
	/** Side is the bunker it was sent against. */
	void Deploy(ARFESiege* InSiege, int32 InSide, ARFEBurrow* InBurrow, const FVector& At, float Delay);
	ERFEFoe GetKind() const { return Kind; }
	static const TCHAR* Name(ERFEFoe InKind);
	static bool IsMachine(ERFEFoe InKind) { return InKind >= ERFEFoe::Strider; }
	virtual bool Flies() const { return false; }
	/** Hidden by the dark from someone looking from here. */
	virtual bool IsUnseen(const FVector& Eye) const { return false; }
	int32 GetSide() const { return Side; }
	AActor* GetPrey() const { return Prey; }
	class ARFEOutwork* GetRaid() const { return Raid; }
	bool IsActive() const { return GetPhase() == EPhase::Active; }
	/** Drawing back for an attack anyone can see coming. */
	virtual bool IsWinding() const { return false; }
	float Radius = 62.f;
	/** Ground speed over the last frame. */
	float GetPace() const { return Moved; }
	/** Attacks landed, for the checks. */
	int32 Strikes = 0;
	int32 Slot = INDEX_NONE;

protected:
	virtual bool StartsUp() const override { return false; }
	virtual float StartDelay() const override { return Delay; }
	virtual FVector Post() const override { return StartAt; }
	virtual bool ComesBack() const override { return false; }
	virtual bool WaitsForPlates() const override { return false; }
	virtual void OnArrived() override;
	virtual void OnBroken() override;
	virtual void TickUp(float DeltaSeconds) override;
	virtual void Fight(float DeltaSeconds) {}

	/** Picks between the player, a soldier in the open and a bunker. */
	void Hunt(float DeltaSeconds);
	/** Goes for the cannon or the outpost when one is near. True while it does. */
	bool TickRaid(float DeltaSeconds);
	/** In the middle of nothing that must be finished first. */
	virtual bool IsCalm() const { return Clock <= 0.f; }
	/** Damage of one blow at them, 0 for kinds that never bother, and how far off it stands. */
	virtual float RaidHit() const { return 0.f; }
	virtual float RaidRange() const { return 40.f; }
	virtual float RaidSpeed() const { return 400.f; }
	virtual void RaidPose(float DeltaSeconds, float Strike) {}
	/** The bunker it is after, or the other one when that has fallen. Null when both are down. */
	ARFESite* Quarry();
	bool Sees(const AActor* Person) const;
	virtual FVector EyeAt() const { return GetActorLocation() + FVector(0, 0, 95); }

	/** One step on foot, round neighbours, over low cover and never into a wall. Returns the distance left. */
	float Walk(const FVector& Toward, float Speed, float DeltaSeconds, bool bTurn = true);
	/** Ground covered since the last smear of slime. */
	float Smeared = 0.f;
	/** Along a field. False when it is there or there is no way. */
	bool Travel(const FRFEField& Field, float Speed, float DeltaSeconds);
	/** Up to the wall at a place of its own. True once it stands there. */
	bool TakeSlot(ARFESite& Site, float Speed, float DeltaSeconds);
	void Prowl(float Speed, float DeltaSeconds);
	void DropSlot();
	void Face(const FVector& At, float DeltaSeconds, float Rate = 8.f);
	/** Flyers: ease towards a point and keep clear of the rock below. */
	void Fly(const FVector& Toward, float Speed, float DeltaSeconds);
	/** Falling out of the sky once broken. */
	void Fall(float DeltaSeconds, float Rest);
	/** A place on the wall that faces this enemy. */
	FVector WallPoint(const ARFESite& Site, float Low = 60.f, float High = 210.f) const;

	UPROPERTY(Transient) TObjectPtr<ARFESiege> Siege;
	UPROPERTY(Transient) TObjectPtr<AActor> Prey;
	UPROPERTY(Transient) TObjectPtr<ARFEOutwork> Raid;
	float RaidLook = 0.f, RaidClock = 0.f, RaidAge = 0.f, RaidStuck = 0.f;
	ERFEFoe Kind = ERFEFoe::Skirl;
	FRFELegs Limbs;
	FVector StartAt = FVector::ZeroVector, Drift = FVector::ZeroVector, Spot = FVector::ZeroVector;
	int32 Side = -1;
	float Delay = 0.f, Look = 0.f, Stall = 0.f, Unseen = 0.f, Notice = 0.f, Bored = 0.f;
	float Stride = 0.f, Run = 0.f, Moved = 0.f, Clock = 0.f, Rest = 1.f, Lift = 0.f, FallSpeed = 0.f;
};

/** Many, quick and weak. Claws at walls, leaps at people. */
UCLASS(NotPlaceable)
class ARFEHuntSkirl : public ARFEFoe
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool IsWinding() const override { return Clock > 0.f; }
protected:
	virtual float MaxHealth() const override;
	virtual void OnArrived() override;
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	void PoseUp(float DeltaSeconds, float SailTo, float Rear);
	virtual bool IsCalm() const override { return Clock <= 0.f && Leap < 0.f; }
	virtual float RaidHit() const override;
	virtual float RaidSpeed() const override;
	virtual void RaidPose(float DeltaSeconds, float Strike) override { PoseUp(DeltaSeconds, Strike > 0.f ? 1.f : 0.25f, Strike); }
	float Open = 0.f, Leap = -1.f, Reared = 0.f;
	FVector LeapVelocity = FVector::ZeroVector;
	bool bBit = false;
};

/** Runs, stops, swells and squirts, then runs somewhere else. */
UCLASS(NotPlaceable)
class ARFEWeeper : public ARFEFoe
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool IsWinding() const override { return Clock > 0.f; }
protected:
	virtual float MaxHealth() const override;
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	FVector Mouth() const;
	void PoseUp(float DeltaSeconds, bool bRunning);
	virtual float RaidHit() const override;
	virtual float RaidSpeed() const override;
	virtual void RaidPose(float DeltaSeconds, float Strike) override { PoseUp(DeltaSeconds, false); }
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Sac;
	float Swell = 0.f;
	int32 Jets = 0;
};

/** Rooted. Lobs acid over cover in a slow arc. */
UCLASS(NotPlaceable)
class ARFELobber : public ARFEFoe
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool IsWinding() const override { return Clock > 0.f; }
protected:
	virtual float MaxHealth() const override;
	virtual FVector EyeAt() const override { return GetActorLocation() + FVector(0, 0, 215); }
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
};

/** Slow and heavy. Clamps on to a wall and grinds until it falls. */
UCLASS(NotPlaceable)
class ARFEBorer : public ARFEFoe
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool IsWinding() const override { return Clock > 2.6f; }
	virtual float BurnScale() const override { return 1.7f; }
protected:
	virtual float MaxHealth() const override;
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	void PoseUp(float DeltaSeconds, float Rear);
	virtual float RaidHit() const override;
	virtual float RaidSpeed() const override;
	virtual void RaidPose(float DeltaSeconds, float Strike) override { PoseUp(DeltaSeconds, FMath::Max(0.f, Strike)); }
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Cap;
	float Reared = 0.f;
};

/** Two great sails over a dark spindle. Drops needles from above and is drawn to welding light. */
UCLASS(NotPlaceable)
class ARFEHusher : public ARFEFoe
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool Flies() const override { return true; }
	virtual bool IsWinding() const override { return Clock > 0.f; }
protected:
	virtual bool CanTumble() const override { return false; }
	virtual float MaxHealth() const override;
	virtual float ArrivalDepth() const override { return 0.f; }
	virtual float ArrivalTime() const override { return 0.05f; }
	virtual FVector EyeAt() const override;
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	void Sails(float Beat, float Glow);
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Wings;
	FVector Aim = FVector::ZeroVector;
	float Circle = 0.f;
	int32 Needles = 0;
	bool bAtWall = true;
};
