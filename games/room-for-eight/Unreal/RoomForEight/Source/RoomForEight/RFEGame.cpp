#include "RFEGame.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEKit.h"
#include "RFELane.h"
#include "RFEOutwork.h"
#include "RFEMonsters.h"
#include "RFEWeather.h"
#include "RFEWorks.h"
#include "RFEVoices.h"
#include "RFEDrills.h"
#include "RFESelfTest.h"
#include "RFESiege.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFETrooper.h"
#include "RFETargets.h"
#include "RFETuning.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "UObject/ConstructorHelpers.h"

// Profile

namespace
{
	FString ActionId(ERFEAction Action) { return StaticEnum<ERFEAction>()->GetNameStringByValue(static_cast<int64>(Action)); }
}

FKey URFEProfile::KeyFor(ERFEAction Action) const
{
	const FString Id = ActionId(Action) + TEXT("=");
	for (const FString& Entry : Bindings)
	{
		if (Entry.StartsWith(Id)) { return FKey(*Entry.RightChop(Id.Len())); }
	}
	return ARFESoldier::DefaultKey(Action);
}

FString URFEProfile::KeyName(ERFEAction Action) const
{
	const FKey Key = KeyFor(Action);
	return Key.IsValid() ? Key.GetDisplayName().ToString() : TEXT("Unbound");
}

void URFEProfile::Bind(ERFEAction Action, const FKey& Key)
{
	const FString Id = ActionId(Action) + TEXT("=");
	Bindings.RemoveAll([&Id](const FString& Entry) { return Entry.StartsWith(Id); });
	if (Key != ARFESoldier::DefaultKey(Action)) { Bindings.Add(Id + (Key.IsValid() ? Key.ToString() : FString())); }
}

ERFEAction URFEProfile::ActionUsing(const FKey& Key, ERFEAction Except) const
{
	for (int32 i = 0; i < static_cast<int32>(ERFEAction::Count); ++i)
	{
		const ERFEAction Action = static_cast<ERFEAction>(i);
		if (Action != Except && KeyFor(Action) == Key) { return Action; }
	}
	return ERFEAction::Count;
}

// Game mode

ARFEGameMode::ARFEGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ARFESoldier::StaticClass();
	PlayerControllerClass = ARFEPlayerController::StaticClass();
	HUDClass = ARFEHUD::StaticClass();
}

AActor* ARFEGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	for (TActorIterator<ARFESingingCut> It(GetWorld()); It; ++It) { Map = *It; }
	return Super::ChoosePlayerStart_Implementation(Player);
}

void ARFEGameMode::StartPlay()
{
	for (TActorIterator<ARFESingingCut> It(GetWorld()); It; ++It) { Map = *It; }
	if (!Map) { Map = GetWorld()->SpawnActor<ARFESingingCut>(); }
	Super::StartPlay();
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (ARFESoldier* Soldier = Cast<ARFESoldier>(Pawn)) { Soldier->ResetAt(SpawnPoint()); }
	}
	Voices = GetWorld()->SpawnActor<ARFEVoices>();
	Drills = GetWorld()->SpawnActor<ARFEDrills>();
	Siege = GetWorld()->SpawnActor<ARFESiege>();
	Siege->Setup(Map);
	Siege->Stop();
	if (FParse::Param(FCommandLine::Get(), TEXT("RFETest")) || FParse::Param(FCommandLine::Get(), TEXT("RFEShots")))
	{
		GetWorld()->SpawnActor<ARFESelfTest>();
	}
	else if (ARFEPlayerController* PC = Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())) { PC->Open(ARFEPlayerController::EScreen::Start); }
}

void ARFEGameMode::StartSiege()
{
	Captions.Reset();
	Voices->Hush();
	Drills->End();
	bCrossing = false;
	Siege->Begin(static_cast<ERFEDifficulty>(FMath::Clamp(URFEProfile::Get().Difficulty, 0, 2)));
	if (ARFESoldier* Soldier = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Soldier->Kit->Equip(ERFEKit::Rattler);
		Soldier->ResetAt(FTransform(FRotator::ZeroRotator, Map->Reed() + FVector(60, -90, 95)));
	}
}

void ARFEGameMode::StartTraining()
{
	Captions.Reset();
	Voices->Hush();
	bCrossing = false;
	Drills->Begin();
	if (ARFESoldier* Soldier = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Soldier->Kit->Equip(ERFEKit::Rattler);
		Soldier->ResetAt(FTransform(FRotator::ZeroRotator, Map->Reed() + FVector(-60, 0, 95)));
	}
}

void ARFEGameMode::StartPractice()
{
	Captions.Reset();
	Voices->Hush();
	Drills->End();
	Siege->Stop();
	Map->SetPractice(true);
	ResetLane();
}

void ARFEGameMode::OnSiegeOver()
{
	if (ARFEPlayerController* PC = Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())) { PC->Open(ARFEPlayerController::EScreen::End); }
}

void ARFEGameMode::Say(const FString& Line, const FLinearColor& Color)
{
	UE_LOG(LogRFE, Verbose, TEXT("Caption: %s"), *Line);
	Captions.Add({ Line, Color, 0.f });
	if (Captions.Num() > 4) { Captions.RemoveAt(0); }
}

FTransform ARFEGameMode::SpawnPoint() const
{
	if (Siege && Siege->IsOn()) { return Siege->SpawnPoint(); }
	return FTransform(FRotator::ZeroRotator, (Map ? Map->Reed() : FVector::ZeroVector) + FVector(60, -90, 95));
}

void ARFEGameMode::ResetLane()
{
	if (Drills && Drills->IsOn()) { StartTraining(); return; }
	if (Siege && Siege->GetState() != ARFESiege::EState::Idle) { StartSiege(); return; }
	if (Map)
	{
		for (ARFESeam* Seam : Map->Seams) { Seam->Break(); }
		for (ARFESkirl* Skirl : Map->Skirls) { Skirl->Restart(); }
		for (ARFESpitter* Spitter : Map->Spitters) { Spitter->Restart(); }
	}
	bCrossing = false;
	for (float& T : Last) { T = 0.f; }
	LastRoute = ERFERoute::None;
	if (ARFESoldier* Soldier = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Soldier->Kit->Equip(ERFEKit::Rattler);
		Soldier->ResetAt(SpawnPoint());
	}
}

int32 ARFEGameMode::SiteAt(const FVector& Feet) const
{
	if (!Map) { return 0; }
	for (const int32 Side : { -1, 1 })
	{
		const FVector D = Feet - (Side < 0 ? Map->Reed() : Map->Bell());
		if (FMath::Abs(D.X) < 420.f && FMath::Abs(D.Y) < 420.f && FMath::Abs(D.Z) < 120.f) { return Side; }
	}
	return 0;
}

void ARFEGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 i = Captions.Num() - 1; i >= 0; --i) { if ((Captions[i].Age += DeltaSeconds) > 6.f) { Captions.RemoveAt(i); } }
	const ARFESoldier* Soldier = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Soldier || Soldier->IsDown()) { bCrossing = false; From = 0; return; }
	const FVector Feet = Soldier->Feet();
	const int32 Site = SiteAt(Feet);
	if (Site == 0)
	{
		if (From != 0 && !bCrossing) { bCrossing = true; CrossingTime = 0.f; Highest = Lowest = Feet.Z; }
		if (bCrossing)
		{
			CrossingTime += DeltaSeconds;
			Highest = FMath::Max(Highest, static_cast<float>(Feet.Z));
			Lowest = FMath::Min(Lowest, static_cast<float>(Feet.Z));
		}
		return;
	}
	if (bCrossing && Site != From)
	{
		LastRoute = Highest > 150.f ? ERFERoute::Causeway : Lowest < -150.f ? ERFERoute::Trench : ERFERoute::Open;
		Last[static_cast<int32>(LastRoute)] = CrossingTime;
		UE_LOG(LogRFE, Display, TEXT("Crossing: route %d in %.2f s"), static_cast<int32>(LastRoute), CrossingTime);
	}
	bCrossing = false;
	From = Site;
}

// Controller

ARFEPlayerController::ARFEPlayerController() { bShouldPerformFullTickWhenPaused = true; }

void ARFEPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
}

void ARFEPlayerController::SetPaused(bool bNow) { Open(bNow ? EScreen::Pause : EScreen::None); }

void ARFEPlayerController::Open(EScreen InScreen)
{
	const bool bNow = InScreen != EScreen::None;
	if (InScreen == EScreen::Controls) { Back = Screen == EScreen::None || Screen == EScreen::Controls ? EScreen::Pause : Screen; }
	else { Item = 0; }
	Screen = InScreen;
	Ask = EAsk::None;
	if (ARFEHUD* Hud = Cast<ARFEHUD>(MyHUD)) { Hud->RowBoxes.Reset(); }
	UGameplayStatics::SetGamePaused(this, bNow);
	bShowMouseCursor = bNow;
	if (bNow)
	{
		FlushPressedKeys();
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		URFEProfile::Get().SaveConfig();
	}
}

TArray<FString> ARFEPlayerController::Items() const
{
	static const TCHAR* const Level[] = { TEXT("Easy"), TEXT("Medium"), TEXT("Hard") };
	const FString Hardness = FString::Printf(TEXT("Difficulty   %s"), Level[FMath::Clamp(URFEProfile::Get().Difficulty, 0, 2)]);
	switch (Screen)
	{
	case EScreen::Start: return { TEXT("Defend the crossing"), Hardness, URFEProfile::Get().bTrained ? TEXT("Training") : TEXT("Training   New here? About three minutes"), TEXT("Practice lane"), TEXT("Controls and settings"), TEXT("Quit") };
	case EScreen::Pause: return { TEXT("Resume"), TEXT("Controls and settings"), TEXT("Start again"), TEXT("Start screen"), TEXT("Quit") };
	case EScreen::End: return { TEXT("Defend it again"), Hardness, TEXT("Start screen"), TEXT("Quit") };
	default: return {};
	}
}

/** Enter, a click, or a nudge left and right on the one entry that has values. */
void ARFEPlayerController::Pick(int32 Direction)
{
	ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	URFEProfile& P = URFEProfile::Get();
	auto Quit = [&]() { P.SaveConfig(); UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); };
	const bool bHardness = Item == 1 && (Screen == EScreen::Start || Screen == EScreen::End);
	if (bHardness) { P.Difficulty = (FMath::Clamp(P.Difficulty, 0, 2) + 3 + (Direction ? Direction : 1)) % 3; P.SaveConfig(); return; }
	if (Direction || !Game) { return; }
	if (Screen == EScreen::Start)
	{
		if (Item == 0) { Open(EScreen::None); Game->StartSiege(); }
		else if (Item == 2) { Open(EScreen::None); Game->StartTraining(); }
		else if (Item == 3) { Open(EScreen::None); Game->StartPractice(); }
		else if (Item == 4) { Open(EScreen::Controls); }
		else { Quit(); }
	}
	else if (Screen == EScreen::Pause)
	{
		if (Item == 0) { Open(EScreen::None); }
		else if (Item == 1) { Open(EScreen::Controls); }
		else if (Item == 2) { Open(EScreen::None); Game->ResetLane(); }
		else if (Item == 3) { Game->StartPractice(); Open(EScreen::Start); }
		else { Quit(); }
	}
	else if (Screen == EScreen::End)
	{
		if (Item == 0) { Open(EScreen::None); Game->StartSiege(); }
		else if (Item == 2) { Game->StartPractice(); Open(EScreen::Start); }
		else { Quit(); }
	}
}

