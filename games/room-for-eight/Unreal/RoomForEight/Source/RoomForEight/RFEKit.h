#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RFEKit.generated.h"

class ARFESoldier;
class ARFESeam;
class ARFEInteractable;
class ARFETarget;
class ARFETrooper;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class USceneComponent;

UENUM()
enum class ERFEKit : uint8 { Rattler, Scorcher, Patcher };

/** The one kit a soldier carries. Ammunition and heat belong to the body, so a later takeover keeps them. */
UCLASS()
class URFEKit : public UActorComponent
{
	GENERATED_BODY()

public:
	URFEKit();
	virtual void BeginPlay() override;

	/** Called by the soldier after movement and eyes, so every shot leaves from the current view. */
	void Advance(float DeltaSeconds);
	/** Swaps the tool in hand. Rounds, fuel and heat stay with the body, so a swap outside refills nothing. */
	void Equip(ERFEKit InKind);
	/** Everything a fresh soldier starts with, including a cold Scorcher. */
	void Issue();
	/** A working bunker's supply: spare rounds and fuel. It leaves the magazine and the heat alone. */
	void Resupply();
	void Reload();
	/** Throws one from the kit's own pouch. False when it is empty, too soon, or the throw would hit the wall in front. */
	bool Throw();
	int32 GetGrenades() const { return Pouch[static_cast<int32>(Kind)]; }
	static int32 GrenadesFor(ERFEKit InKind);
	void Interrupt();

	ERFEKit GetKind() const { return Kind; }
	static const TCHAR* Name(ERFEKit InKind);
	bool WantsAim() const;
	/** Firing, flaming, venting, welding or bracing. Any of these ends a sprint. */
	bool IsBusy() const;
	bool IsWelding() const { return bWelding; }
	bool IsFlaming() const { return bFlaming; }
	float GetAimAlpha() const { return AimAlpha; }
	int32 GetMagazine() const { return Magazine; }
	int32 GetReserve() const { return Reserve; }
	/** 0 to 1. */
	float GetFuel() const;
	bool IsSupplied() const { return bSupplied; }
	/** No rounds or no fuel left, and nothing here to replace them. */
	bool IsSpent() const;
	/** Counts down after walking in short of supplies. */
	float GetResupplyNote() const { return ResupplyNote; }
	bool IsReloading() const { return ReloadLeft > 0.f; }
	float GetReloadAlpha() const;
	float GetHeat() const { return Heat; }
	bool IsOverheated() const { return bOverheated; }
	bool IsVenting() const { return bVenting; }
	float GetBraceAlpha() const;
	float GetSpread() const;
	ARFESeam* GetSeam() const;
	/** Whatever the Patcher is pointed at within reach. */
	ARFEInteractable* GetWork() const { return Work; }
	FVector WeldPoint() const;
	/** The wounded soldier the Patcher is pointed at, and whether it is healing them now. */
	ARFETrooper* GetPatient() const { return Patient; }
	bool IsMending() const { return bMending; }
	float GetHitMark() const { return HitMark; }
	bool WasHinge() const { return bHingeMark; }
	/** The last shot only cost it armour. */
	bool WasPlate() const { return bPlateMark; }
	/** Fades after something the player hit went down. */
	float GetKillMark() const { return KillMark; }
	void NoteKill();
	/** The mounted gun landed one. */
	void NoteHit(bool bHinge, bool bPlate) { HitMark = 1.f; bHingeMark = bHinge; bPlateMark = bPlate; }

	/** Shots land where the eyes point unless the muzzle itself is blocked. */
	bool Trace(const FVector& Direction, float Range, FHitResult& OutHit) const;
	FVector MuzzlePoint() const;

	int32 ShotsFired = 0, ShotsHit = 0;

private:
	void AdvanceRattler(float DeltaSeconds);
	void AdvanceScorcher(float DeltaSeconds);
	void AdvancePatcher(float DeltaSeconds);
	void FireRattler();
	void BuildModel();
	void AnimateModel(float DeltaSeconds);
	void SetLoop(const TCHAR* Sound, bool bOn, float Volume);
	bool TriggerDown() const;
	bool AlternateDown() const;
	ARFESoldier* Soldier() const;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Model;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> MagazinePart;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> HeatMid;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Loop;
	UPROPERTY(Transient) TObjectPtr<ARFEInteractable> Work;
	UPROPERTY(Transient) TObjectPtr<ARFETrooper> Patient;

	ERFEKit Kind = ERFEKit::Rattler;
	int32 Magazine = 30, Reserve = 150;
	int32 Pouch[3] = { 2, 6, 0 };
	float Refill = 0.f, ThrowRest = 0.f, SinceFlame = 10.f;
	float Fuel = 24.f, ResupplyNote = 0.f;
	bool bSupplied = false;
	float Cooldown = 0.f, ReloadLeft = 0.f, Bloom = 0.f, AimAlpha = 0.f, Heat = 0.f;
	float BraceHeld = 0.f, FlameTick = 0.f, FlamePuff = 0.f, HitMark = 0.f, KillMark = 0.f, WeldPuff = 0.f;
	bool bOverheated = false, bVenting = false, bFlaming = false, bWelding = false, bMending = false, bHingeMark = false, bPlateMark = false, bDryClick = false, bBraced = false;
	int32 BurstIndex = 0;
	float KickBack = 0.f, KickUp = 0.f, Lowered = 0.f, Bob = 0.f, EquipRise = 1.f;
	FVector2D Sway = FVector2D::ZeroVector;
	FRotator LastLook = FRotator::ZeroRotator;
};
