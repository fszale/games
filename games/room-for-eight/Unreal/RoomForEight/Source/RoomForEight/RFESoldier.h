#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RFEKit.h"
#include "RFESoldier.generated.h"

class UCameraComponent;
class USphereComponent;
class UCapsuleComponent;
class UInputAction;
class UInputMappingContext;
class ARFEInteractable;
struct FInputActionValue;

/** One row per gameplay action. Each has its own binding in URFEProfile. Append new ones before Count. */
UENUM()
enum class ERFEAction : uint8
{
	Forward, Left, Back, Right, Sprint, Crouch, Jump, Vault, Peek, Fire, Alternate, Reload, Interact,
	Order, OrderReed, OrderBell, OrderFollow, OrderHold, Grenade, OrderOutpost, Radio, Count UMETA(Hidden)
};

/** The first-person body: movement, eyes, hit volumes and health. The carried kit lives in URFEKit. */
UCLASS()
class ARFESoldier : public ACharacter
{
	GENERATED_BODY()

public:
	ARFESoldier();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
	virtual void PawnClientRestart() override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual FVector GetPawnViewLocation() const override;

	static FKey DefaultKey(ERFEAction Action);
	static const TCHAR* ActionName(ERFEAction Action);
	/** Rebuilds the input mapping from the saved profile. */
	void ApplyBindings();

	bool Held(ERFEAction Action) const { return bHeld[static_cast<int32>(Action)]; }
	bool IsSprinting() const { return bSprinting; }
	bool IsSliding() const { return bSliding; }
	bool IsAirborne() const;
	bool IsVaulting() const { return VaultAlpha >= 0.f; }
	bool IsAiming() const;
	bool IsPeeking() const { return PeekAlpha > 0.6f; }
	bool WantsPeek() const;
	bool IsDown() const { return DownTime >= 0.f; }
	float GetHealth() const { return Health; }
	/** Health per second a working bunker gives at this health. Slow near critical, faster as it comes back. */
	static float HealRate(float AtHealth);
	/** 0 to 1 while waiting for healing to start, 1 while it runs, 0 when there is nothing to heal or nowhere to do it. */
	float GetHealAlpha() const;
	float GetPeekAlpha() const { return PeekAlpha; }
	float GetHurt() const { return Hurt; }
	/** 0 at a quarter health and above, 1 at nothing. */
	float GetDanger() const { return IsDown() ? 0.f : FMath::Clamp((LowHealth - Health) / LowHealth + (Health < LowHealth ? 0.35f : 0.f), 0.f, 1.f); }
	static constexpr float LowHealth = 30.f;
	/** Something burst close by and some of it is on the visor. */
	void Splash(const FLinearColor& Color, float Amount);
	/** Something big went off. 1 is close to a cannon. Follows the camera motion setting. */
	void Jolt(float Amount) { Shaking = FMath::Max(Shaking, Amount); }
	struct FBlot { FVector2D At; float Size, Age, Seed; FLinearColor Color; };
	const TArray<FBlot>& GetBlots() const { return Blots; }
	FVector GetHurtFrom() const { return HurtFrom; }
	float GetDownTime() const { return DownTime; }
	float SpeedXY() const { return GetVelocity().Size2D(); }

	/** Points that incoming fire has to reach. Both follow the eyes. */
	FVector HeadPoint() const;
	FVector ChestPoint() const;
	FVector Feet() const;

	/** -1 inside Reed, 1 inside Bell, 0 outside or in a shelter that has stopped working. Judged at the feet, never the camera. */
	int32 GetShelter() const;
	/** A working bunker supplies ammunition and fuel. */
	bool IsSupplied() const { return GetShelter() != 0; }
	/** Holding a valid rack exchange right now. Nothing else grants protection. */
	bool IsExchanging() const;
	/** Seconds of glow left after a shot was turned away during an exchange. */
	float GetShrug() const { return Shrug; }

	void TakeSpike(float Damage, const FVector& From);
	void AddRecoil(float Pitch, float Yaw);
	/** Fresh body at a spawn point. Placeholder for the squad takeover. */
	void ResetAt(const FTransform& Where);
	/** Thrown clear of a falling bunker. Health, tool and rounds stay as they are. */
	void Eject(const FVector& Feet);
	/** Bumped on every hit. Timed work compares it to notice an interruption. */
	int32 HitCount = 0;

	/** Hands on an outpost's gun, or off it with null. */
	void Mount(class ARFEMountedGun* What);
	class ARFEMountedGun* GetMount() const { return Mounted; }
	ARFEInteractable* GetFocus() const { return Focus; }
	float GetMud() const { return Mud; }
	float GetVisorWater() const { return VisorWater; }
	/** Something threw the ground at them. */
	void Muddy(float Amount) { VisorDirt = FMath::Min(1.f, VisorDirt + Amount); }
	float GetInteractAlpha() const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Eyes;
	UPROPERTY(VisibleAnywhere) TObjectPtr<URFEKit> Kit;

private:
	void OnPressed(ERFEAction Action);
	void OnReleased(ERFEAction Action);
	void OnLook(const FInputActionValue& Value);

	void TickMove(float DeltaSeconds);
	void TickSlide(float DeltaSeconds);
	void TickEyes(float DeltaSeconds);
	void TickRecoil(float DeltaSeconds);
	void TickInteract(float DeltaSeconds);
	void StartSlide();
	void StopSlide();
	bool TryVault();
	bool TryJump();
	void TickVault(float DeltaSeconds);
	void PlaceEyes();
	FVector2D MoveInput() const;

	UPROPERTY() TObjectPtr<USphereComponent> HeadHit;
	UPROPERTY() TObjectPtr<UCapsuleComponent> BodyHit;
	UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> Actions;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY(Transient) TObjectPtr<ARFEInteractable> Focus;

	UPROPERTY(Transient) TObjectPtr<class ARFEMountedGun> Mounted;

	/** What is on the visor, 0 to 1 each. Rain and mud build up outside and clear under a roof. */
	void TickVisor(float DeltaSeconds);
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Visor;
	float VisorWater = 0.f, VisorDirt = 0.f, VisorSlime = 0.f, Mud = 0.f;
	int32 StepSide = 1;

	bool bHeld[static_cast<int32>(ERFEAction::Count)] = {};
	bool bPeekToggled = false;
	bool bSprinting = false, bSliding = false;
	float SlideTime = 0.f, SlideRest = 0.f;
	float EyeHeight = 165.f, PeekAlpha = 0.f, PeekPhase = 0.f, HeartIn = 0.f, Shaking = 0.f, Roll = 0.f, FovKick = 0.f, BobPhase = 0.f, LandDip = 0.f;
	float VaultAlpha = -1.f, VaultLength = 0.4f, VaultSpeed = 0.f;
	FVector VaultFrom = FVector::ZeroVector, VaultOver = FVector::ZeroVector, VaultTo = FVector::ZeroVector;
	FVector2D KickPending = FVector2D::ZeroVector;
	float KickToRecover = 0.f, SinceKick = 1.f;
	float Health = 100.f, Hurt = 0.f, DownTime = -1.f, StepDistance = 0.f;
	FVector HurtFrom = FVector::ZeroVector;
	float InteractTime = 0.f, ShelterTime = 0.f;
	int32 InteractHits = 0;
	bool bInteractSpent = false, bWasFalling = false, bExchanging = false;
	float Shrug = 0.f;
	TArray<FBlot> Blots;
};