bool ARFEPlayerController::ListKey(const FKey& Key, bool bRepeat)
{
	const int32 Count = Items().Num();
	if (Count == 0) { return true; }
	if (Key == EKeys::Up || Key == EKeys::W) { Item = (Item + Count - 1) % Count; }
	else if (Key == EKeys::Down || Key == EKeys::S) { Item = (Item + 1) % Count; }
	else if (Key == EKeys::Left) { Pick(-1); }
	else if (Key == EKeys::Right) { Pick(1); }
	else if (bRepeat) { return true; }
	else if (Key == EKeys::Enter) { Pick(0); }
	else if (Key == EKeys::Escape) { if (Screen == EScreen::Pause) { Open(EScreen::None); } }
	else if (Key == EKeys::LeftMouseButton)
	{
		float X = 0.f, Y = 0.f;
		const ARFEHUD* Hud = Cast<ARFEHUD>(MyHUD);
		if (Hud && GetMousePosition(X, Y)) { for (int32 i = 0; i < Hud->RowBoxes.Num(); ++i) { if (Hud->RowBoxes[i].IsInside(FVector2D(X, Y))) { Item = i; Pick(0); break; } } }
	}
	return true;
}

void ARFEPlayerController::PlayerTick(float DeltaSeconds)
{
	Super::PlayerTick(DeltaSeconds);
	if (Screen == EScreen::None || Ask != EAsk::None) { return; }
	// The entry under a moving mouse is the chosen one.
	float X = 0.f, Y = 0.f;
	const ARFEHUD* Hud = Cast<ARFEHUD>(MyHUD);
	if (!Hud || !GetMousePosition(X, Y) || FVector2D(X, Y).Equals(LastMouse, 0.5f)) { return; }
	LastMouse = FVector2D(X, Y);
	for (int32 i = 0; i < Hud->RowBoxes.Num(); ++i) { if (Hud->RowBoxes[i].IsInside(LastMouse)) { (Screen == EScreen::Controls ? Row : Item) = i; } }
}

void ARFEPlayerController::Apply()
{
	Ask = EAsk::None;
	URFEProfile::Get().SaveConfig();
	if (ARFESoldier* Soldier = Cast<ARFESoldier>(GetPawn())) { Soldier->ApplyBindings(); }
}

void ARFEPlayerController::Nudge(int32 D)
{
	URFEProfile& P = URFEProfile::Get();
	switch (Row)
	{
	case Look: P.LookSensitivity = FMath::Clamp(P.LookSensitivity + D * 0.05f, 0.05f, 5.f); break;
	case Aim: P.AimSensitivity = FMath::Clamp(P.AimSensitivity + D * 0.05f, 0.05f, 5.f); break;
	case View: P.FieldOfView = FMath::Clamp(P.FieldOfView + D, 70.f, 115.f); break;
	case Peek: P.bPeekToggle = !P.bPeekToggle; break;
	case Motion: P.CameraMotion = FMath::Clamp(P.CameraMotion + D * 0.5f, 0.f, 1.f); break;
	case Music: P.MusicVolume = FMath::Clamp(FMath::RoundToFloat(P.MusicVolume * 20.f + D) / 20.f, 0.f, 1.f); break;
	case Voices: P.VoiceVolume = FMath::Clamp(FMath::RoundToFloat(P.VoiceVolume * 20.f + D) / 20.f, 0.f, 1.f); break;
	case Jokes: P.bBanter = !P.bBanter; break;
	case Mine: P.MyVoice = 1 + (P.MyVoice + 5 + D) % 6; ARFEVoices::Pain(this, FVector::ZeroVector, 0, true); break;
	case Invert: P.bInvertLook = !P.bInvertLook; break;
	case AutoReload: P.bAutoReload = !P.bAutoReload; break;
	default: break;
	}
}

void ARFEPlayerController::Choose()
{
	if (Row == Restore) { Ask = EAsk::Restore; }
	else if (Row >= FirstBinding) { Ask = EAsk::Key; }
	else { Nudge(1); }
}

/** One press on the Controls page. Repeats only move and nudge. */
bool ARFEPlayerController::MenuKey(const FKey& Key, bool bRepeat)
{
	URFEProfile& P = URFEProfile::Get();
	const ERFEAction Action = static_cast<ERFEAction>(FMath::Clamp(Row - FirstBinding, 0, static_cast<int32>(ERFEAction::Count) - 1));
	if (Ask == EAsk::Key)
	{
		if (bRepeat) { return true; }
		if (Key == EKeys::Escape) { Ask = EAsk::None; return true; }
		// Escape and F1 belong to the menus, so there is always a way back here.
		if (Key == EKeys::F1 || Key.IsAxis1D() || Key.IsAxis2D()) { return true; }
		Proposed = Key;
		Displaced = P.ActionUsing(Key, Action);
		if (Displaced != ERFEAction::Count) { Ask = EAsk::Conflict; return true; }
		P.Bind(Action, Key);
		Apply();
		return true;
	}
	if (Ask == EAsk::Conflict)
	{
		if (Key == EKeys::S || Key == EKeys::R)
		{
			const FKey Old = P.KeyFor(Action);
			P.Bind(Displaced, Key == EKeys::S ? Old : FKey());
			P.Bind(Action, Proposed);
			Apply();
		}
		else if (Key == EKeys::Escape) { Ask = EAsk::None; }
		return true;
	}
	if (Ask == EAsk::Restore)
	{
		if (Key == EKeys::Enter)
		{
			P.Bindings.Reset();
			P.LookSensitivity = P.AimSensitivity = 1.f;
			Apply();
		}
		else if (Key == EKeys::Escape) { Ask = EAsk::None; }
		return true;
	}

	if (Key == EKeys::Up) { Row = (Row + Rows - 1) % Rows; }
	else if (Key == EKeys::Down) { Row = (Row + 1) % Rows; }
	else if (Key == EKeys::Left) { Nudge(-1); }
	else if (Key == EKeys::Right) { Nudge(1); }
	else if (bRepeat) { return true; }
	else if (Key == EKeys::Escape) { URFEProfile::Get().SaveConfig(); Open(Back); }
	else if (Key == EKeys::Enter) { Choose(); }
	else if (Key == EKeys::LeftMouseButton)
	{
		float X = 0.f, Y = 0.f;
		const ARFEHUD* Hud = Cast<ARFEHUD>(MyHUD);
		if (Hud && GetMousePosition(X, Y))
		{
			for (int32 i = 0; i < Hud->RowBoxes.Num(); ++i)
			{
				if (Hud->RowBoxes[i].IsInside(FVector2D(X, Y))) { Row = i; Choose(); break; }
			}
		}
	}
	return true;
}

bool ARFEPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	const bool bDown = Params.Event == IE_Pressed || Params.Event == IE_DoubleClick;
	if (IsPaused())
	{
		// Releases still reach the soldier, so nothing sticks after resuming.
		if (Params.Event == IE_Released) { return Super::InputKey(Params); }
		return bDown || Params.Event == IE_Repeat ? (Screen == EScreen::Controls ? MenuKey(Params.Key, !bDown) : ListKey(Params.Key, !bDown)) : true;
	}
	if (bDown && Params.Key == EKeys::Escape) { SetPaused(true); return true; }
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	if (bDown && Params.Key == EKeys::Enter && Game && Game->GetDrills()->IsOn())
	{
		if (Game->GetDrills()->IsDone()) { GetWorld()->GetAuthGameMode<ARFEGameMode>()->StartSiege(); }
		else { Game->GetDrills()->Skip(); }
		return true;
	}
	if (Game && Game->GetSiege() && Game->GetSiege()->IsRadioOn())
	{
		const bool bUp = Params.Key == EKeys::MouseScrollUp || Params.Key == EKeys::Up, bLower = Params.Key == EKeys::MouseScrollDown || Params.Key == EKeys::Down;
		if (bUp || bLower) { if (bDown) { Game->GetSiege()->RadioStep(bUp ? -1 : 1); } return true; }
	}
	if (bDown && Params.Key == EKeys::F1) { bShowHelp = !bShowHelp; return true; }
	return Super::InputKey(Params);
}

// HUD

namespace
{
	const FLinearColor Ink(0.92f, 0.90f, 0.84f, 0.95f);
	const FLinearColor Faint(0.92f, 0.90f, 0.84f, 0.5f);
	const FLinearColor Shade(0.01f, 0.015f, 0.02f, 0.55f);
}

ARFEHUD::ARFEHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	TextFont = Roboto.Object;
}

void ARFEHUD::Text(const FString& Str, float X, float Y, int32 Size, const FLinearColor& Color, float AlignX, bool bBold)
{
	const FSlateFontInfo Font(TextFont, FMath::Max(7, FMath::RoundToInt32(Size * S * 0.75f)), bBold ? TEXT("Bold") : TEXT("Regular"));
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Str), TextFont, Color);
	Item.SlateFontInfo = Font;
	Item.EnableShadow(FLinearColor(0, 0, 0, 0.7f), FVector2D(1, 1));
	Item.bCentreX = AlignX == 0.5f;
	if (AlignX == 1.f && FSlateApplication::IsInitialized())
	{
		Item.Position.X = X - FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Str, Font).X;
	}
	Canvas->DrawItem(Item);
}

void ARFEHUD::Ring(float X, float Y, float Radius, float Alpha, const FLinearColor& Color)
{
	constexpr int32 Steps = 48;
	for (int32 i = 0; i < Steps; ++i)
	{
		const float A0 = i * 2.f * PI / Steps - PI * 0.5f, A1 = (i + 1) * 2.f * PI / Steps - PI * 0.5f;
		const bool bFull = (i + 0.5f) / Steps < Alpha;
		DrawLine(X + FMath::Cos(A0) * Radius, Y + FMath::Sin(A0) * Radius, X + FMath::Cos(A1) * Radius, Y + FMath::Sin(A1) * Radius,
			bFull ? Color : FLinearColor(1, 1, 1, 0.18f), (bFull ? 4.f : 2.f) * S);
	}
}

void ARFEHUD::DrawCrosshair(const ARFESoldier& Soldier)
{
	const float X = Canvas->ClipX * 0.5f, Y = Canvas->ClipY * 0.5f;
	const URFEKit& Kit = *Soldier.Kit;
	if (Kit.GetKillMark() > 0.f)
	{
		// Something went down: a wide coral cross that opens as it fades.
		const float K = Kit.GetKillMark(), In = (12.f + 10.f * (1.f - K)) * S, Out = In + 15.f * S;
		for (const FVector2D& D : { FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1) }) { DrawLine(X + D.X * In, Y + D.Y * In, X + D.X * Out, Y + D.Y * Out, RFEColor::Coral().CopyWithNewOpacity(K), 4.f * S); }
	}
	if (Kit.GetHitMark() > 0.f)
	{
		const FLinearColor C = (Kit.WasPlate() ? RFEColor::Violet() : Kit.WasHinge() ? RFEColor::Saffron() : Ink).CopyWithNewOpacity(Kit.GetHitMark());
		const float In = 7.f * S, Out = (Kit.WasHinge() ? 17.f : 13.f) * S;
		for (const FVector2D& D : { FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1) })
		{
			DrawLine(X + D.X * In, Y + D.Y * In, X + D.X * Out, Y + D.Y * Out, C, 2.2f * S);
		}
	}
	if (Kit.GetKind() == ERFEKit::Rattler)
	{
		const float Alpha = (1.f - Kit.GetAimAlpha()) * (Soldier.IsSprinting() ? 0.25f : 0.9f);
		if (Alpha < 0.05f) { return; }
		const float HalfFov = FMath::DegreesToRadians(PlayerOwner->PlayerCameraManager->GetFOVAngle() * 0.5f);
		const float Gap = FMath::Max(4.f * S, FMath::Tan(FMath::DegreesToRadians(Kit.GetSpread() * 0.5f)) / FMath::Tan(HalfFov) * Canvas->ClipX * 0.5f);
		const float L = 8.f * S;
		const FLinearColor C = Ink.CopyWithNewOpacity(Alpha);
		DrawLine(X - Gap - L, Y, X - Gap, Y, C, 1.8f * S);
		DrawLine(X + Gap, Y, X + Gap + L, Y, C, 1.8f * S);
		DrawLine(X, Y + Gap, X, Y + Gap + L, C, 1.8f * S);
		return;
	}
	DrawRect(Ink, X - 1.5f * S, Y - 1.5f * S, 3.f * S, 3.f * S);
	if (Kit.GetKind() == ERFEKit::Scorcher)
	{
		const FLinearColor C = Kit.IsOverheated() ? RFEColor::Coral() : FMath::Lerp(Ink, RFEColor::Saffron(), Kit.GetHeat() / 100.f);
		Ring(X, Y, 34.f * S, Kit.GetHeat() / 100.f, C);
	}
	else if (const ARFETrooper* Patient = Kit.GetPatient())
	{
		Ring(X, Y, 40.f * S, Patient->GetHealth() / 100.f, RFEColor::Mint());
		Text(FString::Printf(TEXT("Hold %s to patch up %s"), *URFEProfile::Get().KeyName(ERFEAction::Fire), *Patient->Called()), X, Y + 48.f * S, 18, RFEColor::Mint(), 0.5f);
	}
	else if (const ARFEInteractable* Work = Kit.GetWork())
	{
		Ring(X, Y, 40.f * S, Work->WeldAlpha(), RFEColor::Bone());
		if (Kit.GetBraceAlpha() > 0.f) { Ring(X, Y, 50.f * S, Kit.GetBraceAlpha(), RFEColor::Saffron()); }
		Text(FString::Printf(TEXT("%d%%"), FMath::FloorToInt32(Work->WeldAlpha() * 100.f)), X, Y + 48.f * S, 18, Ink, 0.5f);
	}
}

