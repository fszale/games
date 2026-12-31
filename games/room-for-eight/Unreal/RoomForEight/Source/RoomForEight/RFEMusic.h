#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Misc/App.h"
#include "RFEMusic.generated.h"

class UAudioComponent;
class UQuartzClockHandle;

/**
 * The adaptive score. Seven loops of equal length start together and never restart. Only their levels move, on a bar line,
 * so a change of target cannot break the beat. Danger ducks the whole score at once.
 */
UCLASS(NotPlaceable)
class ARFEMusic : public AActor
{
	GENERATED_BODY()

public:
	/** Machines is the Lethari alone, Both is everything at once, Fallen is no bunker left. */
	enum class EMood : uint8 { Quiet, Fallen, Contact, Machines, Split, Both, Moods };
	enum EStem { Breath, Drums, Pulse, Voices, Answer, March, Glass, Stems };

	ARFEMusic();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	EMood GetMood() const { return Mood; }
	/** Level of one stem before ducking and the player's volume. */
	float GetLevel(int32 Stem) const { return Levels[Stem]; }
	/** 1 is full, lower while danger needs to be heard. */
	float GetDuck() const { return Duck; }
	/** What the player hears of one stem. */
	float GetOutput(int32 Stem) const;
	/** Seconds since the loops began. Runs on real time and follows the audio when that starts late or stalls. */
	double GetClock() const { return FApp::GetCurrentTime() - Began; }
	/** For the checks: how far each loop has played, 0 to 1, as the audio engine reports it. */
	float GetProgress(int32 Stem) const { return Progress[Stem]; }
	int32 GetLoaded() const;

	static constexpr double BarSeconds = 2.0;

private:
	EMood Read(float DeltaSeconds);

	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> Players;
	/** Starts every loop on the same sample. */
	UPROPERTY(Transient) TObjectPtr<UQuartzClockHandle> Metronome;
	float Progress[Stems] = {};
	float Levels[Stems] = {}, Targets[Stems] = {};
	EMood Mood = EMood::Quiet;
	double Began = 0.0;
	float LastProgress = 0.f;
	int64 Bar = -1;
	int32 LastShots = 0, LastHits = 0, BarsInFight = 0;
	float SinceFight = 100.f, SinceOther = 100.f, Duck = 1.f;
};
