#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFENav.h"
#include "RFESwarm.h"
#include "RFETrooper.h"
#include "RFESiege.generated.h"

class ARFEGameMode;
class ARFESingingCut;
class ARFESoldier;
class ARFEOutwork;
class ARFECannon;
class ARFEOutpost;

UENUM()
enum class ERFEDifficulty : uint8 { Easy, Medium, Hard };

/** The six minutes: waves, enemies, squad, barracks, orders, awards, winning and losing. */
UCLASS(NotPlaceable)
class ARFESiege : public AActor
{
	GENERATED_BODY()

public:
	enum class EState : uint8 { Idle, Fighting, Won, Lost };
	static constexpr float Length = 360.f;
	static constexpr int32 Waves = 4;

	ARFESiege();
	virtual void Tick(float DeltaSeconds) override;
	void Setup(ARFESingingCut* InMap);
	void Begin(ERFEDifficulty InDifficulty);
	/** Field cleared, squad gone, bunkers whole. */
	void Stop();
	/** For the checks: a running siege with no waves, no reinforcements and no squad. */
	void BeginEmpty();

	EState GetState() const { return State; }
	bool IsOn() const { return State == EState::Fighting; }
	float GetClock() const { return Clock; }
	void SetClock(float Now);
	int32 GetWave() const;
	static float WaveStart(int32 Wave);
	/** Seconds until the next wave shows up, once the last of this one has. 0 while a wave is still arriving. */
	float GetBreak() const;
	/** The length of every break in the current plan, for the checks. */
	void ScanBreaks(TArray<float>& Out) const;
	/** The field is clear as well, so it is safe to step out. */
	bool IsQuiet() const { return GetBreak() > 0.f && CountUp() == 0; }
	/** Seconds since both bunkers fell, or 0. */
	float GetFallen() const { return Fallen; }
	float GetRoadHeld() const { return RoadHeld; }
	bool IsRoadTask() const { return IsOn() && !bRoadDone && GetWave() == 1; }
	bool IsRoadDone() const { return bRoadDone; }
	ERFEDifficulty GetDifficulty() const { return Difficulty; }
	static const TCHAR* DifficultyName(ERFEDifficulty D);
	int32 Kills = 0, MyKills = 0, Lost = 0;
	/** Off for scripted checks. */
	bool bWaves = true, bReinforce = true;

	ARFESingingCut* GetMap() const { return Map; }
	ARFESoldier* Player() const;

	// Enemies
	ARFEFoe* Spawn(ERFEFoe Kind, int32 Side, float Delay = 0.f);
	ARFEFoe* SpawnAt(ERFEFoe Kind, int32 Side, const FVector& At);
	const TArray<TObjectPtr<ARFEFoe>>& GetFoes() const { return Foes; }
	int32 CountUp(int32 Machines = -1) const;
	void NoteBroken(ARFEFoe& Foe);
	int32 Chasing(const AActor* Person) const;
	FVector Crowding(const ARFEFoe& Foe) const;
	int32 TakeSlot(int32 Side, const FVector& From, ARFEFoe* Foe);
	void FreeSlot(int32 Slot, ARFEFoe* Foe);
	FVector SlotAt(int32 Slot) const { return Slots[Slot].At; }
	FVector RingSpot(int32 Side, const FVector& From, float Radius) const;

	// People, player and squad alike
	bool InOpen(const AActor* Person) const;
	FVector ChestOf(const AActor* Person) const;
	FVector HeadOf(const AActor* Person) const;
	FVector FeetOf(const AActor* Person) const;
	void Hurt(AActor* Person, float Damage, const FVector& From);
	/** Whoever this path touches first. The player has real hit volumes, so only fat shots ask about them here. */
	AActor* PersonAlong(const FVector& From, const FVector& To, float Reach, bool bPlayerToo) const;
	AActor* NearestInOpen(const FVector& At, float Range) const;
	void Blast(const FVector& At, float Radius, float Damage, const FVector& From);
	void Pool(const FVector& At);
	int32 PoolCount() const;
	bool WeldingLight(FVector& Out) const;

	// The cannon and the outpost
	/** Seconds of useful Patcher work by the player. */
	void Credit(float Seconds);
	float GetCredit() const { return Work; }
	/** How long ago the bar last moved. */
	float SinceCredit() const { return CreditAge; }
	bool IsCannonCalled() const { return bCannonCalled; }
	ARFECannon* GetCannon() const { return Cannon; }
	/** Brings it now, for the checks. */
	void CallCannon();
	FVector CannonSpot() const;
	/** The first break has come. */
	bool IsOutpostTime() const { return bOutpostTime; }
	/** The one that stands, or null. */
	ARFEOutpost* GetOutpost() const;
	const TArray<TObjectPtr<ARFEOutpost>>& GetPlots() const { return Plots; }
	void OnOutpost(ARFEOutpost* Which, bool bUp);
	int32 OutpostCount() const;
	int32 OutpostIndex(const ARFETrooper& Who) const;
	void AllowOutpost() { bOutpostTime = true; }
	ARFEOutwork* RaidNear(const FVector& At, float Range) const;
	int32 Raiding(const ARFEOutwork* What) const;
	/** Shells and globs that come down on one of them. */
	void HitOutworks(const FVector& At, float Amount);

