#pragma once

#include "CoreMinimal.h"
#include "RFESwarm.h"
#include "RFEMonsters.generated.h"

/** A wet-winged flyer. Circles out of reach, then dives over a roof or a turret and lets go of its acid. */
UCLASS(NotPlaceable)
class ARFEShrike : public ARFEFoe
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool Flies() const override { return true; }
	virtual bool IsWinding() const override { return Dive == EDive::In; }
protected:
	enum class EDive : uint8 { Come, Circle, In, Out };
	virtual void OnArrived() override;
	virtual bool CanTumble() const override { return false; }
	virtual float MaxHealth() const override;
	virtual float ArrivalDepth() const override { return 0.f; }
	virtual float ArrivalTime() const override { return 0.05f; }
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	void Flap(float DeltaSeconds, float Rate, float Fold);
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Wings;
	EDive Dive = EDive::Come;
	FVector Mark = FVector::ZeroVector, Exit = FVector::ZeroVector;
	float Beat = 0.f, Turned = 0.f, Way = 1.f, Folded = 0.f;
	int32 Dropped = 0;
};

/** Thin, dark and silent. It creeps while nobody sees it and runs the last stretch. */
UCLASS(NotPlaceable)
class ARFESliver : public ARFEFoe
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool IsWinding() const override { return Clock > 0.9f; }
	virtual bool IsUnseen(const FVector& Eye) const override;
protected:
	virtual float MaxHealth() const override;
	virtual FVector EyeAt() const override { return GetActorLocation() + FVector(0, 0, 175); }
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	void PoseUp(float DeltaSeconds, float Strike);
	virtual float RaidHit() const override;
	virtual float RaidSpeed() const override;
	virtual void RaidPose(float DeltaSeconds, float Strike) override { PoseUp(DeltaSeconds, Strike); }
	float Struck = 0.f;
	bool bRushing = false;
};

/** The second nest. It cannot move and does not fight. It only makes more. */
UCLASS(NotPlaceable)
class ARFENest : public ARFEFoe
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual float BurnScale() const override { return 2.f; }
	/** Only this many of its own at a time. */
	static constexpr int32 Most = 9;
protected:
	virtual void OnArrived() override;
	virtual bool CanTumble() const override { return false; }
	virtual float MaxHealth() const override;
	virtual float ArrivalDepth() const override { return 380.f; }
	virtual float ArrivalTime() const override { return 3.5f; }
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Eggs;
	float Heave = 0.f;
};

/** The boss. A house of wet meat on six legs that sprays, stamps and calls for more. The level ends with it. */
UCLASS(NotPlaceable)
class ARFEGlut : public ARFEFoe
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual bool IsWinding() const override { return Move != EMove::Walk; }
	virtual float BurnScale() const override { return 1.3f; }
	/** How many times it has called for more. */
	int32 Calls = 0;
	static float FullHealth(int32 Difficulty);
	float FullNow = 1.f;
protected:
	enum class EMove : uint8 { Walk, Spray, Lob, Stamp, Roar };
	virtual void OnArrived() override;
	virtual void OnBroken() override;
	virtual bool CanTumble() const override { return false; }
	virtual float MaxHealth() const override;
	virtual float ArrivalDepth() const override { return 620.f; }
	virtual float ArrivalTime() const override { return 5.f; }
	virtual FVector EyeAt() const override { return GetActorLocation() + FVector(0, 0, 420); }
	virtual void Fight(float DeltaSeconds) override;
	virtual void PoseUnder(float DeltaSeconds, float Alpha) override;
	void PoseUp(float DeltaSeconds);
	void Begin(EMove What);
	FVector Mouth() const;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Sac;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Jaw;
	EMove Move = EMove::Walk;
	float Rear = 0.f, Gape = 0.f, Swell = 0.f, Drip = 0.f, Tread = 0.f;
	int32 Done = 0, Turn = 0;
};