void ARFEHUD::DrawHUD()
{
	Super::DrawHUD();
	const ARFESoldier* Soldier = Cast<ARFESoldier>(GetOwningPawn());
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	if (!Canvas || !Soldier || !Game) { return; }
	S = Canvas->ClipY / 1080.f;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const URFEKit& Kit = *Soldier->Kit;

	DrawHarm(*Soldier);
	if (Soldier->IsDown())
	{
		DrawRect(FLinearColor(0, 0, 0, FMath::Clamp(Soldier->GetDownTime() / 2.f, 0.f, 0.85f)), 0, 0, W, H);
		Text(TEXT("DOWN"), W * 0.5f, H * 0.44f, 44, Ink, 0.5f, true);
		Text(Game->GetSiege() && Game->GetSiege()->IsOn() ? TEXT("Getting back up") : TEXT("Returning to Reed"), W * 0.5f, H * 0.5f, 20, Faint, 0.5f);
		if (Game->GetSiege() && Game->GetSiege()->IsOn()) { DrawSites(*Soldier, *Game); }
		if (const ARFEPlayerController* Menu = Cast<ARFEPlayerController>(PlayerOwner); Menu && Menu->IsPaused()) { Menu->GetScreen() == ARFEPlayerController::EScreen::Controls ? DrawControls(*Menu) : DrawMenu(*Menu); }
		return;
	}

	DrawCrosshair(*Soldier);

	// Health, low left. In a bunker a mint line runs under the bar until healing starts, then the cross beats in mint.
	const float X = 56.f * S, Y = H - 70.f * S;
	const float Heal = Soldier->GetHealAlpha();
	const FLinearColor Cross = Heal >= 1.f ? FMath::Lerp(Ink, RFEColor::Mint(), 0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 6.f)) : Ink;
	DrawRect(Cross, X, Y + 6.f * S, 16.f * S, 4.f * S);
	DrawRect(Cross, X + 6.f * S, Y, 4.f * S, 16.f * S);
	if (Heal > 0.f) { DrawRect(RFEColor::Mint(), X + 28.f * S, Y + 15.f * S, 260.f * S * Heal, 2.f * S); }
	const float Now = Soldier->GetHealth();
	if (Now < LastHealth - 0.5f) { HealthFlash = 1.f; }
	LastHealth = Now;
	HealthFlash = FMath::Max(0.f, HealthFlash - GetWorld()->GetDeltaSeconds() * 2.f);
	const bool bFaint = Now < ARFESoldier::LowHealth;
	const float Pulse = bFaint ? 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 10.f) : 0.f, Grow = FMath::Max(HealthFlash, bFaint ? 0.6f + 0.4f * Pulse : 0.f);
	const FLinearColor Life = FMath::Lerp(bFaint ? RFEColor::Coral() : Ink, bFaint ? Ink : RFEColor::Coral(), bFaint ? Pulse * 0.6f : HealthFlash);
	DrawRect(Shade, X + 28.f * S, Y + (4.f - 5.f * Grow) * S, 260.f * S, (8.f + 8.f * Grow) * S);
	DrawRect(Life, X + 28.f * S, Y + (4.f - 5.f * Grow) * S, 260.f * S * Now / 100.f, (8.f + 8.f * Grow) * S);
	Text(FString::Printf(TEXT("%d"), FMath::CeilToInt32(Now)), X + 300.f * S, Y - 7.f * S, 22, Life, 0.f, true);

	// Kit, low right.
	const float KX = W - 56.f * S;
	Text(FString(URFEKit::Name(Kit.GetKind())).ToUpper(), KX, H - 122.f * S, 17, Ink, 1.f);
	const float KY = H - 94.f * S;
	auto Bar = [&](float Alpha, const FLinearColor& Color)
	{
		DrawRect(Shade, KX - 190.f * S, H - 46.f * S, 190.f * S, 5.f * S);
		DrawRect(Color, KX - 190.f * S, H - 46.f * S, 190.f * S * FMath::Clamp(Alpha, 0.f, 1.f), 5.f * S);
	};
	if (Kit.GetKind() == ERFEKit::Rattler)
	{
		// The magazine stays honest during a reload. The bar shows how long is left.
		const bool bLow = Kit.GetMagazine() <= URFETuning::Get().RattlerMagazine / 4;
		const FLinearColor C = Kit.IsSpent() ? RFEColor::Coral() : bLow ? RFEColor::Saffron() : Ink;
		if (Kit.IsSupplied())
		{
			Infinity(KX, KY + 21.f * S, 34.f * S, Ink);
			Text(FString::Printf(TEXT("%d /"), Kit.GetMagazine()), KX - 52.f * S, KY, 34, C, 1.f, true);
		}
		else { Text(FString::Printf(TEXT("%d / %d"), Kit.GetMagazine(), Kit.GetReserve()), KX, KY, 34, C, 1.f, true); }
		if (Kit.IsReloading()) { Bar(Kit.GetReloadAlpha(), RFEColor::Saffron()); }
	}
	else if (Kit.GetKind() == ERFEKit::Scorcher)
	{
		if (Kit.IsSupplied())
		{
			Infinity(KX, KY + 21.f * S, 34.f * S, Ink);
			Text(TEXT("FUEL"), KX - 52.f * S, KY, 34, Ink, 1.f, true);
		}
		else { Text(FString::Printf(TEXT("FUEL %d%%"), FMath::CeilToInt32(Kit.GetFuel() * 100.f)), KX, KY, 34, Kit.GetFuel() < 0.25f ? RFEColor::Saffron() : Ink, 1.f, true); }
		Bar(Kit.GetHeat() / 100.f, Kit.IsOverheated() ? RFEColor::Coral() : RFEColor::Amber());
		Text(Kit.IsOverheated() ? TEXT("OVERHEATED") : TEXT("HEAT"), KX - 200.f * S, H - 55.f * S, 14, Kit.IsOverheated() ? RFEColor::Coral() : Faint, 1.f);
	}
	else
	{
		const ARFEInteractable* Work = Kit.GetWork();
		const ARFETrooper* Patient = Kit.GetPatient();
		Text(Patient ? FString::Printf(TEXT("%s %d"), *Patient->Called().ToUpper(), FMath::CeilToInt32(Patient->GetHealth())) : Work ? Work->WeldLabel() : FString(TEXT("FIND DAMAGE")), KX, KY, 30, Ink, 1.f, true);
	}
	// Grenades left, one mark each, under the kit's name.
	for (int32 i = 0; i < URFEKit::GrenadesFor(Kit.GetKind()); ++i)
	{
		const bool bHave = i < Kit.GetGrenades();
		DrawRect(bHave ? RFEColor::Saffron() : FLinearColor(1, 1, 1, 0.16f), KX - (10.f + i * 16.f) * S, H - 142.f * S, 10.f * S, 13.f * S);
		if (bHave) { DrawRect(Ink, KX - (7.f + i * 16.f) * S, H - 146.f * S, 4.f * S, 4.f * S); }
	}
	if (Kit.GetKind() == ERFEKit::Rattler && Kit.GetMagazine() <= 0 && !Kit.IsReloading() && !Kit.IsSpent())
	{
		Text(FString::Printf(TEXT("EMPTY   %s to reload"), *URFEProfile::Get().KeyName(ERFEAction::Reload)), W * 0.5f, H * 0.68f, 24, RFEColor::Coral(), 0.5f, true);
	}
	if (Kit.IsSpent()) { Text(Kit.GetKind() == ERFEKit::Rattler ? TEXT("OUT OF ROUNDS   Return to a bunker") : TEXT("OUT OF FUEL   Return to a bunker"), W * 0.5f, H * 0.68f, 22, RFEColor::Coral(), 0.5f, true); }
	else if (Kit.GetResupplyNote() > 0.f) { Text(TEXT("Resupplied"), W * 0.5f, H * 0.68f, 20, Ink.CopyWithNewOpacity(FMath::Min(1.f, Kit.GetResupplyNote())), 0.5f); }

	// Crossing clock, top centre.
	const bool bSiege = Game->GetSiege() && Game->GetSiege()->IsOn();
	if (bSiege) { DrawSites(*Soldier, *Game); DrawSiege(*Soldier, *Game); DrawWork(*Soldier, *Game); DrawOrders(*Soldier, *Game); DrawRadar(*Soldier, *Game); DrawRadio(*Game); if (Game->GetDrills()->IsOn()) { DrawDrill(*Game); } else { DrawHints(*Soldier, *Game); } }
	DrawCaptions(*Game);
	if (Game->IsCrossing() && !bSiege) { Text(FString::Printf(TEXT("%.1f"), Game->GetCrossingTime()), W * 0.5f, 36.f * S, 30, Ink, 0.5f, true); }
	FString Laps;
	if (Game->GetLastTime(ERFERoute::Causeway) > 0.f) { Laps += FString::Printf(TEXT("Causeway %.1f s   "), Game->GetLastTime(ERFERoute::Causeway)); }
	if (Game->GetLastTime(ERFERoute::Trench) > 0.f) { Laps += FString::Printf(TEXT("Trench %.1f s   "), Game->GetLastTime(ERFERoute::Trench)); }
	if (Game->GetLastTime(ERFERoute::Open) > 0.f) { Laps += FString::Printf(TEXT("Open ground %.1f s"), Game->GetLastTime(ERFERoute::Open)); }
	if (!Laps.IsEmpty() && !bSiege) { Text(Laps.TrimEnd(), W * 0.5f, 76.f * S, 17, Faint, 0.5f); }

	// Interaction prompt.
	if (const ARFEInteractable* Focus = Soldier->GetFocus())
	{
		Text(Focus->Prompt(*Soldier), W * 0.5f, H * 0.62f, 21, Ink, 0.5f);
		if (Soldier->GetInteractAlpha() > 0.f) { Ring(W * 0.5f, H * 0.5f, 46.f * S, Soldier->GetInteractAlpha(), RFEColor::Saffron()); }
		if (Soldier->IsExchanging())
		{
			// Two mint brackets around the timer. They thicken when a shot is turned away.
			const float Glow = 0.75f + 0.25f * Soldier->GetShrug(), R = 64.f * S, Tall = 40.f * S;
			for (const float Side : { -1.f, 1.f })
			{
				const float BX = W * 0.5f + Side * R;
				DrawLine(BX, H * 0.5f - Tall, BX, H * 0.5f + Tall, RFEColor::Mint().CopyWithNewOpacity(Glow), (3.f + 5.f * Soldier->GetShrug()) * S);
				for (const float End : { -1.f, 1.f }) { DrawLine(BX, H * 0.5f + End * Tall, BX - Side * 14.f * S, H * 0.5f + End * (Tall + 12.f * S), RFEColor::Mint().CopyWithNewOpacity(Glow), 3.f * S); }
			}
			const float Left = Focus->HoldTime() * (1.f - Soldier->GetInteractAlpha());
			Text(FString::Printf(TEXT("%.1f"), Left), W * 0.5f, H * 0.5f - 16.f * S, 22, Ink, 0.5f, true);
			Text(TEXT("PROTECTED"), W * 0.5f, H * 0.5f - 98.f * S, 18, RFEColor::Mint(), 0.5f, true);
		}
	}

	const ARFEPlayerController* PC = Cast<ARFEPlayerController>(PlayerOwner);
	if (PC && PC->IsPaused()) { if (PC->GetScreen() == ARFEPlayerController::EScreen::Controls) { DrawControls(*PC); } else { DrawMenu(*PC); } return; }
	if (PC && PC->bShowHelp) { DrawHelp(); }
}

