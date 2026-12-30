#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "RFESoldier.h"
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
	/** Only the bindings that differ from the defaults, as Action=Key. An empty key is unbound. */
	UPROPERTY(Config) TArray<FString> Bindings;

	FKey KeyFor(ERFEAction Action) const;
	FString KeyName(ERFEAction Action) const;
	/** Changes one row and nothing else. Conflicts are the menu's business. */
	void Bind(ERFEAction Action, const FKey& Key);
	/** The other action already on this key, or Count. */
	ERFEAction ActionUsing(const FKey& Key, ERFEAction Except) const;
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

	/** The pause list: settings first, then one row per action, then restore. */
	enum ERow { Look, Aim, View, Peek, Motion, Invert, FirstBinding, Restore = FirstBinding + static_cast<int32>(ERFEAction::Count), Rows };
	enum class EAsk : uint8 { None, Key, Conflict, Restore };
	int32 Row = Look;
	EAsk Ask = EAsk::None;
	FKey Proposed;
	ERFEAction Displaced = ERFEAction::Count;

private:
	bool MenuKey(const FKey& Key, bool bRepeat);
	void Nudge(int32 Direction);
	void Choose();
	void Apply();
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
	void DrawPause(const ARFEPlayerController& PC);
	void DrawHelp();
	void Infinity(float Right, float Y, float Size, const FLinearColor& Color);
	float S = 1.f;

public:
	/** Where each pause row was drawn, for the mouse. */
	TArray<FBox2D> RowBoxes;

private:
	/** Canvas text needs a runtime font asset. A bare Slate font draws nothing. */
	UPROPERTY() TObjectPtr<UFont> TextFont;
};
