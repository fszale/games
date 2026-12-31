#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "RFETuning.h"
#include "RFESelfTest.generated.h"

class ARFEGameMode;
class ARFESingingCut;
class ARFESoldier;

/**
 * Plays the lane through real key events and checks the result. Start the game with -RFETest.
 * -RFEShots walks a camera list instead and saves screenshots. Both quit when they finish.
 */
UCLASS(NotPlaceable)
class ARFESelfTest : public AActor
{
	GENERATED_BODY()

public:
	ARFESelfTest();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	enum class EResult : uint8 { Running, Pass, Fail };
	struct FCheck
	{
		FString Name;
		/** Called every frame with the time since the check began. Time is exactly 0 on the first call. */
		TFunction<EResult(float)> Run;
		float Limit = 20.f;
	};
	struct FShot
	{
		FString Name;
		TFunction<void()> Pose;
		float Settle = 1.2f;
	};

	void AddMovement();
	void AddCombat();
	void AddTools();
	void AddSorties();
	void AddArrivals();
	void AddHealing();
	void AddMusic();
	void AddAudioSync();
	void AddFights();
	// RFESiegeTest.cpp
	void AddSites();
	void AddSquad();
	void AddHunters();
	// RFEFieldTest.cpp
	void AddWeapons();
	void AddFeel();
	void AddOutworks();
	void AddWorks();
	void AddVoices();
	void AddNight();
	void AddSiegeFrames();
	void AddSiegeShots();
	void AddFrames();
	void AddShots();
	void Check(const FString& Name, TFunction<EResult(float)> Run, float Limit = 20.f);
	void Shot(const FString& Name, TFunction<void()> Pose, float Settle = 1.2f);
	void Finish();
	void TickShots(float DeltaSeconds);

	void Press(const FKey& Key);
	void Release(const FKey& Key);
	void ReleaseAll();
	void Look(float Yaw, float Pitch = 0.f);
	void LookAt(const FVector& Point);
	void Place(const FVector& Feet, float Yaw = 0.f);
	/** Steers along the points while holding forward. True once the last one is reached. */
	bool Follow(const TArray<FVector>& Points);
	bool Clear(const FVector& From, const FVector& To) const;
	EResult Expect(bool bOk, const FString& Detail);

	UPROPERTY(Transient) TObjectPtr<ARFESoldier> Me;
	UPROPERTY(Transient) TObjectPtr<ARFEGameMode> Game;
	UPROPERTY(Transient) TObjectPtr<ARFESingingCut> Map;
	TArray<FCheck> Checks;
	TArray<FShot> Shots;
	TSet<FKey> Down;
	TArray<float> FrameTimes;
	double LastFrame = 0.;
	TArray<FString> Failures;
	FString Detail;
	int32 Index = 0, Passed = 0, Waypoint = 0, Phase = 0;
	float Time = 0.f, Warmup = 1.f;
	float A = 0.f, B = 0.f, C = 0.f;
	FVector Mark = FVector::ZeroVector;
	UPROPERTY(Transient) TObjectPtr<class ARFEFoe> Foe;
	TArray<FVector> LastAt;
	/** The enemy a screenshot camera keeps in frame, and where the camera sits from it. */
	const AActor* Follow0 = nullptr;
	FVector Boom = FVector::ZeroVector;
	TArray<uint8> LastPhase;
	TArray<float> Times;
	float HealDelay = 2.f;
	/** For checks that compare exact damage. The next check gets healing back. */
	void StopHealing() { HealDelay = GetDefault<URFETuning>()->HealDelay; GetMutableDefault<URFETuning>()->HealDelay = 1.e6f; }
	double LastTick = 0.0;
	TArray<FString> Kept;
	int32 FightShots = 0, FightHits = 0, FightReloads = 0;
	bool bShots = false, bFresh = true, bTaken = false;
};