/** Drawn as two loops, because the sign is missing from some fonts. */
void ARFEHUD::Infinity(float Right, float Y, float Size, const FLinearColor& Color)
{
	const float R = Size * 0.27f, Mid = Right - Size * 0.62f;
	FVector2D Last(Mid, Y);
	for (int32 i = 1; i <= 32; ++i)
	{
		const float A = i * 2.f * PI / 32.f;
		const FVector2D Now(Mid + FMath::Sin(A) * R * 2.1f, Y + FMath::Sin(A * 2.f) * R * 0.85f);
		DrawLine(Last.X, Last.Y, Now.X, Now.Y, Color, 3.6f * S);
		Last = Now;
	}
}

void ARFEHUD::DrawHelp()
{
	const URFEProfile& P = URFEProfile::Get();
	auto K = [&P](ERFEAction Action) { return P.KeyName(Action); };
	const TPair<FString, FString> Lines[] = {
		{ FString::Printf(TEXT("%s %s %s %s"), *K(ERFEAction::Forward), *K(ERFEAction::Left), *K(ERFEAction::Back), *K(ERFEAction::Right)), TEXT("Move") },
		{ K(ERFEAction::Sprint), TEXT("Sprint") },
		{ K(ERFEAction::Crouch), TEXT("Crouch, or slide from a sprint") },
		{ K(ERFEAction::Jump), TEXT("Jump") },
		{ K(ERFEAction::Vault), TEXT("Vault a low wall") },
		{ K(ERFEAction::Peek), P.bPeekToggle ? TEXT("Peek up into the slit") : TEXT("Hold to peek up into the slit") },
		{ K(ERFEAction::Fire), TEXT("Fire, flame or weld") },
		{ K(ERFEAction::Alternate), TEXT("Aim, vent or brace a plate") },
		{ K(ERFEAction::Reload), TEXT("Reload or cool") },
		{ K(ERFEAction::Grenade), TEXT("Throw a grenade") },
		{ K(ERFEAction::Interact), TEXT("Use, or hold at a rack to swap kit") },
		{ K(ERFEAction::Order), TEXT("Pick the soldier you point at") },
		{ FString::Printf(TEXT("%s %s %s %s"), *K(ERFEAction::OrderReed), *K(ERFEAction::OrderBell), *K(ERFEAction::OrderFollow), *K(ERFEAction::OrderHold)), TEXT("Send to Reed, to Bell, follow, hold here") },
		{ K(ERFEAction::Radio), TEXT("Radio: pick anyone by name, or everyone at once") },
		{ K(ERFEAction::OrderOutpost), TEXT("Send to the outpost, once you have built one") },
		{ TEXT("Esc   F1"), TEXT("Pause and controls, hide this list") } };
	const float BX = 40.f * S, BY = 40.f * S;
	DrawRect(Shade, BX, BY, 520.f * S, (UE_ARRAY_COUNT(Lines) * 27.f + 24.f) * S);
	for (int32 i = 0; i < UE_ARRAY_COUNT(Lines); ++i)
	{
		const float Y = BY + (12.f + i * 27.f) * S;
		Text(Lines[i].Key, BX + 16.f * S, Y, 17, RFEColor::Saffron());
		Text(Lines[i].Value, BX + 210.f * S, Y, 17, Ink);
	}
}

void ARFEHUD::DrawControls(const ARFEPlayerController& PC)
{
	using EAsk = ARFEPlayerController::EAsk;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const URFEProfile& P = URFEProfile::Get();
	DrawRect(FLinearColor(0.01f, 0.015f, 0.02f, 0.86f), 0, 0, W, H);
	Text(TEXT("CONTROLS AND SETTINGS"), W * 0.5f, 50.f * S, 42, Ink, 0.5f, true);
	RowBoxes.SetNum(ARFEPlayerController::Rows);
	auto DrawRow = [&](int32 Index, float X, float Y, const FString& Name, const FString& Value)
	{
		const float Wide = 600.f * S, High = 32.f * S;
		RowBoxes[Index] = FBox2D(FVector2D(X, Y), FVector2D(X + Wide, Y + High));
		const bool bOn = PC.Row == Index;
		if (bOn) { DrawRect(FLinearColor(1.f, 0.7f, 0.2f, 0.13f), X, Y, Wide, High); DrawRect(RFEColor::Saffron(), X, Y, 4.f * S, High); }
		Text(Name, X + 20.f * S, Y + 5.f * S, 18, bOn ? Ink : Faint);
		Text(Value, X + Wide - 20.f * S, Y + 5.f * S, 18, bOn ? RFEColor::Saffron() : Ink, 1.f, true);
	};
	const float L = W * 0.5f - 640.f * S, R = W * 0.5f + 40.f * S, Top = 160.f * S, Line = 34.f * S;
	Text(TEXT("SETTINGS"), L + 20.f * S, Top - 44.f * S, 22, Ink, 0.f, true);
	Text(TEXT("KEYS"), R + 20.f * S, Top - 44.f * S, 22, Ink, 0.f, true);
	const TPair<const TCHAR*, FString> Settings[] = {
		{ TEXT("Look sensitivity"), FString::Printf(TEXT("%.2f"), P.LookSensitivity) },
		{ TEXT("Aimed sensitivity"), FString::Printf(TEXT("%.2f"), P.AimSensitivity) },
		{ TEXT("Field of view"), FString::Printf(TEXT("%.0f"), P.FieldOfView) },
		{ TEXT("Peek"), P.bPeekToggle ? TEXT("Toggle") : TEXT("Hold") },
		{ TEXT("Camera motion"), FString::Printf(TEXT("%.0f%%"), P.CameraMotion * 100.f) },
		{ TEXT("Invert look"), P.bInvertLook ? TEXT("On") : TEXT("Off") },
		{ TEXT("Reload when empty"), P.bAutoReload ? TEXT("Automatic") : TEXT("Manual") },
		{ TEXT("Music volume"), P.MusicVolume > 0.f ? FString::Printf(TEXT("%.0f%%"), P.MusicVolume * 100.f) : FString(TEXT("Off")) },
		{ TEXT("Voice volume"), P.VoiceVolume > 0.f ? FString::Printf(TEXT("%.0f%%"), P.VoiceVolume * 100.f) : FString(TEXT("Off")) },
		{ TEXT("Squad jokes"), P.bBanter ? TEXT("On") : TEXT("Off") },
		{ TEXT("Your voice"), FString::Printf(TEXT("%d of 6"), P.MyVoice) } };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Settings); ++i) { DrawRow(i, L, Top + i * Line, Settings[i].Key, Settings[i].Value); }
	for (int32 i = 0; i < static_cast<int32>(ERFEAction::Count); ++i)
	{
		const int32 Index = ARFEPlayerController::FirstBinding + i;
		const bool bAsking = PC.Row == Index && PC.Ask == EAsk::Key;
		DrawRow(Index, R, Top + i * Line, ARFESoldier::ActionName(static_cast<ERFEAction>(i)), bAsking ? TEXT("Press a key") : P.KeyName(static_cast<ERFEAction>(i)));
	}
	DrawRow(ARFEPlayerController::Restore, L, Top + (UE_ARRAY_COUNT(Settings) + 1) * Line, TEXT("Restore default controls"), PC.Ask == EAsk::Restore ? TEXT("Enter to confirm") : TEXT(""));

	FString Footer = TEXT("Up and Down   Choose        Left and Right   Change        Enter or click   Rebind");
	const ERFEAction Action = static_cast<ERFEAction>(FMath::Clamp(PC.Row - ARFEPlayerController::FirstBinding, 0, static_cast<int32>(ERFEAction::Count) - 1));
	if (PC.Ask == EAsk::Key) { Footer = FString::Printf(TEXT("%s is on %s. Press its new key, or Esc to keep it."), ARFESoldier::ActionName(Action), *P.KeyName(Action)); }
	else if (PC.Ask == EAsk::Conflict)
	{
		Footer = FString::Printf(TEXT("%s already uses %s.   S   Swap the two keys      R   Move it here and unbind %s      Esc   Cancel"),
			ARFESoldier::ActionName(PC.Displaced), *PC.Proposed.GetDisplayName().ToString(), ARFESoldier::ActionName(PC.Displaced));
	}
	else if (PC.Ask == EAsk::Restore) { Footer = TEXT("This puts every key and both sensitivities back.   Enter   Restore      Esc   Keep mine"); }
	Text(Footer, W * 0.5f, H - 150.f * S, 21, PC.Ask == EAsk::None ? Faint : RFEColor::Saffron(), 0.5f);
	Text(TEXT("Esc   Back"), W * 0.5f, H - 90.f * S, 21, Faint, 0.5f);
}

void ARFEHUD::DrawMenu(const ARFEPlayerController& PC)
{
	using EScreen = ARFEPlayerController::EScreen;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const ARFESiege* Siege = GetWorld()->GetAuthGameMode<ARFEGameMode>()->GetSiege();
	const EScreen Now = PC.GetScreen();
	DrawRect(FLinearColor(0.01f, 0.015f, 0.02f, Now == EScreen::Start ? 0.62f : 0.8f), 0, 0, W, H);
	const bool bWon = Siege && Siege->GetState() == ARFESiege::EState::Won;
	const FString Title = Now == EScreen::Start ? TEXT("ROOM FOR EIGHT") : Now == EScreen::Pause ? TEXT("PAUSED") : bWon ? TEXT("THE CROSSING HOLDS") : TEXT("THE CROSSING IS LOST");
	const float L = W * 0.5f - 300.f * S;
	Text(Title, W * 0.5f, H * 0.17f, Now == EScreen::Start ? 68 : 52, Now == EScreen::End ? (bWon ? RFEColor::Mint() : RFEColor::Coral()) : Ink, 0.5f, true);
	float Y = H * 0.17f + 100.f * S;
	if (Now == EScreen::Start)
	{
		Text(TEXT("Two bunkers in the mud and about twelve minutes. Hold at least one until the last thing falls."), W * 0.5f, Y, 21, Faint, 0.5f);
	}
	else if (Now == EScreen::End && Siege)
	{
		const int32 Seconds = FMath::FloorToInt32(Siege->GetClock());
		Text(FString::Printf(TEXT("%s, %d:%02d.   %d enemies broken, %d of them by you.   %d soldiers lost."), ARFESiege::DifficultyName(Siege->GetDifficulty()), Seconds / 60, Seconds % 60, Siege->Kills, Siege->MyKills, Siege->Lost), W * 0.5f, Y, 21, Ink, 0.5f);
	}
	Y = H * 0.40f;
	const TArray<FString> List = PC.Items();
	RowBoxes.SetNum(List.Num());
	for (int32 i = 0; i < List.Num(); ++i)
	{
		const float High = 54.f * S, Top = Y + i * 60.f * S;
		RowBoxes[i] = FBox2D(FVector2D(L, Top), FVector2D(L + 600.f * S, Top + High));
		const bool bOn = PC.Item == i;
		DrawRect(bOn ? FLinearColor(1.f, 0.7f, 0.2f, 0.16f) : Shade, L, Top, 600.f * S, High);
		if (bOn) { DrawRect(RFEColor::Saffron(), L, Top, 5.f * S, High); }
		Text(List[i], W * 0.5f, Top + 11.f * S, 25, bOn ? Ink : Faint, 0.5f, bOn);
	}
	Text(TEXT("Up and Down   Choose        Enter or click   Select        Left and Right   Change the difficulty"), W * 0.5f, H - 90.f * S, 19, Faint, 0.5f);
}

