#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFESky.generated.h"

class UAudioComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 * Everything above and around the Singing Cut that nobody fights: the painted dome with its two moons, a nearer cloud
 * layer, salt drifting low over the ground and the evacuation traffic. Coral, warning sounds and captions stay with threats.
 */
UCLASS(NotPlaceable)
class ARFESky : public AActor
{
	GENERATED_BODY()

public:
	ARFESky();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Starts a pass now. Kind 0 is one tug, 1 is a pair of transports. */
	void BeginPass(int32 Kind);
	void EndPass();
	bool IsPassing() const { return PassTime >= 0.f; }
	float GetPassAlpha() const;
	FVector CraftLocation() const;
	int32 GetPasses() const { return Passes; }
	float GetNextPass() const { return Rest; }
	/** For the frame cost comparison. */
	bool bTraffic = true;

private:
	FVector PathAt(float Alpha) const;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Craft;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Dome;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Clouds;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Drift;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Engine;
	struct FWisp { FVector At; float Size, Alpha, Seed, Phase; };
	TArray<FWisp> Wisps;
	FVector From = FVector::ZeroVector, Bend = FVector::ZeroVector, To = FVector::ZeroVector;
	float PassTime = -1.f, PassLength = 48.f, Rest = 20.f;
	int32 Passes = 0;
};
