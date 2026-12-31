#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "RFESoldier.h"
#include "RFEGame.generated.h"

class ARFESingingCut;
class ARFESoldier;
class ARFESiege;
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
	UPROPERTY(Config) float MusicVolume = 0.7f;
	UPROPERTY(Config) float VoiceVolume = 1.f;
	/** Soldiers joke when it is quiet. Warnings and answers stay either way. */
	UPROPERTY(Config) bool bBanter = true;
	/** Which of the six voices the player has when it hurts. */
	UPROPERTY(Config) int32 MyVoice = 1;
	/** Went through the training once. */
	UPROPERTY(Config) bool bTrained = false;
	/** 0 easy, 1 medium, 2 hard. */
	UPROPERTY(Config) int32 Difficulty = 1;
	UPROPERTY(Config) bool bPeekToggle = false;
	UPROPERTY(Config) bool bInvertLook = false;
	/** Things the hints need not explain again. */
	UPROPERTY(Config) TArray<FString> Learned;
	/** An empty Rattler reloads itself. Off leaves every reload to the player. */
	UPROPERTY(Config) bool bAutoReload = true;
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
	ARFESiege* GetSiege() const { return Siege; }
	class ARFEVoices* GetVoices() const { return Voices; }
	/** Six minutes at the chosen difficulty, from the first second. */
	void StartSiege();
	/** The firing lane with its practice targets. */
	void StartPractice();
	void OnSiegeOver();
	void StartTraining();
	class ARFEDrills* GetDrills() const { return Drills; }

	/** Shield levels earned and not yet installed. */
	int32 Upgrades = 0;
	/** A line for the player to read. Every spoken or sounded warning has one. */
	void Say(const FString& Line, const FLinearColor& Color);
	struct FCaption { FString Line; FLinearColor Color; float Age = 0.f; };
	const TArray<FCaption>& GetCaptions() const { return Captions; }

	/** Crossing clock. It starts when the soldier leaves one site and stops at the other. */
	bool IsCrossing() const { return bCrossing; }
	float GetCrossingTime() const { return CrossingTime; }
	float GetLastTime(ERFERoute Route) const { return Last[static_cast<int32>(Route)]; }
	ERFERoute GetLastRoute() const { return LastRoute; }

private:
	/** -1 at Reed, 1 at Bell, 0 between them. */
	int32 SiteAt(const FVector& Feet) const;
	UPROPERTY(Transient) TObjectPtr<ARFESingingCut> Map;
	UPROPERTY(Transient) TObjectPtr<ARFESiege> Siege;
	UPROPERTY(Transient) TObjectPtr<class ARFEVoices> Voices;
	UPROPERTY(Transient) TObjectPtr<class ARFEDrills> Drills;
	TArray<FCaption> Captions;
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
	virtual void PlayerTick(float DeltaSeconds) override;
	/** True opens the pause menu, false closes whatever is open. */
	void SetPaused(bool bNow);
	bool bShowHelp = true;

	enum class EScreen : uint8 { None, Start, Pause, Controls, End };
	void Open(EScreen InScreen);
	EScreen GetScreen() const { return Screen; }
	/** Entries of the current menu, top to bottom. */
	TArray<FString> Items() const;
	int32 Item = 0;

	/** The Controls page: settings first, then one row per action, then restore. */
	enum ERow { Look, Aim, View, Peek, Motion, Invert, AutoReload, Music, Voices, Jokes, Mine, FirstBinding, Restore = FirstBinding + static_cast<int32>(ERFEAction::Count), Rows };
	enum class EAsk : uint8 { None, Key, Conflict, Restore };
	int32 Row = Look;
	EAsk Ask = EAsk::None;
	FKey Proposed;
	ERFEAction Displaced = ERFEAction::Count;

private:
	bool ListKey(const FKey& Key, bool bRepeat);
	void Pick(int32 Direction);
	EScreen Screen = EScreen::None, Back = EScreen::Pause;
	FVector2D LastMouse = FVector2D::ZeroVector;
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
	void DrawControls(const ARFEPlayerController& PC);
	void DrawMenu(const ARFEPlayerController& PC);
	void DrawSites(const ARFESoldier& Soldier, const ARFEGameMode& Game);
	void DrawSiege(const ARFESoldier& Soldier, const ARFEGameMode& Game);
	void DrawRadar(const ARFESoldier& Soldier, const ARFEGameMode& Game);
	void DrawWork(const ARFESoldier& Soldier, const ARFEGameMode& Game);
	void DrawOrders(const ARFESoldier& Soldier, const ARFEGameMode& Game);
	void DrawCaptions(const ARFEGameMode& Game);
	void DrawRadio(const ARFEGameMode& Game);
	void DrawDrill(const ARFEGameMode& Game);
	void DrawHarm(const ARFESoldier& Soldier);
	/** One line of advice at a time, until the player has done the thing once. */
	void DrawHints(const ARFESoldier& Soldier, const ARFEGameMode& Game);
	FString Advice;
	float HintAge = 0.f, HintRest = 4.f, LastHealth = 100.f, HealthFlash = 0.f, Worked = 0.f;
	/** Screen place of a world point. False behind the camera. */
	bool Spot(const FVector& At, FVector2D& Out) const;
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