// The siege

bool ARFEHUD::Spot(const FVector& At, FVector2D& Out) const
{
	const FVector P = Canvas->Project(At);
	Out = FVector2D(P.X, P.Y);
	return P.Z > 0.f;
}

/** Both bunkers, always at the top. Shield in mint segments over structure in bone, with words for the state. */
void ARFEHUD::DrawSites(const ARFESoldier& Soldier, const ARFEGameMode& Game)
{
	const float W = Canvas->ClipX, Wide = 300.f * S;
	for (const int32 Side : { -1, 1 })
	{
		const ARFESite* Site = Game.GetMap()->Site(Side);
		const float X = W * 0.5f + (Side < 0 ? -Wide - 90.f * S : 90.f * S), Y = 26.f * S;
		const bool bHit = Site->IsStanding() && Site->SinceHit() < 3.f;
		const bool bLow = Site->StructureAlpha() <= 0.5f;
		const float Beat = 0.55f + 0.45f * FMath::Sin(GetWorld()->GetTimeSeconds() * 9.f);
		DrawRect(Shade, X - 10.f * S, Y - 6.f * S, Wide + 20.f * S, 72.f * S);
		if (bHit) { DrawRect(RFEColor::Coral().CopyWithNewOpacity(0.25f + 0.6f * Beat), X - 10.f * S, Y - 6.f * S, Wide + 20.f * S, 3.f * S); }
		Text(FString(Site->GetName2()).ToUpper(), X, Y, 20, Ink, 0.f, true);
		const FString State = !Site->IsStanding() ? (Site->IsContested() ? TEXT("DOWN   CONTESTED") : Site->BuildAlpha() > 0.f ? FString::Printf(TEXT("DOWN   REBUILD %d%%"), FMath::FloorToInt32(Site->BuildAlpha() * 100.f)) : FString(TEXT("DOWN   REBUILD IT"))) : FString(bHit ? TEXT("UNDER ATTACK") : Site->Need() == 2 ? TEXT("REPAIR IT NOW") : Site->Need() == 1 ? TEXT("NEEDS REPAIR") : TEXT("HOLDING"));
		Text(State, X + Wide, Y + 2.f * S, 17, !Site->IsStanding() || bHit || Site->Need() == 2 ? RFEColor::Coral() : Site->Need() == 1 ? RFEColor::Saffron() : RFEColor::Mint(), 1.f, bHit || Site->Need() > 0);
		if (Site->IsStanding())
		{
			const float SY = Y + 30.f * S;
			if (Site->GetLevel() == 0) { Text(TEXT("no shield installed"), X, SY - 7.f * S, 15, Faint); }
			else
			{
				// Ten points a segment.
				const int32 Segments = FMath::RoundToInt32(Site->ShieldMax() / 10.f);
				const float Room = Wide - 26.f * S, One = Room / Segments;
				for (int32 i = 0; i < Segments; ++i)
				{
					const float Fill = FMath::Clamp(Site->GetShield() / 10.f - i, 0.f, 1.f);
					DrawRect(FLinearColor(1, 1, 1, 0.12f), X + i * One, SY, One - 2.f * S, 9.f * S);
					if (Fill > 0.f) { DrawRect(RFEColor::Mint(), X + i * One, SY, (One - 2.f * S) * Fill, 9.f * S); }
				}
				Text(Site->GetLevel() == 1 ? TEXT("I") : TEXT("II"), X + Wide, SY - 7.f * S, 17, RFEColor::Mint(), 1.f, true);
			}
			DrawRect(FLinearColor(1, 1, 1, 0.12f), X, Y + 45.f * S, Wide, 11.f * S);
			DrawRect(bLow ? RFEColor::Coral() : RFEColor::Bone(), X, Y + 45.f * S, Wide * Site->GetStructure() / URFETuning::Get().BunkerStructure, 11.f * S);
			// What the scars have taken for good.
			if (Site->GetScars() > 0)
			{
				const float Gone = Wide * (1.f - Site->StructureMax() / URFETuning::Get().BunkerStructure);
				DrawRect(FLinearColor(0.22f, 0.05f, 0.04f, 0.9f), X + Wide - Gone, Y + 45.f * S, Gone, 11.f * S);
			}
			Text(FString::Printf(TEXT("%d"), FMath::CeilToInt32(Site->GetStructure())), X + Wide - 4.f * S, Y + 41.f * S, 15, Site->GetStructure() > 0.92f * URFETuning::Get().BunkerStructure ? FLinearColor(0.02f, 0.02f, 0.03f) : Ink, 1.f, true);
			DrawRect(Shade, X + Wide * 0.25f, Y + 45.f * S, 1.5f * S, 11.f * S);
			DrawRect(Shade, X + Wide * 0.5f, Y + 45.f * S, 1.5f * S, 11.f * S);
			if (bHit)
			{
				// Which way to look for it.
				const FVector To = (Site->LastHitAt() - Soldier.GetActorLocation()).GetSafeNormal2D();
				const float A = FMath::Atan2(FVector::DotProduct(To, Soldier.GetActorRightVector()), FVector::DotProduct(To, Soldier.GetActorForwardVector()));
				const FVector2D C(Side < 0 ? X - 34.f * S : X + Wide + 34.f * S, Y + 26.f * S), D(FMath::Sin(A), -FMath::Cos(A)), N(-D.Y, D.X);
				const FVector2D Tip = C + D * 16.f * S;
				for (const float E : { -1.f, 1.f }) { const FVector2D Q = C - D * 8.f * S + N * E * 11.f * S; DrawLine(Tip.X, Tip.Y, Q.X, Q.Y, RFEColor::Coral(), 4.f * S); }
			}
		}
		else
		{
			DrawRect(FLinearColor(1, 1, 1, 0.12f), X, Y + 45.f * S, Wide, 11.f * S);
			DrawRect(Site->IsContested() ? RFEColor::Coral() : RFEColor::Mint(), X, Y + 45.f * S, Wide * (Site->BuildAlpha() > 0.f ? Site->BuildAlpha() : Site->ClearAlpha() * 0.02f), 11.f * S);
		}
	}
}

void ARFEHUD::DrawHarm(const ARFESoldier& Soldier)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY, Now = GetWorld()->GetTimeSeconds();
	const float Hurt = Soldier.GetHurt(), Danger = Soldier.GetDanger();
	// Drops on the visor run down a little and dry.
	for (const ARFESoldier::FBlot& B : Soldier.GetBlots())
	{
		if (B.Age < 0.f) { continue; }
		const float R = B.Size * H * FMath::Min(1.f, 0.5f + B.Age * 8.f), Fade = 0.75f * (1.f - FMath::Square(B.Age / 3.5f)), X = B.At.X * W, Y = B.At.Y * H + B.Age * B.Age * H * 0.006f;
		for (int32 i = -5; i <= 5; ++i)
		{
			const float K = i / 5.5f, Half = R * FMath::Sqrt(1.f - K * K) * (0.8f + 0.2f * FMath::Sin(i * 2.1f + B.Seed * 9.f));
			DrawRect(B.Color.CopyWithNewOpacity(Fade), X - Half, Y + K * R, Half * 2.f, R / 5.4f);
		}
		DrawRect(B.Color.CopyWithNewOpacity(Fade * 0.8f), X - R * 0.12f, Y + R * 0.6f, R * 0.24f, R * (0.6f + B.Age * 1.1f));
	}
	// Red closes in on a hit, and stays and beats when health is low.
	const float Edge = FMath::Max(Hurt, Danger * (0.55f + 0.45f * FMath::Square(FMath::Sin(Now * 4.2f))));
	if (Edge > 0.f)
	{
		const FLinearColor C(0.75f, 0.02f, 0.015f, Edge * 0.075f);
		for (int32 i = 1; i <= 12; ++i)
		{
			const float E = H * (0.011f + 0.007f * Danger) * i;
			DrawRect(C, 0, 0, W, E);
			DrawRect(C, 0, H - E, W, E);
			DrawRect(C, 0, E, E, H - E * 2);
			DrawRect(C, W - E, E, E, H - E * 2);
		}
	}
	if (Hurt > 0.6f) { DrawRect(FLinearColor(0.8f, 0.03f, 0.02f, (Hurt - 0.6f) * 0.5f), 0, 0, W, H); }
	if (Hurt > 0.f)
	{
		// A thick arc that points at whoever did it, with an arrow head.
		const FVector To = (Soldier.GetHurtFrom() - Soldier.GetActorLocation()).GetSafeNormal2D();
		const float Angle = FMath::Atan2(FVector::DotProduct(To, Soldier.GetActorRightVector()), FVector::DotProduct(To, Soldier.GetActorForwardVector()));
		const FLinearColor C = RFEColor::Coral().CopyWithNewOpacity(FMath::Min(1.f, Hurt * 1.6f));
		for (int32 i = -9; i <= 9; ++i)
		{
			const float A = Angle + i * 0.036f, R = 200.f * S, D = (12.f + 20.f * (1.f - FMath::Abs(i) / 9.f)) * S;
			DrawLine(W * 0.5f + FMath::Sin(A) * R, H * 0.5f - FMath::Cos(A) * R, W * 0.5f + FMath::Sin(A) * (R + D), H * 0.5f - FMath::Cos(A) * (R + D), C, 8.f * S);
		}
	}
	if (Danger > 0.f)
	{
		const FLinearColor C = FMath::Lerp(RFEColor::Coral(), Ink, 0.5f + 0.5f * FMath::Sin(Now * 9.f));
		Text(TEXT("LOW HEALTH"), W * 0.5f, H * 0.685f, 32, C, 0.5f, true);
		Text(Soldier.IsSupplied() ? TEXT("Stay in cover. You are healing") : TEXT("Get inside a bunker to heal"), W * 0.5f, H * 0.685f + 40.f * S, 19, Ink, 0.5f);
	}
}

