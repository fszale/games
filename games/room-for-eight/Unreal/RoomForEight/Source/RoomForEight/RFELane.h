#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFEFx.h"
#include "RFEKit.h"
#include "RFENav.h"
#include "RFELane.generated.h"

class ARFESoldier;
class ARFESkirl;
class ARFEBurrow;
class ARFESpitter;
class ARFEMusic;
class ARFESky;
class ARFESite;
class UPointLightComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** Something a soldier looks at and holds Interact on. */
UCLASS(Abstract, NotPlaceable)
class ARFEInteractable : public AActor
{
	GENERATED_BODY()

public:
	ARFEInteractable();
	/** Ray against the marked volume. Walls in front of it block the look. */
	bool LookedAt(const FVector& From, const FVector& Direction, float MaxDistance, float& OutDistance) const;
	virtual bool CanUse(const ARFESoldier& Soldier) const { return true; }
	virtual float HoldTime() const { return 0.f; }
	/** An indoor kit exchange. Holding one protects the soldier. Outdoor lockers must leave this false. */
	virtual bool IsExchange() const { return false; }
	/** Why holding would do nothing. Empty when it would work. */
	virtual FString Refusal(const ARFESoldier& Soldier) const { return FString(); }
	virtual FString Prompt(const ARFESoldier& Soldier) const { return FString(); }
	virtual void Use(ARFESoldier& Soldier) {}

	/** Something a Patcher works on by holding the trigger. */
	virtual bool CanWeld(const ARFESoldier& Soldier) const { return false; }
	/** One frame of work from one builder. bOutside is judged at the builder's feet. */
	virtual void WeldFor(float DeltaSeconds, bool bOutside, float Skill = 1.f) {}
	virtual FVector SparkPoint() const { return GetActorLocation(); }
	/** What the ring around the crosshair shows, 0 to 1, and the words beside it. */
	virtual float WeldAlpha() const { return 0.f; }
	virtual FString WeldLabel() const { return FString(); }

	FVector HalfSize = FVector(20, 45, 45);
};

/** Powered indoor rack holding one kit type. Three protected seconds to swap. The old kit goes back only at the end. */
UCLASS(NotPlaceable)
class ARFERack : public ARFEInteractable
{
	GENERATED_BODY()

public:
	void Setup(ERFEKit InKit);
	virtual float HoldTime() const override;
	virtual bool IsExchange() const override { return true; }
	virtual bool CanUse(const ARFESoldier& Soldier) const override;
	virtual FString Refusal(const ARFESoldier& Soldier) const override;
	virtual FString Prompt(const ARFESoldier& Soldier) const override;
	virtual void Use(ARFESoldier& Soldier) override;
	ERFEKit Kit = ERFEKit::Rattler;
};

/** Drill switch for practice fire. */
UCLASS(NotPlaceable)
class ARFEDrillSwitch : public ARFEInteractable
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	/** Practice only. A siege does not take requests. */
	virtual bool CanUse(const ARFESoldier& Soldier) const override;
	virtual FString Prompt(const ARFESoldier& Soldier) const override;
	virtual void Use(ARFESoldier& Soldier) override;

private:
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Lamp;
};

/** A breach in a bunker wall. Spikes come through until welding closes it or a brace covers it. */
UCLASS(NotPlaceable)
class ARFESeam : public ARFEInteractable
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	/** Used by the Patcher rig only. */
	virtual bool CanUse(const ARFESoldier& Soldier) const override { return false; }
	virtual bool CanWeld(const ARFESoldier& Soldier) const override { return true; }
	virtual void WeldFor(float DeltaSeconds, bool bOutside, float Skill) override;
	virtual FVector SparkPoint() const override { return WeldPoint(); }
	virtual float WeldAlpha() const override { return Integrity / 100.f; }
	virtual FString WeldLabel() const override;

	void Weld(float Amount);
	void Brace(float Seconds);
	void Break();
	/** Whole again, for the start of a siege. */
	void Close();
	bool HasPlate() const { return PlateLeft > 0.f; }
	float GetPlateLeft() const { return PlateLeft; }
	float GetIntegrity() const { return Integrity; }
	FVector WeldPoint() const;

	static constexpr float Start = 40.f;

private:
	void Refresh();
	static constexpr int32 Slats = 6;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Strips;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> StripLooks;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Plate;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PlateLook;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Edge;
	float Integrity = Start, PlateLeft = 0.f, Heat = 0.f;
};

/**
 * The Singing Cut. Place one in a level and it builds the terrain, both bunkers, both crossings and the light.
 * X is north, Y is east. Simple hidden boxes carry most of the collision under the generated meshes, so
 * Tools/make_art.py repeats these layout numbers. Change both together. It also spawns the burrows and practice targets.
 */
