#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFEFx.h"
#include "RFEKit.h"
#include "RFELane.generated.h"

class ARFESoldier;
class ARFESkirl;
class ARFESpitter;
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
	virtual FString Prompt(const ARFESoldier& Soldier) const { return FString(); }
	virtual void Use(ARFESoldier& Soldier) {}

	FVector HalfSize = FVector(20, 45, 45);
};

/** Powered rack holding one kit type. Three seconds to swap, and a hit cancels it. */
UCLASS(NotPlaceable)
class ARFERack : public ARFEInteractable
{
	GENERATED_BODY()

public:
	void Setup(ERFEKit InKit);
	virtual float HoldTime() const override;
	virtual FString Prompt(const ARFESoldier& Soldier) const override;
	virtual void Use(ARFESoldier& Soldier) override;
	ERFEKit Kit = ERFEKit::Tine;
};

/** Drill switch for practice fire. */
UCLASS(NotPlaceable)
class ARFEDrillSwitch : public ARFEInteractable
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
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
	/** Used by the Spindle rig only. */
	virtual bool CanUse(const ARFESoldier& Soldier) const override { return false; }

	void Weld(float Amount);
	void Brace(float Seconds);
	void Break();
	bool HasPlate() const { return PlateLeft > 0.f; }
	float GetPlateLeft() const { return PlateLeft; }
	float GetIntegrity() const { return Integrity; }
	FVector WeldPoint() const;

	static constexpr float Start = 40.f;

private:
	void Refresh();
	static constexpr int32 Slats = 6;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Strips;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Plate;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Edge;
	float Integrity = Start, PlateLeft = 0.f, Heat = 0.f;
};

/**
 * The Singing Cut graybox. Place one in a level and it builds the terrain, both bunkers, both crossings
 * and the light. X is north, Y is east. It also spawns the practice targets when play starts.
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
	UPROPERTY(EditAnywhere, Category = "Layout") float SiteSpacing = 4500.f;
	/** How far south the covered trench runs. Sets its crossing time. */
	UPROPERTY(EditAnywhere, Category = "Layout") float TrenchSouth = 1770.f;
	UPROPERTY(EditAnywhere, Category = "Layout") float DeckHeight = 240.f;

	FVector Reed() const { return FVector(0, -SiteSpacing * 0.5f, 0); }
	FVector Bell() const { return FVector(0, SiteSpacing * 0.5f, 0); }

	static constexpr float SillZ = 182.f;
	static constexpr float LintelZ = 214.f;

	UPROPERTY(Transient) TArray<TObjectPtr<ARFESkirl>> Skirls;
	UPROPERTY(Transient) TArray<TObjectPtr<ARFESpitter>> Spitters;
	UPROPERTY(Transient) TArray<TObjectPtr<ARFESeam>> Seams;

private:
	void Build();
	void BuildGround();
	void BuildBunker(const FVector& At, const TCHAR* Label);
	void BuildCauseway();
	void BuildTrench();
	void BuildCover();
	void BuildRock();

	void Block(const FVector& Min, const FVector& Max, UMaterialInstanceDynamic* Mat, bool bSolid = true);
	void Slab(const FVector& From, const FVector& To, float Width, float Thick, UMaterialInstanceDynamic* Mat);
	void Tilted(const FVector& Center, const FVector& Size, const FRotator& Rotation, UMaterialInstanceDynamic* Mat, bool bSolid = true);
	void Lamp(const FVector& At, float Intensity, float Radius, bool bShadow = false, const FLinearColor& Tint = RFEColor::Amber());
	void Sign(const FVector& At, float Yaw, const FString& Text, float Size, const FColor& Color);

	UPROPERTY(VisibleAnywhere) TObjectPtr<class UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class USkyAtmosphereComponent> Sky;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class USkyLightComponent> SkyFill;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UExponentialHeightFogComponent> Haze;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UPostProcessComponent> Grade;
	UPROPERTY(Transient) TArray<TObjectPtr<UActorComponent>> Built;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Salt;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Rock;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Bone;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Teal;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Saffron;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Deck;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Glow;
};
