#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFEKit.h"
#include "RFENav.h"
#include "RFETargets.h"
#include "RFETrooper.generated.h"

class ARFESiege;
class ARFESite;

/** What the player can ask of one soldier. */
UENUM()
enum class ERFEOrder : uint8 { Reed, Bell, Follow, Hold, Outpost };

/**
 * One of the squad. Holds a slit, guards outside when the bunker is full, repairs with a Patcher, and goes where the
 * player points. It has no collision, so it never blocks a doorway or a shot.
 */
UCLASS(NotPlaceable)
class ARFETrooper : public AActor
{
	GENERATED_BODY()

public:
	/** The outpost it was sent to, while that is its order. */
	class ARFEOutpost* GetCamp() const { return Camp.Get(); }
	ARFETrooper();
	virtual void Tick(float DeltaSeconds) override;
	void Setup(ARFESiege* InSiege, const FString& InName, ERFEKit InKit);
	/** Starts the walk from here. */
	void Appear(const FVector& Feet, ERFEOrder InOrder);
	/** Starts on a post inside, for the opening line-up. */
	void Station(int32 Side);
	void Give(ERFEOrder InOrder, const FVector& Spot = FVector::ZeroVector);
	void Hurt(float Damage, const FVector& From);
	void Eject(const FVector& Feet);
	/** Health back from a Patcher, up to full. */
	void Patch(float Amount);
	void Retire();

	/** Stepped outside to clear a side wall. */
	bool IsOnSortie() const { return Sortie > 0.f; }
	bool IsAlive() const { return Health > 0.f; }
	bool IsIdle() const { return bIdle; }
	bool IsInside(int32 Side) const;
	/** Within the walls of a working bunker. */
	bool IsSheltered() const { return Within != 0 || bManned; }
	/** Standing in the outpost. */
	bool IsManning() const { return bManned; }
	bool IsWelding() const { return bWelding; }
	FVector WeldSpot() const { return WeldAt; }
	FVector Feet() const { return GetActorLocation() - FVector(0, 0, Lift); }
	FVector Chest() const { return GetActorLocation() + FVector(0, 0, 122); }
	FVector Head() const { return GetActorLocation() + FVector(0, 0, 163); }
	virtual FVector GetVelocity() const override { return Speed; }
	float GetHealth() const { return Health; }
	const FString& Called() const { return Name; }
	int32 GetVoice() const { return Voice; }
	void SetVoice(int32 In) { Voice = In; }
	ERFEKit GetKit() const { return Kit; }
	ERFEOrder GetOrder() const { return Order; }
	/** The bunker it belongs to: -1, 1, or 0 when it follows or holds a spot. */
	int32 Belongs() const { return Order == ERFEOrder::Reed ? -1 : Order == ERFEOrder::Bell ? 1 : 0; }
	int32 GetPost() const { return Post; }
	FVector HoldingAt() const { return HoldAt; }
	bool IsGuarding() const { return bGuard; }

private:
	void Move(float DeltaSeconds);
	/** Straight to a point, turning to face the way. True when there. */
	bool Step(const FVector& To, float Pace, float DeltaSeconds);
	bool GoOutpost(float DeltaSeconds);
	TWeakObjectPtr<class ARFEOutpost> Camp;
	bool GoInside(int32 Side, const FVector& To, float DeltaSeconds);
	bool GoOutside(const FRFEField& Field, const FVector& To, float DeltaSeconds);
	void Fight(float DeltaSeconds);
	bool Sorties(int32 Home, float DeltaSeconds);
	bool Repair(float DeltaSeconds);
	/** One grenade into a crowd, when there is one worth it. */
	void Lob(float DeltaSeconds, const FVector& From);
	void PoseBody(float DeltaSeconds);
	void Lose();
	FVector Muzzle() const;
	/** Where it looks and shoots from: the muzzle, or the outer lip of the nearest slit when inside. */
	FVector Sight() const;

	UPROPERTY(Transient) TObjectPtr<ARFESiege> Siege;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Hips;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Upper;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Tool;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Skull;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Suit;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Weapon;
	UPROPERTY(Transient) TObjectPtr<ARFETarget> Mark;
	FRFELegs Limbs;
	FString Name;
	ERFEKit Kit = ERFEKit::Rattler;
	ERFEOrder Order = ERFEOrder::Reed;
	FVector Speed = FVector::ZeroVector, HoldAt = FVector::ZeroVector, WeldAt = FVector::ZeroVector, Around = FVector::ZeroVector;
	FRFEField HoldField;
	float Health = 0.f, Stride = 0.f, Run = 0.f, Down = -1.f, Look = 0.f, Rest = 1.f, Interval = 0.f, Aim = 0.f, AimPitch = 0.f, Lift = 0.f, Sheltered = 0.f, Flinch = 0.f, Puff = 0.f, Crowded = 0.f, Sortie = 0.f, Mud = 0.f, MudShown = 0.f, Gone = 0.f;
	bool bLeftFoot = false;
	int32 Post = INDEX_NONE, Within = 0, Rounds = 0, Grenades = 0;
	float LobRest = 0.f;
	int32 Voice = 1;
	bool bIdle = true, bGuard = false, bWelding = false, bManned = false;
};