	// Ways
	const FRFEField& WallField(int32 Side) const { return Walls[Side > 0 ? 1 : 0]; }
	const FRFEField& DoorField(int32 Side) const { return Doors[Side > 0 ? 1 : 0]; }
	/** Ways to the player. Anyone else gets an empty field and is walked at directly. */
	const FRFEField& FieldTo(const AActor* Person) const;

	// Squad
	const TArray<TObjectPtr<ARFETrooper>>& GetSquad() const { return Squad; }
	ARFETrooper* Recruit(ERFEKit Kit);
	ARFETrooper* Reinforce();
	int32 Alive() const;
	int32 CountAt(int32 Side) const;
	int32 TakePost(int32 Side, const ARFETrooper* Who, int32 Not = INDEX_NONE) const;
	FTransform PostAt(int32 Side, int32 Post) const;
	int32 GuardIndex(const ARFETrooper& Who) const;
	int32 FollowIndex(const ARFETrooper& Who) const;
	/** Something on foot is at a side wall, below what the slits can see. */
	bool AtSides(int32 Side) const;
	int32 CountSorties(int32 Side) const;
	ARFETarget* PickMark(const ARFETrooper& Who, const FVector& Eye, float Range) const;
	void NoteLost(ARFETrooper& Who);
	float GetNextRecruit() const { return Recruiting; }

	// Orders
	/** The soldier under the crosshair, if any. */
	ARFETrooper* Pointed() const;
	void Select();

	/** One line of the radio: a name, or a whole group. */
	struct FRadioRow { FString Name, Note; TArray<ARFETrooper*> Men; };
	TArray<FRadioRow> RadioRows() const;
	void SetRadio(bool bOn);
	bool IsRadioOn() const { return bRadio; }
	void RadioStep(int32 By);
	int32 RadioRow = 0, RadioOrders = 0;
	void Order(ERFEOrder What);
	ARFETrooper* GetSelected() const { return Selected; }
	/** Picks one outright, for the checks. */
	void SelectThis(ARFETrooper* Man) { Selected = Man; SelectedFor = Man ? 8.f : 0.f; }
	FTransform SpawnPoint() const;

private:
	struct FArrival { float At; ERFEFoe Kind; int32 Side; };
	struct FSlot { FVector At; int32 Side; TWeakObjectPtr<ARFEFoe> Who; };
	struct FPool { FVector At; float Left = 0.f; };
	void Clear();
	void Plan();
	void TickWaves(float DeltaSeconds);
	void TickPools(float DeltaSeconds);
	/** Fields to the bunkers, made again whenever the ground changes. */
	void Remap();
	/** False when it could not be done. Line is what to show. */
	bool OrderOne(ARFETrooper* Man, ERFEOrder What, FString& Line);
	bool bRadio = false;
	float RadioAge = 0.f;
	ARFEFoe* Grab(ERFEFoe Kind);

	UPROPERTY(Transient) TObjectPtr<ARFESingingCut> Map;
	UPROPERTY(Transient) TArray<TObjectPtr<ARFEFoe>> Foes;
	UPROPERTY(Transient) TArray<TObjectPtr<ARFETrooper>> Squad;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PoolLooks;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Steps;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Marker;
	UPROPERTY(Transient) TObjectPtr<ARFETrooper> Selected;
	UPROPERTY(Transient) TObjectPtr<ARFECannon> Cannon;
	UPROPERTY(Transient) TArray<TObjectPtr<ARFEOutpost>> Plots;
	TArray<int32> Rings[2];
	float Work = 0.f, CreditAge = 100.f;
	bool bCannonCalled = false, bOutpostTime = false;
	TArray<FArrival> Arrivals;
	TArray<FSlot> Slots;
	TArray<FPool> Pools;
	FRFEField Walls[2], Doors[2], PlayerField, Nowhere;
	TMap<int32, float> HoleFree;
	EState State = EState::Idle;
	ERFEDifficulty Difficulty = ERFEDifficulty::Medium;
	float Clock = 0.f, Fallen = 0.f, RoadHeld = 0.f, Recruiting = 0.f, FieldAge = 10.f, SelectedFor = 0.f, PoolTick = 0.f, MarkerFor = 0.f;
	int32 FieldNode = INDEX_NONE, NextArrival = 0, NextName = 0, NextHole = 0, WaveSeen = -1, QuietSeen = -1, LastTick = 0, LastShelter = -1;
	bool bRoadDone = false, bRoadPaid = false, bFirstPaid = false;
};
