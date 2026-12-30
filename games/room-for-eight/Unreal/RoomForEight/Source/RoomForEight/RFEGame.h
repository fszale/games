#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "RFEGame.generated.h"

class ARFESingingCut;
class ARFESoldier;
class UFont;

/** Player preferences. Saved in GameUserSettings.ini on this machine. */
UCLASS(Config = GameUserSettings)
class URFEProfile : public UObject
{
	GENERATED_BODY()

public:
	static URFEProfile& Get() { return *GetMutableDefault<URFEProfile>(); }
	UPROPERTY(Config) float LookSensitivity = 1.f;
	UPROPERTY(Config) float AimSensitivity = 1.f;
	/** Horizontal, at 16:9. */
	UPROPERTY(Config) float FieldOfView = 90.f;
	/** Scales camera roll, bob and hit flinch. 0 turns them off. */
	UPROPERTY(Config) float CameraMotion = 1.f;
	UPROPERTY(Config) bool bPeekToggle = false;
	UPROPERTY(Config) bool bInvertLook = false;
};

UENUM()
enum class ERFERoute : uint8 { None, Causeway, Trench, Open };

UCLASS()
class ARFEGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARFEGameMode();
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	bool IsIncomingFireOn() const { return bIncomingFire; }
	void SetIncomingFire(bool bOn) { bIncomingFire = bOn; }
	FTransform SpawnPoint() const;
	void ResetLane();
	ARFESingingCut* GetMap() const { return Map; }

	/** Crossing clock. It starts when the soldier leaves one site and stops at the other. */
	bool IsCrossing() const { return bCrossing; }
	float GetCrossingTime() const { return CrossingTime; }
	float GetLastTime(ERFERoute Route) const { return Last[static_cast<int32>(Route)]; }
	ERFERoute GetLastRoute() const { return LastRoute; }

private:
	/** -1 at Reed, 1 at Bell, 0 between them. */
	int32 SiteAt(const FVector& Feet) const;
	UPROPERTY(Transient) TObjectPtr<ARFESingingCut> Map;
	bool bIncomingFire = true, bCrossing = false;
	int32 From = 0;
	float CrossingTime = 0.f, Highest = 0.f, Lowest = 0.f;
	float Last[4] = {};
	ERFERoute LastRoute = ERFERoute::None;
};

UCLASS()
class ARFEPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ARFEPlayerController();
	virtual void BeginPlay() override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
	void SetPaused(bool bNow);
	bool bShowHelp = true;
};

UCLASS()
class ARFEHUD : public AHUD
{
	GENERATED_BODY()

public:
	ARFEHUD();
	virtual void DrawHUD() override;

private:
	void Text(const FString& S, float X, float Y, int32 Size, const FLinearColor& Color, float AlignX = 0.f, bool bBold = false);
	void Ring(float X, float Y, float Radius, float Alpha, const FLinearColor& Color);
	void DrawCrosshair(const ARFESoldier& Soldier);
	void DrawPause();
	float S = 1.f;
	/** Canvas text needs a runtime font asset. A bare Slate font draws nothing. */
	UPROPERTY() TObjectPtr<UFont> TextFont;
};