void ARFEHUD::DrawHints(const ARFESoldier& Soldier, const ARFEGameMode& Game)
{
	URFEProfile& P = URFEProfile::Get();
	const ARFESiege& Siege = *Game.GetSiege();
	const URFEKit& Kit = *Soldier.Kit;
	const float Dt = GetWorld()->GetDeltaSeconds();
	const bool bPatcher = Kit.GetKind() == ERFEKit::Patcher;
	const ARFESite *Hurt = nullptr;
	for (const int32 Side : { -1, 1 }) { const ARFESite* X = Game.GetMap()->Site(Side); if (X->Need() > 0 && (!Hurt || X->Need() > Hurt->Need())) { Hurt = X; } }
	const ARFETrooper* Weak = nullptr;
	for (const ARFETrooper* M : Siege.GetSquad()) { if (M->IsAlive() && M->GetHealth() < 60.f && FVector::Dist(M->Chest(), Soldier.GetActorLocation()) < 2600.f) { Weak = M; break; } }
	Worked = Kit.IsWelding() ? Worked + Dt : 0.f;
	auto K = [&P](ERFEAction A) { return P.KeyName(A); };
	struct FHint { const TCHAR* Id; bool bWhen, bDone; FString Say; };
	const FHint All[] = {
		{ TEXT("Peek"), Soldier.IsSupplied() && Siege.GetClock() > 2.f, Soldier.GetPeekAlpha() > 0.95f, FString::Printf(TEXT("Stand at a firing slit and %s %s to lean up and look out"), P.bPeekToggle ? TEXT("press") : TEXT("hold"), *K(ERFEAction::Peek)) },
		{ TEXT("Take"), Hurt && !bPatcher, bPatcher, FString::Printf(TEXT("%s needs repair. The Patcher does it. The rack inside and the locker outside hold the same tool"), Hurt ? *FString(Hurt->GetName2()) : TEXT("")) },
		{ TEXT("Weld"), Hurt && bPatcher, Worked > 1.f, FString::Printf(TEXT("Point the Patcher at a glowing crack and hold %s. It is twice as fast from outside"), *K(ERFEAction::Fire)) },
		{ TEXT("Mend"), Weak != nullptr && Siege.GetClock() > 20.f, Kit.IsMending(), bPatcher ? FString::Printf(TEXT("%s is hurt. Walk up close and hold %s to heal them"), Weak ? *Weak->Called() : TEXT(""), *K(ERFEAction::Fire)) : FString::Printf(TEXT("%s is hurt. The Patcher heals people too, up close"), Weak ? *Weak->Called() : TEXT("")) },
		{ TEXT("Earn"), Siege.GetClock() > 45.f && !Siege.IsCannonCalled() && Siege.GetCredit() < 1.f, Siege.GetCredit() > 4.f, TEXT("Repairing and patching with the Patcher earns a siege cannon. Watch the small bar over your health") },
		{ TEXT("Gun"), Siege.GetCannon()->GetStage() == ARFECannon::EStage::Ready && Siege.GetCannon()->GetHealth() < 60.f, Kit.IsWelding() && Kit.GetWork() == Siege.GetCannon(), TEXT("Every shot wears the cannon and enemies claw at it. Point a Patcher at it and hold the trigger") },
		{ TEXT("Build"), Siege.IsOutpostTime() && !Siege.GetOutpost() && Siege.GetBreak() > 0.f, Siege.GetOutpost() != nullptr, bPatcher ? TEXT("Mint marks show where an outpost can stand. Hold the Patcher on one for 15 seconds") : TEXT("With a Patcher you can build two outposts. Each draws fire off the bunkers, holds four and has a machine gun") },
		{ TEXT("Mount"), Siege.GetOutpost() != nullptr && Siege.CountUp() > 0, Soldier.GetMount() != nullptr, FString::Printf(TEXT("The outpost has a machine gun at its front wall. %s takes it. Short bursts recover fastest"), *K(ERFEAction::Interact)) },
		{ TEXT("Turret"), Siege.GetPart() >= ERFEPart::Swarm && Siege.TurretCount() == 0 && Siege.GetBreak() > 0.f, Siege.TurretCount() > 0, TEXT("A Patcher can build missile turrets beside the bunkers. They hit only flyers, and each one brings more of them") },
		{ TEXT("Flare"), Siege.GetWeather()->GetGloom() > 0.5f, Siege.GetWeather()->FlareCount() > 0, FString::Printf(TEXT("Too dark to see. Open the radio with %s and ask for a flare. It is the last line"), *K(ERFEAction::Radio)) },
		{ TEXT("Throw"), Kit.GetGrenades() > 0 && Siege.CountUp() >= 5 && Siege.GetClock() > 25.f, Kit.GetGrenades() < URFEKit::GrenadesFor(Kit.GetKind()), FString::Printf(TEXT("%s throws a grenade. Best into a crowd, and it never hurts your own"), *K(ERFEAction::Grenade)) },
		{ TEXT("Point"), Siege.GetClock() > 60.f && Siege.Alive() > 2, Siege.GetSelected() != nullptr, FString::Printf(TEXT("Point at a soldier and press %s, then %s or %s to send them to a bunker"), *K(ERFEAction::Order), *K(ERFEAction::OrderReed), *K(ERFEAction::OrderBell)) },
	};
	const FHint* Pick = nullptr;
	for (const FHint& One : All)
	{
		if (P.Learned.Contains(One.Id)) { continue; }
		// A test run must not teach the player's own settings anything.
		static const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("RFETest")) || FParse::Param(FCommandLine::Get(), TEXT("RFEShots"));
		if (One.bDone) { P.Learned.Add(One.Id); if (!bTest) { P.SaveConfig(); } if (Advice == One.Id) { HintRest = 3.f; Advice.Empty(); } continue; }
		if (Advice == One.Id) { Pick = &One; }
	}
	HintRest -= Dt;
	if (!Advice.IsEmpty() && (!Pick || !Pick->bWhen || HintAge > 11.f)) { HintRest = HintAge > 11.f ? 22.f : 2.f; Advice.Empty(); Pick = nullptr; }
	if (Advice.IsEmpty() && HintRest <= 0.f)
	{
		for (const FHint& One : All) { if (One.bWhen && !P.Learned.Contains(One.Id)) { Advice = One.Id; HintAge = 0.f; Pick = &One; break; } }
	}
	if (!Pick || Soldier.GetFocus()) { return; }
	HintAge += Dt;
	const float A = FMath::Clamp(HintAge * 3.f, 0.f, 1.f), W = Canvas->ClipX, Y = Canvas->ClipY * 0.855f;
	const float Half = (Pick->Say.Len() * 5.1f + 26.f) * S;
	DrawRect(Shade.CopyWithNewOpacity(Shade.A * A), W * 0.5f - Half, Y - 9.f * S, Half * 2.f, 42.f * S);
	DrawRect(RFEColor::Saffron().CopyWithNewOpacity(A), W * 0.5f - Half, Y - 9.f * S, 4.f * S, 42.f * S);
	Text(Pick->Say, W * 0.5f, Y, 20, Ink.CopyWithNewOpacity(A), 0.5f);
}

void ARFEHUD::DrawSiege(const ARFESoldier& Soldier, const ARFEGameMode& Game)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const ARFESiege& Siege = *Game.GetSiege();
	const bool bDrill = Game.GetDrills()->IsOn();
	const URFETuning& Tune0 = URFETuning::Get();
	const int32 Left = FMath::FloorToInt32(Siege.GetClock());
	const ERFEPart Part = Siege.GetPart();
	Text(bDrill ? FString(TEXT("TRAINING")) : FString::Printf(TEXT("%d:%02d"), Left / 60, Left % 60), W * 0.5f, 22.f * S, bDrill ? 22 : 32, Ink, 0.5f, true);
	if (!bDrill) Text((ARFESiege::IsSurprise(Part) || Part == ERFEPart::Boss ? FString(ARFESiege::PartName(Part)) : FString::Printf(TEXT("%d OF %d   %s"), Siege.WaveNumber(), Siege.WaveTotal(), ARFESiege::PartName(Part))), W * 0.5f, 60.f * S, 16, Ink, 0.5f);
	float Y = 108.f * S;
	// The one thing to keep alive or to kill right now, with its health.
	auto Task = [&](const FString& Words, float Alpha, const FLinearColor& Color, float Wide)
	{
		Text(Words, W * 0.5f, Y - 14.f * S, 18, Ink, 0.5f, true);
		DrawRect(Shade, W * 0.5f - Wide * 0.5f * S, Y + 12.f * S, Wide * S, 9.f * S);
		DrawRect(Color, W * 0.5f - Wide * 0.5f * S, Y + 12.f * S, Wide * S * FMath::Clamp(Alpha, 0.f, 1.f), 9.f * S);
		Y += 44.f * S;
	};
	if (const ARFEGlut* Boss = Siege.GetBoss(); Boss && Boss->IsUp()) { Task(TEXT("THE GLUT"), Boss->GetHealth() / Boss->FullNow, RFEColor::Coral(), 620.f); }
	if (const ARFEDropship* Ship = Siege.GetDropship(); Ship->GetStage() == ARFEDropship::EStage::Down)
	{
		Task(FString::Printf(TEXT("DROPSHIP  %d     away in %d"), FMath::CeilToInt32(Ship->GetHealth()), FMath::CeilToInt32(Tune0.DropshipTime * (1.f - Ship->GetAlpha()))), Ship->WeldAlpha(), Ship->SinceHit() < 3.f ? RFEColor::Coral() : RFEColor::Mint(), 320.f);
	}
	if (const ARFEMast* Mast = Siege.GetMast(); Mast->IsOn()) { Task(FString::Printf(TEXT("SIGNAL MAST  %d     hold for %d"), FMath::CeilToInt32(Mast->GetHealth()), FMath::CeilToInt32(Mast->GetLeft())), Mast->WeldAlpha(), Mast->WeldAlpha() < 0.45f ? RFEColor::Coral() : RFEColor::Mint(), 320.f); }
	if (const ARFEFoe* Nest = Siege.GetNest(); Nest && Nest->IsUp()) { Task(TEXT("SECOND NEST"), Nest->GetHealth() / Tune0.NestHealth, RFEColor::Coral(), 320.f); }
	if (const float Rest = Siege.GetBreak(); Rest > 0.f)
	{
		const int32 Secs = FMath::CeilToInt32(Rest);
		const bool bSoon = Secs <= 5;
		Text(FString::Printf(TEXT("NEXT WAVE IN %d"), Secs), W * 0.5f, Y, bSoon ? 34 : 26, bSoon ? RFEColor::Coral() : RFEColor::Mint(), 0.5f, true);
		Text(Siege.IsQuiet() ? TEXT("All clear. Repair, restock, patch people up") : *FString::Printf(TEXT("%d still out there"), Siege.CountUp()), W * 0.5f, Y + (bSoon ? 42.f : 34.f) * S, 18, Ink, 0.5f);
		Y += 74.f * S;
	}
	if (Siege.GetFallen() > 0.f)
	{
		Text(FString::Printf(TEXT("BOTH BUNKERS ARE DOWN   %d"), FMath::CeilToInt32(URFETuning::Get().LoseTime - Siege.GetFallen())), W * 0.5f, Y, 28, RFEColor::Coral(), 0.5f, true);
		Text(TEXT("Raise one with a Patcher from the outdoor locker"), W * 0.5f, Y + 36.f * S, 18, Ink, 0.5f);
		Y += 72.f * S;
	}
	if (Game.Upgrades > 0)
	{
		Text(Game.Upgrades > 1 ? FString::Printf(TEXT("%d UPGRADES READY"), Game.Upgrades) : FString(TEXT("UPGRADE READY")), W * 0.5f, Y, 22, RFEColor::Mint(), 0.5f, true);
		Text(FString::Printf(TEXT("Shields: a Patcher at the yellow box outside a bunker. Squad training: radio, %s"), *URFEProfile::Get().KeyName(ERFEAction::Radio)), W * 0.5f, Y + 28.f * S, 17, Ink, 0.5f);
		Y += 60.f * S;
	}
	if (Siege.IsRoadTask())
	{
		Text(TEXT("Hold the high road for an upgrade"), W * 0.5f, Y, 17, Ink, 0.5f);
		DrawRect(Shade, W * 0.5f - 110.f * S, Y + 26.f * S, 220.f * S, 6.f * S);
		DrawRect(RFEColor::Saffron(), W * 0.5f - 110.f * S, Y + 26.f * S, 220.f * S * FMath::Clamp(Siege.GetRoadHeld() / URFETuning::Get().HoldRoadTime, 0.f, 1.f), 6.f * S);
	}
	// The cannon. A small bar while it is being earned, its health once it stands.
	const URFETuning& Tune = URFETuning::Get();
	const ARFECannon& Gun = *Siege.GetCannon();
	float Low = H - 146.f * S;
	auto Bar = [&](const FString& Words, float Alpha, const FLinearColor& Color, float Glow)
	{
		DrawRect(Shade.CopyWithNewOpacity(0.35f), 48.f * S, Low - 26.f * S, 330.f * S, 40.f * S);
		Text(Words, 56.f * S, Low - 22.f * S, 16, FMath::Lerp(Ink, RFEColor::Saffron(), Glow));
		DrawRect(Shade, 56.f * S, Low, 200.f * S, 7.f * S);
		DrawRect(FMath::Lerp(Color, FLinearColor::White, Glow * 0.5f), 56.f * S, Low, 200.f * S * FMath::Clamp(Alpha, 0.f, 1.f), 7.f * S);
		Low -= 44.f * S;
	};
	const float Fresh = FMath::Clamp(1.f - Siege.SinceCredit(), 0.f, 1.f);
	if (Gun.GetStage() == ARFECannon::EStage::Ready)
	{
		const bool bUp = Gun.GetHealth() > 0.f;
		Bar(bUp ? FString::Printf(TEXT("CANNON  %d%s"), FMath::CeilToInt32(Gun.GetHealth()), Gun.SinceHit() < 3.f ? TEXT("   under attack") : Gun.GetHealth() < 40.f ? TEXT("   needs repair") : TEXT("")) : FString(TEXT("CANNON  OUT   repair it")), bUp ? Gun.GetHealth() / Gun.MaxHealth() : 0.f, !bUp || Gun.GetHealth() < 40.f ? RFEColor::Coral() : RFEColor::Mint(), Gun.SinceHit() < 3.f ? 1.f : 0.f);
	}
	else if (Siege.IsCannonCalled()) { Bar(TEXT("CANNON  on its way"), 1.f, RFEColor::Saffron(), 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 5.f)); }
	else { Bar(Siege.GetCredit() >= Tune.CannonNeed ? TEXT("CANNON  earned, comes with wave 3") : TEXT("CANNON  repair and patch to earn it"), Siege.GetCredit() / Tune.CannonNeed, RFEColor::Saffron(), Fresh); }
	for (const ARFEOutpost* Post : Siege.GetPlots()) { if (!Post->IsStanding()) { continue; } Bar(FString::Printf(TEXT("OUTPOST  %d%s     %d OF %d"), FMath::CeilToInt32(Post->GetHealth()), Post->SinceHit() < 3.f ? TEXT("   under attack") : TEXT(""), Siege.OutpostCount(Post), Tune.OutpostRoom), Post->WeldAlpha(), Post->WeldAlpha() < 0.4f ? RFEColor::Coral() : RFEColor::Mint(), Post->SinceHit() < 3.f ? 1.f : 0.f); }
	if (const ARFEMountedGun* Mount = Soldier.GetMount())
	{
		// The belt, large and in the middle, since nothing else matters at the gun.
		const float A = Mount->GetBelt(), X = W * 0.5f - 170.f * S, BY = H * 0.80f;
		const FLinearColor C = Mount->IsDry() ? RFEColor::Coral() : A < 0.3f ? RFEColor::Amber() : RFEColor::Mint();
		DrawRect(Shade, X, BY, 340.f * S, 14.f * S);
		DrawRect(C, X, BY, 340.f * S * A, 14.f * S);
		if (Mount->IsDry()) { DrawRect(Ink, X + 340.f * S * Tune.MountUnlock, BY - 4.f * S, 2.f * S, 22.f * S); }
		Text(Mount->IsDry() ? FString(TEXT("RELOADING")) : FString::Printf(TEXT("BELT %d"), FMath::FloorToInt32(Mount->GetRounds())), X, BY - 27.f * S, 18, C, 0.f, true);
		Text(FString::Printf(TEXT("%s   let go"), *URFEProfile::Get().KeyName(ERFEAction::Interact)), X + 340.f * S, BY - 25.f * S, 16, Ink, 1.f);
	}
	// Squad count over the health bar.
	Text(FString::Printf(TEXT("SQUAD %d     next from the barracks in %d s"), Siege.Alive() + 1, FMath::Max(0, FMath::CeilToInt32(Siege.GetNextRecruit()))), 56.f * S, H - 114.f * S, 18, Ink);
}

