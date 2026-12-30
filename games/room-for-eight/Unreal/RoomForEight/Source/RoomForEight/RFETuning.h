#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "RFETuning.generated.h"

/**
 * Every balance number for the firing lane. Edit under Project Settings > Game > Room for Eight,
 * or in Config/DefaultGame.ini. Distances are centimetres and times are seconds.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Room for Eight"))
class URFETuning : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const URFETuning& Get() { return *GetDefault<URFETuning>(); }
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Movement. The causeway and trench lengths are laid out against SprintSpeed.
	UPROPERTY(Config, EditAnywhere, Category = "Movement") float WalkSpeed = 430.f;
	UPROPERTY(Config, EditAnywhere, Category = "Movement") float SprintSpeed = 620.f;
	UPROPERTY(Config, EditAnywhere, Category = "Movement") float CrouchSpeed = 230.f;
	UPROPERTY(Config, EditAnywhere, Category = "Movement") float AimSpeed = 260.f;
	UPROPERTY(Config, EditAnywhere, Category = "Movement") float WeldSpeed = 130.f;
	UPROPERTY(Config, EditAnywhere, Category = "Movement") float Acceleration = 4200.f;
	UPROPERTY(Config, EditAnywhere, Category = "Movement") float Braking = 3200.f;

	UPROPERTY(Config, EditAnywhere, Category = "Slide") float SlideSpeed = 800.f;
	UPROPERTY(Config, EditAnywhere, Category = "Slide") float SlideDeceleration = 480.f;
	UPROPERTY(Config, EditAnywhere, Category = "Slide") float SlideMaxTime = 0.95f;
	UPROPERTY(Config, EditAnywhere, Category = "Slide") float SlideEndSpeed = 280.f;
	UPROPERTY(Config, EditAnywhere, Category = "Slide") float SlideCooldown = 0.45f;

	UPROPERTY(Config, EditAnywhere, Category = "Vault") float VaultMinHeight = 45.f;
	UPROPERTY(Config, EditAnywhere, Category = "Vault") float VaultMaxHeight = 135.f;
	UPROPERTY(Config, EditAnywhere, Category = "Vault") float VaultReach = 95.f;
	UPROPERTY(Config, EditAnywhere, Category = "Vault") float VaultTime = 0.42f;

	/** Clearance of a flat jump. Low cover starts at 78, so a rib still needs a vault. */
	UPROPERTY(Config, EditAnywhere, Category = "Jump") float JumpHeight = 62.f;

	// Eye heights above the feet. The firing slit spans 182 to 214, so only a peeking head clears the sill.
	UPROPERTY(Config, EditAnywhere, Category = "View") float StandEye = 165.f;
	UPROPERTY(Config, EditAnywhere, Category = "View") float CrouchEye = 105.f;
	UPROPERTY(Config, EditAnywhere, Category = "View") float SlideEye = 78.f;
	UPROPERTY(Config, EditAnywhere, Category = "View") float PeekRise = 31.f;
	UPROPERTY(Config, EditAnywhere, Category = "View") float HeadRadius = 13.f;
	UPROPERTY(Config, EditAnywhere, Category = "View") float EyeInterpSpeed = 16.f;

	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") int32 TineMagazine = 30;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") int32 TineReserve = 150;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float TineInterval = 0.095f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float TineDamage = 24.f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float HingeMultiplier = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float TineReloadTime = 1.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float HipSpread = 1.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float AimSpread = 0.05f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float SpreadPerShot = 0.11f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float SpreadMax = 1.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float RecoilPitch = 0.42f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float RecoilYaw = 0.17f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float RecoilRecovery = 7.f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float AimFOVScale = 0.72f;
	UPROPERTY(Config, EditAnywhere, Category = "Tine rifle") float AimTime = 0.16f;

	UPROPERTY(Config, EditAnywhere, Category = "Kiln") float KilnRange = 750.f;
	UPROPERTY(Config, EditAnywhere, Category = "Kiln") float KilnHalfAngle = 13.f;
	UPROPERTY(Config, EditAnywhere, Category = "Kiln") float KilnDamagePerSecond = 130.f;
	UPROPERTY(Config, EditAnywhere, Category = "Kiln") float KilnBurnPerSecond = 14.f;
	UPROPERTY(Config, EditAnywhere, Category = "Kiln") float KilnBurnTime = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Kiln") float KilnHeatPerSecond = 22.f;
	UPROPERTY(Config, EditAnywhere, Category = "Kiln") float KilnCoolPerSecond = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Kiln") float KilnVentPerSecond = 60.f;
	/** An overheated Kiln stays locked until heat falls to this level. */
	UPROPERTY(Config, EditAnywhere, Category = "Kiln") float KilnUnlockHeat = 25.f;

	/** Seconds of flame carried outside. A working bunker tops it up. Venting never does. */
	UPROPERTY(Config, EditAnywhere, Category = "Kiln") float KilnFuelSeconds = 24.f;

	UPROPERTY(Config, EditAnywhere, Category = "Spindle") float WeldReach = 230.f;
	UPROPERTY(Config, EditAnywhere, Category = "Spindle") float WeldPerSecond = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Spindle") float BraceTime = 0.8f;
	UPROPERTY(Config, EditAnywhere, Category = "Spindle") float PlateLifetime = 10.f;

	UPROPERTY(Config, EditAnywhere, Category = "Kit rack") float RackExchangeTime = 3.f;

	// Practice fire. Placeholder drill rules until the Chorus arrive.
	UPROPERTY(Config, EditAnywhere, Category = "Incoming fire") float SpikeDamage = 22.f;
	UPROPERTY(Config, EditAnywhere, Category = "Incoming fire") float SpikeSpeed = 4200.f;
	UPROPERTY(Config, EditAnywhere, Category = "Incoming fire") float SpikeWindup = 0.75f;
	UPROPERTY(Config, EditAnywhere, Category = "Incoming fire") float SpikeRestMin = 2.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Incoming fire") float SpikeRestMax = 4.4f;
	/** 0 fires at where you are, 1 leads a steady sprint perfectly. */
	UPROPERTY(Config, EditAnywhere, Category = "Incoming fire") float SpikeLead = 0.55f;
	UPROPERTY(Config, EditAnywhere, Category = "Incoming fire") float DownedTime = 2.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Targets") float SkirlHealth = 90.f;
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float SkirlSpeed = 720.f;
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float SpitterHealth = 130.f;
	/** Pause underground between leaving the fight and breaking the crust again. */
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float TargetReturnTime = 3.5f;
	/** Time from the first crack in the crust to standing clear of the burrow. */
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float EmergeTime = 1.7f;
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float DigInTime = 1.3f;

	// Passing traffic. Scenery only, never a threat.
	UPROPERTY(Config, EditAnywhere, Category = "Sky") float FlybyRestMin = 45.f;
	UPROPERTY(Config, EditAnywhere, Category = "Sky") float FlybyRestMax = 90.f;
	UPROPERTY(Config, EditAnywhere, Category = "Sky") float FlybyTime = 48.f;
};
