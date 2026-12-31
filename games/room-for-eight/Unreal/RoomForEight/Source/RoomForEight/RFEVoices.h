#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFEVoices.generated.h"

class ARFETrooper;
class UAudioComponent;
class USoundBase;

/** One spoken line, from Tools/voice_lines.tsv. */
struct FRFELine
{
	const TCHAR* Name;
	const TCHAR* When;
	const TCHAR* Words;
	/** Place in a conversation. */
	int32 Turn;
	/** C for lift control, * for anyone in the squad, 1 to 6 for one voice. */
	TCHAR Who;
	/** Last day it may play, as 20270213. 0 is always. */
	int32 Until;
};

/**
 * The squad radio. One voice at a time. Warnings cut off everything below them, orders come next, jokes only when it is quiet.
 * A voice never says the same line twice within two minutes. Pain is not radio: it comes from the person, whenever it hurts.
 */
UCLASS(NotPlaceable)
class ARFEVoices : public AActor
{
	GENERATED_BODY()

public:
	ARFEVoices();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Asks for a line. Who is the soldier speaking, or null for control or whoever fits. False when it stays quiet. */
	bool Call(const TCHAR* When, const ARFETrooper* Who = nullptr);
	/** Shortcut from anywhere. Does nothing where there is no radio. */
	static void Cue(const UObject* Context, const TCHAR* When, const ARFETrooper* Who = nullptr);
	/** Ow. Voice 0 is the player. */
	static void Pain(const UObject* Context, const FVector& At, int32 Voice, bool bDying = false);
	/** Starts a conversation now if anyone is there to have one. */
	bool Chat(const TCHAR* When = TEXT("Banter"));
	void Hush();

	bool IsTalking() const { return Ends > 0.f; }
	/** Lower for the score while someone speaks. */
	float GetRank() const { return IsTalking() ? Rank : -1.f; }
	static bool InDate(const FRFELine& Line, int32 Today) { return Line.Until == 0 || Today <= Line.Until; }
	static TConstArrayView<FRFELine> Lines();

	struct FSaid { float At; FString Key; int32 Rank; bool bCut; };
	/** Everything said since the level began, for the checks. */
	TArray<FSaid> Said;
	/** Lines that have a recording. */
	int32 Recorded = 0;

private:
	struct FWant { int32 Line; int32 Voice; int32 Rank; float Dies; FString Name; };
	static int32 RankOf(const TCHAR* When);
	static float RestOf(const TCHAR* When);
	void Play(const FWant& Want);
	void Watch(float DeltaSeconds);
	const ARFETrooper* Nearest(int32 Voice, float Range) const;
	USoundBase* Clip(int32 Line, int32 Voice) const;

	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Radio;
	/** Whose mouth the talk comes from, while soldiers speak among themselves. */
	TWeakObjectPtr<const ARFETrooper> Speaker;
	UPROPERTY(Transient) TMap<FString, TObjectPtr<USoundBase>> Clips;
	TArray<FWant> Queue, Rest;
	TMap<FString, float> Last;
	TMap<FName, float> Quiet;
	float Clock = 0.f, Ends = 0.f, NextChat = 14.f, Look = 0.f, Silent = 0.f, LastPain = -10.f;
	int32 Rank = -1, LastOw = -1, Streak = 0, SeenKills = 0, Today = 0;
	float StreakAge = 0.f;
};