/** 40 m around the player, turned so ahead is up. */
void ARFEHUD::DrawRadar(const ARFESoldier& Soldier, const ARFEGameMode& Game)
{
	constexpr float Range = 4000.f;
	const float R = 112.f * S, CX = Canvas->ClipX - 40.f * S - R, CY = 40.f * S + R;
	const ARFESiege& Siege = *Game.GetSiege();
	const FVector Me = Soldier.GetActorLocation();
	const FRotator Turn(0, -Soldier.GetControlRotation().Yaw, 0);
	auto Place = [&](const FVector& At) { const FVector D = Turn.RotateVector((At - Me) * FVector(1, 1, 0)); return FVector2D(D.Y, -D.X) / Range * R; };
	auto Fill = [&](const FVector2D& C, float Radius, const FLinearColor& Color, int32 Sides, float Spin = 0.f)
	{
		FCanvasNGonItem Item(C, FVector2D(Radius, Radius), Sides, Color);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	};
	Fill(FVector2D(CX, CY), R, FLinearColor(0.01f, 0.02f, 0.03f, 0.6f), 48);
	for (const float Mark : { 0.5f, 1.f })
	{
		for (int32 i = 0; i < 48; ++i)
		{
			const float A = i * PI / 24.f, B = (i + 1) * PI / 24.f;
			DrawLine(CX + FMath::Cos(A) * R * Mark, CY + FMath::Sin(A) * R * Mark, CX + FMath::Cos(B) * R * Mark, CY + FMath::Sin(B) * R * Mark, FLinearColor(1, 1, 1, Mark < 1.f ? 0.1f : 0.35f), Mark < 1.f ? 1.f : 2.f * S);
		}
	}
	// Bunkers, with an arrow and a name at the rim for one that is too far.
	for (const int32 Side : { -1, 1 })
	{
		const ARFESite* Site = Game.GetMap()->Site(Side);
		const bool bHit = Site->SinceHit() < 3.f && Site->IsStanding();
		const float Beat = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 9.f);
		const FLinearColor C = !Site->IsStanding() ? RFEColor::Coral().CopyWithNewOpacity(0.7f) : bHit ? FMath::Lerp(FLinearColor::White, RFEColor::Coral(), Beat) : FLinearColor(1, 1, 1, 0.85f);
		const FVector At = Site->GetActorLocation();
		const FVector2D Mid = Place(At);
		if (Mid.Size() < R * 1.02f)
		{
			const FVector2D Q[] = { Place(At + FVector(300, -380, 0)), Place(At + FVector(300, 380, 0)), Place(At + FVector(-300, 380, 0)), Place(At + FVector(-300, -380, 0)) };
			for (int32 i = 0; i < 4; ++i)
			{
				const FVector2D A = Q[i].GetClampedToMaxSize(R), B = Q[(i + 1) % 4].GetClampedToMaxSize(R);
				DrawLine(CX + A.X, CY + A.Y, CX + B.X, CY + B.Y, C, 2.2f * S);
			}
		}
		else
		{
			const FVector2D D = Mid.GetSafeNormal(), N(-D.Y, D.X), Tip = FVector2D(CX, CY) + D * R;
			for (const float E : { -1.f, 1.f }) { const FVector2D P = Tip - D * 13.f * S + N * E * 9.f * S; DrawLine(Tip.X, Tip.Y, P.X, P.Y, C, 3.f * S); }
			const FVector2D T = FVector2D(CX, CY) + D * (R - 32.f * S);
			Text(Site->GetName2(), T.X, T.Y - 9.f * S, 14, C, 0.5f, true);
		}
	}
	// The cannon and the outpost: a cross and a small square.
	TArray<const ARFEOutwork*, TInlineAllocator<12>> Works = { Siege.GetCannon(), Siege.GetDropship(), Siege.GetMast() };
	for (const ARFEOutpost* P : Siege.GetPlots()) { Works.Add(P); }
	for (const ARFETurret* T : Siege.GetTurrets()) { Works.Add(T); }
	for (const ARFEOutwork* W : Works)
	{
		if (!W || (!W->IsTarget() && !(W == Siege.GetCannon() && Siege.GetCannon()->GetStage() != ARFECannon::EStage::Away))) { continue; }
		const FVector2D P = FVector2D(CX, CY) + Place(W->GetActorLocation()).GetClampedToMaxSize(R - 8.f * S);
		const FLinearColor C = W->SinceHit() < 3.f && FMath::Sin(GetWorld()->GetTimeSeconds() * 9.f) > 0.f ? RFEColor::Coral() : RFEColor::Saffron();
		const float E = 7.f * S;
		if (W == Siege.GetCannon()) { DrawLine(P.X - E, P.Y, P.X + E, P.Y, C, 3.f * S); DrawLine(P.X, P.Y - E, P.X, P.Y + E, C, 3.f * S); }
		else { DrawLine(P.X - E, P.Y - E, P.X + E, P.Y - E, C, 2.f * S); DrawLine(P.X + E, P.Y - E, P.X + E, P.Y + E, C, 2.f * S); DrawLine(P.X + E, P.Y + E, P.X - E, P.Y + E, C, 2.f * S); DrawLine(P.X - E, P.Y + E, P.X - E, P.Y - E, C, 2.f * S); }
	}
	for (const ARFETrooper* Man : Siege.GetSquad())
	{
		const FVector2D P = Place(Man->GetActorLocation());
		if (!Man->IsAlive() || P.Size() > R - 4.f * S) { continue; }
		const float E = (Man == Siege.GetSelected() ? 5.f : 3.2f) * S;
		DrawRect(Man == Siege.GetSelected() ? RFEColor::Mint() : FLinearColor(0.25f, 0.62f, 1.f), CX + P.X - E, CY + P.Y - E, E * 2, E * 2);
	}
	for (const ARFEFoe* F : Siege.GetFoes())
	{
		if (!F->IsUp() || F->GetPhase() == ARFETarget::EPhase::Under || F->IsUnseen(Soldier.GetPawnViewLocation())) { continue; }
		const FVector2D P = Place(F->GetActorLocation());
		if (P.Size() > R - 4.f * S) { continue; }
		const FLinearColor Red(1.f, 0.16f, 0.1f);
		if (F->Flies()) { FCanvasTriangleItem T(FVector2D(CX + P.X, CY + P.Y - 7.f * S), FVector2D(CX + P.X - 6.f * S, CY + P.Y + 5.f * S), FVector2D(CX + P.X + 6.f * S, CY + P.Y + 5.f * S), Canvas->DefaultTexture->GetResource()); T.SetColor(Red); Canvas->DrawItem(T); }
		else { Fill(FVector2D(CX + P.X, CY + P.Y), (F->Radius > 90.f ? 5.5f : 3.8f) * S, Red, 12); }
	}
	// The player: a small chevron that always points up.
	DrawLine(CX, CY - 7.f * S, CX - 5.f * S, CY + 5.f * S, Ink, 2.5f * S);
	DrawLine(CX, CY - 7.f * S, CX + 5.f * S, CY + 5.f * S, Ink, 2.5f * S);
}