UCLASS()
class ARFESingingCut : public AActor
{
	GENERATED_BODY()

public:
	ARFESingingCut();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	/** Centre to centre distance between Reed and Bell. */
	UPROPERTY(VisibleAnywhere, Category = "Layout") float SiteSpacing = 4500.f;
	/** How far south the covered trench runs. Sets its crossing time. */
	UPROPERTY(VisibleAnywhere, Category = "Layout") float TrenchSouth = 1770.f;
	UPROPERTY(VisibleAnywhere, Category = "Layout") float DeckHeight = 240.f;

	FVector Reed() const { return FVector(0, -SiteSpacing * 0.5f, 0); }
	FVector Bell() const { return FVector(0, SiteSpacing * 0.5f, 0); }

	/** Which working shelter these feet stand inside: -1 Reed, 1 Bell, 0 neither. Doorways count from the inner face of the wall. */
	int32 ShelterAt(const FVector& Feet) const;
	/**
	 * The one switch between a shelter and its services. Supply, fuel and exchange protection all ask ShelterAt, and that asks here.
	 * ARFESite calls SetWorking(Site, false) on collapse and true after a rebuild.
	 */
	bool IsWorking(int32 Site) const { return bWorking[Site > 0 ? 1 : 0]; }
	void SetWorking(int32 Site, bool bNow) { bWorking[Site > 0 ? 1 : 0] = bNow; }
	/** The bunker itself, with its health, shield and damage. */
	ARFESite* Site(int32 Side) const { return Sites.IsValidIndex(Side > 0 ? 1 : 0) ? Sites[Side > 0 ? 1 : 0] : nullptr; }
	FVector Center(int32 Side) const { return Side < 0 ? Reed() : Bell(); }
	/** Which bunker this point touches, walls and skirts included: -1, 1 or 0. */
	int32 WallAt(const FVector& At, float Margin = 60.f) const;
	/** Lamps of a fallen bunker go out. */
	void SetLamps(int32 Side, bool bOn);
	/** The barracks door, where reinforcements come out. */
	FVector Barracks() const { return FVector(-2380, 0, 0); }
	/** Light and air for this weather. Each value runs 0 to 1. */
	void SetMood(float Rain, float Fog, float Storm, float Bolt);
	/** Practice targets, or an empty field for a siege. */
	void SetPractice(bool bOn);
	const FRFENav& Ways() const { return Nav; }
	FRFENav& Ways() { return Nav; }
	/** The floor of a standing outpost counts as shelter number 2. */
	UPROPERTY(Transient) TArray<TObjectPtr<class ARFEOutpost>> Outposts;
	UPROPERTY(Transient) TArray<TObjectPtr<ARFESite>> Sites;
	UPROPERTY(Transient) TArray<TObjectPtr<ARFEBurrow>> Holes;
public:
	const TArray<TObjectPtr<ARFEBurrow>>& GetHoles() const { return Holes; }

	static constexpr float SillZ = 182.f;
	static constexpr float LintelZ = 214.f;

	UPROPERTY(Transient) TArray<TObjectPtr<ARFESkirl>> Skirls;
	UPROPERTY(Transient) TArray<TObjectPtr<ARFESpitter>> Spitters;
	UPROPERTY(Transient) TArray<TObjectPtr<ARFESeam>> Seams;
	UPROPERTY(Transient) TObjectPtr<ARFESky> SkyActor;
	UPROPERTY(Transient) TObjectPtr<ARFEMusic> Music;

private:
	bool bWorking[2] = { true, true };
	FRFENav Nav;
	TArray<TWeakObjectPtr<UPointLightComponent>> Lamps[2];
	void Build();
	void BuildGround();
	void BuildBunker(const FVector& At, const TCHAR* Label);
	void BuildCauseway();
	void BuildTrench();
	void BuildCover();

	UStaticMeshComponent* Look(const TCHAR* Name, const FVector& At, const FRotator& Turn = FRotator::ZeroRotator, bool bSolid = false);
	void Block(const FVector& Min, const FVector& Max);
	void Slab(const FVector& From, const FVector& To, float Width, float Thick);
	void Tilted(const FVector& Center, const FVector& Size, const FRotator& Rotation);
	void Lamp(const FVector& At, float Intensity, float Radius, bool bShadow = false, const FLinearColor& Tint = RFEColor::Amber());
	void Sign(const FVector& At, float Yaw, const FString& Text, float Size, const FColor& Color);

	UPROPERTY(VisibleAnywhere) TObjectPtr<class UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class USkyLightComponent> SkyFill;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UExponentialHeightFogComponent> Haze;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UPostProcessComponent> Grade;
	UPROPERTY(Transient) TArray<TObjectPtr<UActorComponent>> Built;
};
