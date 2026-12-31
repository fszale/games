#pragma once

#include "CoreMinimal.h"
#include "RFESwarm.h"
#include "RFELethari.generated.h"

/**
 * A Lethari machine. It falls out of the sky, soaks hits with its plates and only opens up to fire. Hurt the pilot then,
 * or wear the plates away first. Plates mend when nobody shoots for a while.
 */
UCLASS(Abstract, NotPlaceable)
class ARFEMachine : public ARFEFoe
{
	GENERATED_BODY()
public:
	float GetPlate() const { return Plate; }
	bool IsOpen() const { return Open > 0.45f || Plate <= 0.f; }
	virtual void Tick(float DeltaSeconds) override;
	virtual float BurnScale() const override { return 0.6f; }
protected:
	virtual bool IsMetal() const override { return true; }
	virtual bool CanTumble() const override { return !Flies(); }
	virtual float PlateMax() const PURE_VIRTUAL(ARFEMachine::PlateMax, return 1.f;);
	virtual void OnArrived() override;
	virtual float Absorb(float Damage, bool bHinge) override;
	virtual float HingeScale() const override { return 1.6f; }
	virtual float ArrivalDepth() const override { return -5200.f; }
	virtual float ArrivalTime() const override { return 1.38f; }
	virtual float ArrivalCurve(float Alpha) const override { return FMath::Square(Alpha); }
	/** Vanes hinge here and lie across the front when shut. */
	void AddVane(USceneComponent* Parent, const FVector& At, const FRotator& Shut, const FRotator& Wide, float Scale);
	void SetVanes(float To, float DeltaSeconds);
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Vanes;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pilot;
	TArray<FRotator> ShutAt, WideAt;
	float Plate = 0.f, SinceHurt = 100.f, Open = 0.f;
	bool bLanded = false, bStripped = false;
};

/** Two legs and a pair of jade casters. Walks and shoots at once, and follows you. */
UCLASS(NotPlaceable)
class ARFEStrider : public ARFEMachine
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool IsWinding() const override { return Clock > 0.f && Bolts == 0; }
protected:
	virtual float MaxHealth() const override;
	virtual float PlateMax() const override;
	virtual FVector EyeAt() const override { return GetActorLocation() + FVector(0, 0, 200); }
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	void PoseUp(float DeltaSeconds);
	virtual float RaidHit() const override;
	virtual float RaidRange() const override { return 700.f; }
	virtual float RaidSpeed() const override;
	virtual void RaidPose(float DeltaSeconds, float Strike) override { PoseUp(DeltaSeconds); }
	int32 Bolts = 0;
};

/** Plants four legs far out and shells a bunker until someone walks out and stops it. */
UCLASS(NotPlaceable)
class ARFEAnchor : public ARFEMachine
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool IsWinding() const override { return Clock > 4.4f; }
	bool IsPlanted() const { return Planted > 0.95f; }
protected:
	virtual float MaxHealth() const override;
	virtual float PlateMax() const override;
	virtual FVector EyeAt() const override { return GetActorLocation() + FVector(0, 0, 230); }
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	void PoseUp(float DeltaSeconds);
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Gun;
	float Planted = 0.f, Kick = 0.f, GunPitch = 10.f;
};

/** Hovers on two spinning rings. A thin line marks where the beam will fall. */
UCLASS(NotPlaceable)
class ARFESkiff : public ARFEMachine
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool Flies() const override { return true; }
	virtual bool IsWinding() const override { return Clock > 0.f && Clock < 0.9f; }
	virtual bool IsHinge(const UPrimitiveComponent* Component) const override;
protected:
	virtual float MaxHealth() const override;
	virtual float PlateMax() const override;
	virtual float ArrivalDepth() const override { return 0.f; }
	virtual float ArrivalTime() const override { return 0.05f; }
	virtual FVector EyeAt() const override;
	virtual void OnArrived() override;
	/** The rings are never covered by plates. */
	virtual float Absorb(float Damage, bool bHinge) override;
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Rings;
	UPROPERTY(Transient) TObjectPtr<USphereComponent> OtherRing;
	FVector Aim = FVector::ZeroVector;
	float Around = 0.f, Tock = 0.f, WayRound = 1.f;
	bool bAtWall = true;
};