/** With a Patcher in hand, everything it can mend shows through the walls. */
void ARFEHUD::DrawWork(const ARFESoldier& Soldier, const ARFEGameMode& Game)
{
	const bool bPatcher = Soldier.Kit->GetKind() == ERFEKit::Patcher;
	const FVector Eye = Soldier.GetPawnViewLocation();
	auto Mark = [&](const FVector& At, const FLinearColor& C, float Size, const FString& Label)
	{
		FVector2D P;
		if (!Spot(At, P)) { return; }
		const float E = Size * S;
		const FVector2D Q[] = { { P.X, P.Y - E }, { P.X + E, P.Y }, { P.X, P.Y + E }, { P.X - E, P.Y } };
		for (int32 i = 0; i < 4; ++i) { DrawLine(Q[i].X, Q[i].Y, Q[(i + 1) % 4].X, Q[(i + 1) % 4].Y, C, 2.5f * S); }
		Text(FString::Printf(TEXT("%s%d m"), *Label, FMath::RoundToInt32(FVector::Dist(At, Eye) / 100.f)), P.X, P.Y + E + 3.f * S, 14, C, 0.5f);
	};
	const ARFESiege& Siege = *Game.GetSiege();
	const ARFECannon* Gun = Siege.GetCannon();
	if (Gun->GetStage() == ARFECannon::EStage::Coming || Gun->GetStage() == ARFECannon::EStage::Falling) { Mark(Gun->GetActorLocation() + FVector(0, 0, 60), RFEColor::Saffron(), 14.f, TEXT("Cannon drop   ")); }
	else if (Gun->GetStage() == ARFECannon::EStage::Ready && (Gun->GetHealth() < 40.f || (bPatcher && Gun->GetHealth() < 90.f)) && Soldier.Kit->GetWork() != Gun) { Mark(Gun->GetActorLocation() + FVector(0, 0, 260), Gun->GetHealth() < 40.f ? RFEColor::Coral() : RFEColor::Amber(), 11.f, TEXT("Cannon   ")); }
	const ARFEDropship* Ship = Siege.GetDropship();
	if (Ship->GetStage() == ARFEDropship::EStage::Coming || Ship->GetStage() == ARFEDropship::EStage::Down) { Mark(Ship->GetActorLocation() + FVector(0, 0, 420), Ship->SinceHit() < 3.f ? RFEColor::Coral() : RFEColor::Saffron(), 13.f, TEXT("Dropship   ")); }
	if (Siege.GetMast()->IsOn()) { Mark(Siege.GetMast()->GetActorLocation() + FVector(0, 0, 620), Siege.GetMast()->WeldAlpha() < 0.45f ? RFEColor::Coral() : RFEColor::Saffron(), 13.f, TEXT("Signal mast   ")); }
	if (Siege.GetNest() && Siege.GetNest()->IsUp()) { Mark(Siege.GetNest()->GetActorLocation() + FVector(0, 0, 420), RFEColor::Coral(), 13.f, TEXT("Nest   ")); }
	if (bPatcher)
	{
		for (const ARFETurret* T : Siege.GetTurrets())
		{
			if (Soldier.Kit->GetWork() == T) { continue; }
			if (T->IsStanding()) { if (T->WeldAlpha() < 0.95f) { Mark(T->GetActorLocation() + FVector(0, 0, 200), RFEColor::Amber(), 9.f, TEXT("Turret   ")); } }
			else if (T->IsFree()) { Mark(T->GetActorLocation() + FVector(0, 0, 60), RFEColor::Mint(), 8.f, T->BuildAlpha() > 0.f ? FString::Printf(TEXT("Turret %d%%   "), FMath::FloorToInt32(T->BuildAlpha() * 100.f)) : FString(TEXT("Build turret   "))); }
		}
		for (const ARFEOutpost* Plot : Siege.GetPlots())
		{
			if (Soldier.Kit->GetWork() == Plot) { continue; }
			if (Plot->IsStanding()) { if (Plot->WeldAlpha() < 0.95f) { Mark(Plot->GetActorLocation() + FVector(0, 0, 150), RFEColor::Amber(), 11.f, TEXT("Outpost   ")); } }
			else if (Plot->IsFree()) { Mark(Plot->GetActorLocation() + FVector(0, 0, 70), RFEColor::Mint(), 11.f, Plot->BuildAlpha() > 0.f ? FString::Printf(TEXT("Outpost %d%%   "), FMath::FloorToInt32(Plot->BuildAlpha() * 100.f)) : FString(TEXT("Build outpost   "))); }
			else if (const FString Why = Plot->Refuse(); !Why.IsEmpty()) { Mark(Plot->GetActorLocation() + FVector(0, 0, 70), RFEColor::Coral().CopyWithNewOpacity(0.7f), 8.f, Why + TEXT("   ")); }
		}
	}
	for (const int32 Side : { -1, 1 })
	{
		const ARFESite* Site = Game.GetMap()->Site(Side);
		if (Game.Upgrades > 0 && Site->IsStanding() && Site->GetLevel() < 2) { Mark(Site->GetJunction()->GetActorLocation(), RFEColor::Mint(), 13.f, TEXT("Upgrade   ")); }
		else if (bPatcher && !Site->IsStanding()) { Mark(Site->GetJunction()->GetActorLocation(), RFEColor::Coral(), 13.f, TEXT("Rebuild   ")); }
		else if (bPatcher && Site->GetShield() < Site->ShieldMax() * 0.95f) { Mark(Site->GetJunction()->GetActorLocation(), RFEColor::Mint(), 9.f, TEXT("Shield   ")); }
		if (!bPatcher || !Site->IsStanding()) { continue; }
		for (const ARFEPatch* P : Site->GetPatches()) { if (P->Damage > 0.5f && Soldier.Kit->GetWork() != P) { Mark(P->GetActorLocation(), RFEColor::Amber().CopyWithNewOpacity(0.9f), FMath::Clamp(6.f + P->Damage * 0.5f, 6.f, 16.f), TEXT("")); } }
	}
}

void ARFEHUD::DrawOrders(const ARFESoldier&, const ARFEGameMode& Game)
{
	const URFEProfile& P = URFEProfile::Get();
	const ARFESiege& Siege = *Game.GetSiege();
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	if (const ARFETrooper* Man = Siege.GetSelected())
	{
		const TPair<ERFEAction, const TCHAR*> Rows[] = { { ERFEAction::OrderReed, TEXT("Go to Reed") }, { ERFEAction::OrderBell, TEXT("Go to Bell") }, { ERFEAction::OrderFollow, TEXT("Follow me") }, { ERFEAction::OrderHold, TEXT("Hold this spot") }, { ERFEAction::OrderOutpost, TEXT("Go to the outpost") } };
		const int32 Count = Siege.GetOutpost() ? 5 : 4;
		const float Tall = (50.f + 27.f * Count) * S;
		const float X = W * 0.5f + 120.f * S, Y = H * 0.5f - 60.f * S;
		DrawRect(Shade, X, Y, 270.f * S, Tall);
		DrawRect(RFEColor::Mint(), X, Y, 4.f * S, Tall);
		Text(FString::Printf(TEXT("%s   %s"), *Man->Called().ToUpper(), Man->GetKit() == ERFEKit::Rattler ? TEXT("rifle") : Man->GetKit() == ERFEKit::Scorcher ? TEXT("flame") : TEXT("repairs")), X + 18.f * S, Y + 8.f * S, 20, RFEColor::Mint(), 0.f, true);
		for (int32 i = 0; i < Count; ++i)
		{
			Text(P.KeyName(Rows[i].Key), X + 18.f * S, Y + (42.f + i * 27.f) * S, 18, RFEColor::Saffron());
			Text(Rows[i].Value, X + 84.f * S, Y + (42.f + i * 27.f) * S, 18, Ink);
		}
		FVector2D At;
		if (Spot(Man->GetActorLocation() + FVector(0, 0, 200), At)) { Text(Man->Called(), At.X, At.Y - 20.f * S, 18, RFEColor::Mint(), 0.5f, true); }
	}
	else if (const ARFETrooper* Under = Siege.Pointed())
	{
		FVector2D At;
		if (Spot(Under->GetActorLocation() + FVector(0, 0, 200), At))
		{
			Text(Under->Called(), At.X, At.Y - 22.f * S, 17, Ink, 0.5f, true);
			Text(FString::Printf(TEXT("%s   orders"), *P.KeyName(ERFEAction::Order)), At.X, At.Y - 2.f * S, 14, Faint, 0.5f);
		}
	}
}

/** Everyone alive by name. The world keeps moving behind it. */
void ARFEHUD::DrawRadio(const ARFEGameMode& Game)
{
	const ARFESiege& Siege = *Game.GetSiege();
	if (!Siege.IsRadioOn()) { return; }
	const URFEProfile& P = URFEProfile::Get();
	const TArray<ARFESiege::FRadioRow> Rows = Siege.RadioRows();
	// A window of the list that follows the chosen row.
	constexpr int32 Shown = 13;
	const int32 First = FMath::Clamp(Siege.RadioRow - Shown / 2, 0, FMath::Max(0, Rows.Num() - Shown)), Count = FMath::Min(Shown, Rows.Num());
	const float X = 56.f * S, Wide = 400.f * S, Line = 30.f * S, Tall = (Count + 6) * Line + 24.f * S, Y = Canvas->ClipY * 0.44f - Tall * 0.5f;
	DrawRect(Shade.CopyWithNewOpacity(0.78f), X, Y, Wide, Tall);
	DrawRect(RFEColor::Mint(), X, Y, 4.f * S, Tall);
	Text(TEXT("RADIO"), X + 20.f * S, Y + 10.f * S, 20, RFEColor::Mint(), 0.f, true);
	Text(TEXT("Wheel   choose"), X + Wide - 16.f * S, Y + 13.f * S, 15, Faint, 1.f);
	for (int32 i = 0; i < Count; ++i)
	{
		const ARFESiege::FRadioRow& R = Rows[First + i];
		const float At = Y + 46.f * S + i * Line;
		const bool bOn = First + i == Siege.RadioRow, bGroup = R.Men.Num() != 1, bWeak = !bGroup && R.Men[0]->GetHealth() < 45.f;
		if (bOn) { DrawRect(FLinearColor(1.f, 0.7f, 0.2f, 0.2f), X + 8.f * S, At - 2.f * S, Wide - 16.f * S, Line - 2.f * S); }
		Text(R.Name, X + 20.f * S, At, 18, bOn ? RFEColor::Saffron() : bGroup ? RFEColor::Mint() : Ink, 0.f, bOn || bGroup);
		Text(R.Note, X + Wide - 20.f * S, At + 2.f * S, 15, bWeak ? RFEColor::Coral() : bOn ? Ink : Faint, 1.f);
		if (bOn && !bGroup)
		{
			FVector2D Over;
			if (Spot(R.Men[0]->GetActorLocation() + FVector(0, 0, 215), Over)) { Text(R.Name, Over.X, Over.Y - 12.f * S, 18, RFEColor::Saffron(), 0.5f, true); }
		}
	}
	const TPair<ERFEAction, const TCHAR*> Orders[] = { { ERFEAction::OrderReed, TEXT("Go to Reed") }, { ERFEAction::OrderBell, TEXT("Go to Bell") }, { ERFEAction::OrderFollow, TEXT("Follow me") }, { ERFEAction::OrderHold, TEXT("Hold where I look") }, { ERFEAction::OrderOutpost, TEXT("Outpost") }, { ERFEAction::Radio, TEXT("Close") } };
	const float Base = Y + 58.f * S + Count * Line;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Orders); ++i)
	{
		const float CX = X + 20.f * S + (i % 2) * 190.f * S, CY = Base + (i / 2) * Line;
		Text(P.KeyName(Orders[i].Key), CX, CY, 17, RFEColor::Saffron(), 0.f, true);
		Text(Orders[i].Value, CX + 34.f * S, CY, 17, Orders[i].Key == ERFEAction::OrderOutpost && !Siege.GetOutpost() ? Faint : Ink);
	}
}

void ARFEHUD::DrawDrill(const ARFEGameMode& Game)
{
	const ARFEDrills& D = *Game.GetDrills();
	const float W = Canvas->ClipX, Y = 122.f * S;
	const FString Words = D.Words();
	const float Half = FMath::Max(300.f, Words.Len() * 5.2f + 30.f) * S;
	DrawRect(Shade.CopyWithNewOpacity(0.72f), W * 0.5f - Half, Y, Half * 2.f, 104.f * S);
	DrawRect(RFEColor::Saffron(), W * 0.5f - Half, Y, Half * 2.f, 3.f * S);
	Text(D.Title(), W * 0.5f, Y + 12.f * S, 21, D.Praise() < 1.2f ? RFEColor::Mint() : RFEColor::Saffron(), 0.5f, true);
	Text(Words, W * 0.5f, Y + 42.f * S, 20, Ink, 0.5f);
	if (!D.IsDone()) { Text(TEXT("Enter   skip this one        Esc   menu"), W * 0.5f, Y + 74.f * S, 15, Faint, 0.5f); }
	if (const float A = D.Alpha(); A >= 0.f && !D.IsDone()) { DrawRect(RFEColor::Mint(), W * 0.5f - Half, Y + 101.f * S, Half * 2.f * FMath::Clamp(A, 0.f, 1.f), 3.f * S); }
}

void ARFEHUD::DrawCaptions(const ARFEGameMode& Game)
{
	const float H = Canvas->ClipY;
	const TArray<ARFEGameMode::FCaption>& Lines = Game.GetCaptions();
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		const ARFEGameMode::FCaption& C = Lines[Lines.Num() - 1 - i];
		Text(C.Line, Canvas->ClipX * 0.5f, H * 0.80f - i * 28.f * S, i == 0 ? 21 : 18, C.Color.CopyWithNewOpacity(FMath::Clamp(6.f - C.Age, 0.f, 1.f) * (i == 0 ? 1.f : 0.6f)), 0.5f, i == 0);
	}
}
