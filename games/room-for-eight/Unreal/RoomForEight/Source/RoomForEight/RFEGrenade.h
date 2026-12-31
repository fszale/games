#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFEGrenade.generated.h"

class UStaticMeshComponent;

/** One thrown grenade. It bursts on an enemy, or bounces until its fuse runs out. It only hurts enemies. */
UCLASS(NotPlaceable)
class ARFEGrenade : public AActor
{
	GENERATED_BODY()

public:
	ARFEGrenade();
	virtual void Tick(float DeltaSeconds) override;
	static ARFEGrenade* Throw(AActor& Thrower, const FVector& From, const FVector& Velocity, float Strength, bool bPlayer);
	/** Damage to every enemy with a clear line to the burst, full at the middle and a third at the rim. Returns how many it reached. */
	static int32 Burst(const UObject* Context, const FVector& At, float Radius, float Damage, bool bPlayer, int32 MaxTargets = 1000);

	static constexpr float Size = 5.f;
	static constexpr float Gravity = 1300.f;

private:
	void Explode();
	FVector Velocity = FVector::ZeroVector;
	float Fuse = 1.f, Strength = 1.f, Trail = 0.f;
	bool bByPlayer = false;
};
