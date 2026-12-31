#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFEWeather.generated.h"

class ARFESingingCut;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class UPointLightComponent;

/**
 * Rain, puddles, fog, lightning and flares over the Cut. The siege asks for a mood and this eases towards it. It owns the
 * shared material values the ground, the shells and the shields read, so one number makes the whole place wet.
 */
UCLASS(NotPlaceable)
class ARFEWeather : public AActor
{
	GENERATED_BODY()

public:
	ARFEWeather();
	void Setup(ARFESingingCut* InMap);
	virtual void Tick(float DeltaSeconds) override;

	/** Everything runs 0 to 1. Storm brings the lightning. */
	void Ask(float InRain, float InFog, float InStorm);
	/** At once, for shots and checks. */
	void Jump(float InRain, float InFog, float InStorm, float InWet);
	float GetRain() const { return Rain; }
	float GetFog() const { return Fog; }
	float GetWet() const { return Wet; }
	float GetBolt() const { return Bolt; }
	/** How badly anyone sees: fog and storm together. */
	float GetGloom() const { return FMath::Clamp(Fog * 0.85f + Storm * 0.25f, 0.f, 1.f); }
	/** Lightning or a flare shows this spot right now. */
	bool IsLit(const FVector& At) const;
	/** A flare goes up from here and drifts down over there. */
	void Flare(const FVector& From, const FVector& Over);
	int32 FlareCount() const;
	void ClearFlares();
	void Strike();
	int32 Strikes = 0;

private:
	struct FFlare { FVector At, Drift, From; float Age = 0.f, Rise = 1.6f, Seed = 0.f, Tail = 0.f; bool bOn = false; };
	struct FSplash { FVector At; float Age = 1.f, Life = 0.2f, Size = 10.f; };
	void Look(float DeltaSeconds);
	void TickFlares(float DeltaSeconds);
	void TickSplashes(float DeltaSeconds);

	UPROPERTY(Transient) TObjectPtr<ARFESingingCut> Map;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Sheets;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> SheetMids;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Splashes;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> FlareLights;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> FlareLooks;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Shapes;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RainSound;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RoofSound;
	UPROPERTY(Transient) TObjectPtr<UMaterialParameterCollection> Shared;
	FFlare Flares[2];
	TArray<FSplash> Drops;
	float Rain = 0.f, Fog = 0.f, Storm = 0.f, Wet = 0.45f, Fill = 0.35f;
	float RainTo = 0.f, FogTo = 0.f, StormTo = 0.f;
	float Bolt = 0.f, BoltAge = 10.f, NextBolt = 6.f, Thunder = -1.f, Loud = 1.f, Steam = 0.f, Bugs = 0.f;
	int32 NextDrop = 0;
};
