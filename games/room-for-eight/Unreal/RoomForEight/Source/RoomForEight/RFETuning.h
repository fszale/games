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
	/** Seconds to rise into the slit and to duck out of it, and the lean that goes with it in centimetres and degrees. */
	UPROPERTY(Config, EditAnywhere, Category = "View") float PeekTime = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "View") float DuckTime = 0.28f;
	UPROPERTY(Config, EditAnywhere, Category = "View") float PeekLean = 7.f;
	UPROPERTY(Config, EditAnywhere, Category = "View") float PeekRoll = 2.2f;
	UPROPERTY(Config, EditAnywhere, Category = "View") float HeadRadius = 13.f;
	UPROPERTY(Config, EditAnywhere, Category = "View") float EyeInterpSpeed = 16.f;

	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") int32 RattlerMagazine = 30;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") int32 RattlerReserve = 150;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float RattlerInterval = 0.095f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float RattlerDamage = 24.f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float HingeMultiplier = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float RattlerReloadTime = 1.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float HipSpread = 1.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float AimSpread = 0.05f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float SpreadPerShot = 0.11f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float SpreadMax = 1.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float RecoilPitch = 0.42f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float RecoilYaw = 0.17f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float RecoilRecovery = 7.f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float AimFOVScale = 0.72f;
	UPROPERTY(Config, EditAnywhere, Category = "Rattler rifle") float AimTime = 0.16f;

	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherRange = 750.f;
	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherHalfAngle = 13.f;
	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherDamagePerSecond = 130.f;
	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherBurnPerSecond = 14.f;
	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherBurnTime = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherHeatPerSecond = 22.f;
	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherCoolPerSecond = 40.f;
	/** Heat starts to fall this long after the trigger is let go, so the wait always matches the burst. */
	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherCoolDelay = 0.25f;
	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherVentPerSecond = 90.f;
	/** An overheated Scorcher stays locked until heat falls to this level. */
	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherUnlockHeat = 25.f;

	/** Seconds of flame carried outside. A working bunker tops it up. Venting never does. */
	UPROPERTY(Config, EditAnywhere, Category = "Scorcher") float ScorcherFuelSeconds = 24.f;

	UPROPERTY(Config, EditAnywhere, Category = "Patcher") float WeldReach = 230.f;
	UPROPERTY(Config, EditAnywhere, Category = "Patcher") float WeldPerSecond = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Patcher") float BraceTime = 0.8f;
	UPROPERTY(Config, EditAnywhere, Category = "Patcher") float PlateLifetime = 10.f;
	/** Health per second given to a soldier, and how close to stand. */
	UPROPERTY(Config, EditAnywhere, Category = "Patcher") float PatchPerSecond = 40.f;
	UPROPERTY(Config, EditAnywhere, Category = "Patcher") float PatchReach = 260.f;

	// The siege cannon. Earned by the player's own repairing, building and patching, never by shooting.
	/** Seconds of useful Patcher work that fill the bar, and the first moment the airship may come. */
	UPROPERTY(Config, EditAnywhere, Category = "Siege cannon") float CannonNeed = 45.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege cannon") float CannonFrom = 160.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege cannon") float CannonRest = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege cannon") float CannonRadius = 620.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege cannon") float CannonDamage = 420.f;
	/** The most of a wave one shell may reach, whatever stands in its radius. Three at least. */
	UPROPERTY(Config, EditAnywhere, Category = "Siege cannon") float CannonShare = 0.45f;
	/** And never more than this many with one shell. */
	UPROPERTY(Config, EditAnywhere, Category = "Siege cannon") int32 CannonMost = 8;
	/** Health lost to each shot of its own, out of 100, and mended per second. */
	UPROPERTY(Config, EditAnywhere, Category = "Siege cannon") float CannonWear = 5.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege cannon") float CannonRepair = 12.f;

	// The extra bunker. A first proposal, made to be judged while playing.
	UPROPERTY(Config, EditAnywhere, Category = "Outpost") float OutpostBuild = 15.f;
	UPROPERTY(Config, EditAnywhere, Category = "Outpost") float OutpostStructure = 60.f;
	UPROPERTY(Config, EditAnywhere, Category = "Outpost") float OutpostRepair = 8.f;
	UPROPERTY(Config, EditAnywhere, Category = "Outpost") int32 OutpostRoom = 4;
	/** Seconds before the rubble of a fallen one can be built on again. */
	UPROPERTY(Config, EditAnywhere, Category = "Outpost") float OutpostRest = 60.f;
	/** Enemies clawing at the cannon or the outpost do this much more than at a bunker wall, and how many may at once. */
	UPROPERTY(Config, EditAnywhere, Category = "Outpost") float RaidScale = 2.f;
	UPROPERTY(Config, EditAnywhere, Category = "Outpost") int32 MaxRaiders = 4;
	/** An outpost draws a few more, but only for this long each. Most go on to the bunker. */
	UPROPERTY(Config, EditAnywhere, Category = "Outpost") int32 OutpostRaiders = 6;
	UPROPERTY(Config, EditAnywhere, Category = "Outpost") float RaidPatience = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Outpost") int32 OutpostsAtOnce = 2;

	// The outpost's machine gun. Rounds come back slowly from an empty belt and quickly near a full one.
	UPROPERTY(Config, EditAnywhere, Category = "Mounted gun") float MountDamage = 26.f;
	UPROPERTY(Config, EditAnywhere, Category = "Mounted gun") float MountInterval = 0.07f;
	UPROPERTY(Config, EditAnywhere, Category = "Mounted gun") float MountBelt = 100.f;
	UPROPERTY(Config, EditAnywhere, Category = "Mounted gun") float MountDelay = 0.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Mounted gun") float MountSlow = 6.f;
	UPROPERTY(Config, EditAnywhere, Category = "Mounted gun") float MountFast = 70.f;
	/** The reload pause after running dry, and how much of the belt must be back before it fires again. */
	UPROPERTY(Config, EditAnywhere, Category = "Mounted gun") float MountPause = 0.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Mounted gun") float MountUnlock = 0.25f;
	UPROPERTY(Config, EditAnywhere, Category = "Mounted gun") float MountSpread = 0.9f;

	// Missile turrets. Every one that stands adds flyers to every air group.
	UPROPERTY(Config, EditAnywhere, Category = "Turret") float TurretBuild = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Turret") float TurretStructure = 70.f;
	UPROPERTY(Config, EditAnywhere, Category = "Turret") float TurretRepair = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Turret") float TurretRest = 45.f;
	UPROPERTY(Config, EditAnywhere, Category = "Turret") float TurretRange = 5600.f;
	UPROPERTY(Config, EditAnywhere, Category = "Turret") float TurretLoad = 2.8f;
	UPROPERTY(Config, EditAnywhere, Category = "Turret") float MissileDamage = 120.f;
	UPROPERTY(Config, EditAnywhere, Category = "Turret") float MissileSpeed = 3600.f;
	UPROPERTY(Config, EditAnywhere, Category = "Turret") float AirPerTurret = 1.5f;

	// The dropship and the signal mast.
	UPROPERTY(Config, EditAnywhere, Category = "Siege") float DropshipStructure = 150.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege") float DropshipRepair = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege") float DropshipTime = 45.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege") float MastTime = 70.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege") float MastRepair = 14.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege") float MastWind = 1.7f;

	// Squad training, per level. Two levels each.
	UPROPERTY(Config, EditAnywhere, Category = "Training") float ArmorPerLevel = 0.18f;
	UPROPERTY(Config, EditAnywhere, Category = "Training") float WeldPerLevel = 0.30f;
	UPROPERTY(Config, EditAnywhere, Category = "Training") float AimPerLevel = 0.20f;

	// Flares.
	UPROPERTY(Config, EditAnywhere, Category = "Flare") float FlareRestMin = 30.f;
	UPROPERTY(Config, EditAnywhere, Category = "Flare") float FlareRestMax = 45.f;
	UPROPERTY(Config, EditAnywhere, Category = "Flare") float FlareCall = 25.f;

	// Grenades. Each kit has its own pouch, refilled slowly in a working bunker. They never hurt our own side.
	UPROPERTY(Config, EditAnywhere, Category = "Grenades") int32 RattlerGrenades = 2;
	UPROPERTY(Config, EditAnywhere, Category = "Grenades") int32 ScorcherGrenades = 6;
	UPROPERTY(Config, EditAnywhere, Category = "Grenades") float GrenadeRefill = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Grenades") float GrenadeRest = 0.9f;
	UPROPERTY(Config, EditAnywhere, Category = "Grenades") float GrenadeSpeed = 1900.f;
	UPROPERTY(Config, EditAnywhere, Category = "Grenades") float GrenadeFuse = 1.7f;
	UPROPERTY(Config, EditAnywhere, Category = "Grenades") float GrenadeRadius = 430.f;
	UPROPERTY(Config, EditAnywhere, Category = "Grenades") float GrenadeDamage = 150.f;
	/** What a squad grenade does beside the player's own, and the seconds between two throws by one soldier. */
	UPROPERTY(Config, EditAnywhere, Category = "Grenades") float TrooperGrenade = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Grenades") float TrooperGrenadeRest = 14.f;

	/** Seconds inside a working bunker before health starts to return. Leaving resets it. Hits do not. */
	UPROPERTY(Config, EditAnywhere, Category = "Bunker healing") float HealDelay = 2.f;
	/** Health per second at or below HealLowHealth, rising evenly to HealFastRate at HealHighHealth. */
	UPROPERTY(Config, EditAnywhere, Category = "Bunker healing") float HealSlowRate = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker healing") float HealFastRate = 8.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker healing") float HealLowHealth = 25.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker healing") float HealHighHealth = 75.f;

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
	// How enemies go down. The rest of the time one of the quieter deaths is picked.
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float BurstChance = 0.12f;
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float BurstChanceBlast = 0.4f;
	/** Seconds before another one may burst, so it stays a treat. */
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float BurstRest = 1.2f;
	/** Pause underground between leaving the fight and breaking the crust again. */
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float TargetReturnTime = 3.5f;
	/** Time from the first crack in the crust to standing clear of the burrow. */
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float EmergeTime = 1.7f;
	UPROPERTY(Config, EditAnywhere, Category = "Targets") float DigInTime = 1.3f;

	// Passing traffic. Scenery only, never a threat.
	UPROPERTY(Config, EditAnywhere, Category = "Sky") float FlybyRestMin = 45.f;
	UPROPERTY(Config, EditAnywhere, Category = "Sky") float FlybyRestMax = 90.f;
	UPROPERTY(Config, EditAnywhere, Category = "Sky") float FlybyTime = 48.f;

	// Bunkers.
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float BunkerStructure = 130.f;
	/** Left below a third this long, a bunker keeps a scar. */
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float ScarTime = 20.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float ScarCost = 8.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") int32 MostScars = 4;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float ShieldPerLevel = 50.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float RepairInside = 5.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float RepairOutside = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float RechargePerSecond = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float InstallTime = 4.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float RebuildClearTime = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float RebuildTime = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float RebuildStructure = 50.f;
	/** Two and three builders together work this many times faster than one. */
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float TwoBuilders = 1.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Bunker") float ThreeBuilders = 1.9f;

	// What each attack takes off a bunker.
	UPROPERTY(Config, EditAnywhere, Category = "Damage to bunkers") float SkirlClaw = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to bunkers") float AcidHit = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to bunkers") float HusherHit = 4.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to bunkers") float BorerPulse = 8.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to bunkers") float BoltHit = 2.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to bunkers") float AnchorShell = 10.f;

	// What each attack takes off a person.
	UPROPERTY(Config, EditAnywhere, Category = "Damage to people") float LeapDamage = 14.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to people") float SprayDamage = 14.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to people") float LobDamage = 22.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to people") float NeedleDamage = 7.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to people") float BoltDamage = 8.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to people") float BeamDamage = 9.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to people") float BlastDamage = 45.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to people") float AcidPerSecond = 7.f;
	UPROPERTY(Config, EditAnywhere, Category = "Damage to people") float AcidTime = 4.f;

	// Hunting.
	UPROPERTY(Config, EditAnywhere, Category = "Hunting") float NoticeRange = 4000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Hunting") float NoticeTime = 0.7f;
	UPROPERTY(Config, EditAnywhere, Category = "Hunting") int32 MaxChasers = 6;
	UPROPERTY(Config, EditAnywhere, Category = "Hunting") float LoseSightTime = 3.f;

	// Swarm and machines.
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float WeeperHealth = 130.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float WeeperSpeed = 560.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float BorerHealth = 460.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float BorerSpeed = 270.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float HusherHealth = 320.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float StriderPlate = 220.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float StriderHealth = 170.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float StriderSpeed = 380.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float AnchorPlate = 420.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float AnchorHealth = 300.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float AnchorSpeed = 240.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float SkiffPlate = 160.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float SkiffHealth = 160.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float ShrikeHealth = 95.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float SliverHealth = 170.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float SliverSpeed = 330.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float SliverRush = 860.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float SliverClaw = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float SliverDamage = 24.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float NestHealth = 1500.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float GlutHealth = 7000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float GlutSpeed = 170.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float GlutStamp = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Enemies") float PlateMendTime = 6.f;

	// Squad.
	UPROPERTY(Config, EditAnywhere, Category = "Squad") int32 StartPerBunker = 4;
	UPROPERTY(Config, EditAnywhere, Category = "Squad") int32 PerBunker = 8;
	UPROPERTY(Config, EditAnywhere, Category = "Squad") int32 SquadLimit = 22;
	UPROPERTY(Config, EditAnywhere, Category = "Squad") float BarracksTime = 30.f;
	UPROPERTY(Config, EditAnywhere, Category = "Squad") float TrooperSpeed = 520.f;
	UPROPERTY(Config, EditAnywhere, Category = "Squad") float TrooperDamage = 8.f;
	/** How much a squad Patcher does beside the player's own. */
	UPROPERTY(Config, EditAnywhere, Category = "Squad") float TrooperWeld = 0.35f;

	// The night's work.
	UPROPERTY(Config, EditAnywhere, Category = "Siege") float LoseTime = 30.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege") float HoldRoadTime = 20.f;
	UPROPERTY(Config, EditAnywhere, Category = "Siege") float SiegeDownedTime = 4.f;
};
