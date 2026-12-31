#include "RFEGame.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEKit.h"
#include "RFELane.h"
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
	bCrossing = false;
	Siege->Begin(static_cast<ERFEDifficulty>(FMath::Clamp(URFEProfile::Get().Difficulty, 0, 2)));
	if (ARFESoldier* Soldier = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Soldier->Kit->Equip(ERFEKit::Tine);
		Soldier->ResetAt(FTransform(FRotator::ZeroRotator, Map->Reed() + FVector(60, -90, 95)));
	}
}

void ARFEGameMode::StartPractice()
{
	Captions.Reset();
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
		Soldier->Kit->Equip(ERFEKit::Tine);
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
	case EScreen::Start: return { TEXT("Defend the crossing"), Hardness, TEXT("Practice lane"), TEXT("Controls and settings"), TEXT("Quit") };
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
		else if (Item == 2) { Open(EScreen::None); Game->StartPractice(); }
		else if (Item == 3) { Open(EScreen::Controls); }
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
	case Invert: P.bInvertLook = !P.bInvertLook; break;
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
	if (Kit.GetHitMark() > 0.f)
	{
		const FLinearColor C = (Kit.WasPlate() ? RFEColor::Violet() : Kit.WasHinge() ? RFEColor::Saffron() : Ink).CopyWithNewOpacity(Kit.GetHitMark());
		const float In = 7.f * S, Out = (Kit.WasHinge() ? 17.f : 13.f) * S;
		for (const FVector2D& D : { FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1) })
		{
			DrawLine(X + D.X * In, Y + D.Y * In, X + D.X * Out, Y + D.Y * Out, C, 2.2f * S);
		}
	}
	if (Kit.GetKind() == ERFEKit::Tine)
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
	if (Kit.GetKind() == ERFEKit::Kiln)
	{
		const FLinearColor C = Kit.IsOverheated() ? RFEColor::Coral() : FMath::Lerp(Ink, RFEColor::Saffron(), Kit.GetHeat() / 100.f);
		Ring(X, Y, 34.f * S, Kit.GetHeat() / 100.f, C);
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

	if (Soldier->GetHurt() > 0.f)
	{
		// Thin nested frames add up to a soft edge.
		const FLinearColor C(0.55f, 0.03f, 0.02f, Soldier->GetHurt() * 0.05f);
		for (int32 i = 1; i <= 10; ++i)
		{
			const float E = H * 0.012f * i;
			DrawRect(C, 0, 0, W, E);
			DrawRect(C, 0, H - E, W, E);
			DrawRect(C, 0, E, E, H - E * 2);
			DrawRect(C, W - E, E, E, H - E * 2);
		}
		// A wedge that points at whoever fired.
		const FVector To = (Soldier->GetHurtFrom() - Soldier->GetActorLocation()).GetSafeNormal2D();
		const float Angle = FMath::Atan2(FVector::DotProduct(To, Soldier->GetActorRightVector()), FVector::DotProduct(To, Soldier->GetActorForwardVector()));
		for (int32 i = -5; i <= 5; ++i)
		{
			const float A = Angle + i * 0.035f, R = 190.f * S;
			DrawLine(W * 0.5f + FMath::Sin(A) * R, H * 0.5f - FMath::Cos(A) * R, W * 0.5f + FMath::Sin(A) * (R + 16.f * S), H * 0.5f - FMath::Cos(A) * (R + 16.f * S),
				RFEColor::Coral().CopyWithNewOpacity(Soldier->GetHurt()), 5.f * S);
		}
	}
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
	DrawRect(Shade, X + 28.f * S, Y + 4.f * S, 260.f * S, 8.f * S);
	DrawRect(Soldier->GetHealth() > 30.f ? Ink : RFEColor::Coral(), X + 28.f * S, Y + 4.f * S, 260.f * S * Soldier->GetHealth() / 100.f, 8.f * S);

	// Kit, low right.
	const float KX = W - 56.f * S;
	Text(FString(URFEKit::Name(Kit.GetKind())).ToUpper(), KX, H - 122.f * S, 17, Ink, 1.f);
	const float KY = H - 94.f * S;
	auto Bar = [&](float Alpha, const FLinearColor& Color)
	{
		DrawRect(Shade, KX - 190.f * S, H - 46.f * S, 190.f * S, 5.f * S);
		DrawRect(Color, KX - 190.f * S, H - 46.f * S, 190.f * S * FMath::Clamp(Alpha, 0.f, 1.f), 5.f * S);
	};
	if (Kit.GetKind() == ERFEKit::Tine)
	{
		// The magazine stays honest during a reload. The bar shows how long is left.
		const bool bLow = Kit.GetMagazine() <= URFETuning::Get().TineMagazine / 4;
		const FLinearColor C = Kit.IsSpent() ? RFEColor::Coral() : bLow ? RFEColor::Saffron() : Ink;
		if (Kit.IsSupplied())
		{
			Infinity(KX, KY + 21.f * S, 34.f * S, Ink);
			Text(FString::Printf(TEXT("%d /"), Kit.GetMagazine()), KX - 52.f * S, KY, 34, C, 1.f, true);
		}
		else { Text(FString::Printf(TEXT("%d / %d"), Kit.GetMagazine(), Kit.GetReserve()), KX, KY, 34, C, 1.f, true); }
		if (Kit.IsReloading()) { Bar(Kit.GetReloadAlpha(), RFEColor::Saffron()); }
	}
	else if (Kit.GetKind() == ERFEKit::Kiln)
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
		Text(Work ? Work->WeldLabel() : FString(TEXT("FIND DAMAGE")), KX, KY, 30, Ink, 1.f, true);
	}
	if (Kit.IsSpent()) { Text(Kit.GetKind() == ERFEKit::Tine ? TEXT("OUT OF ROUNDS   Return to a bunker") : TEXT("OUT OF FUEL   Return to a bunker"), W * 0.5f, H * 0.68f, 22, RFEColor::Coral(), 0.5f, true); }
	else if (Kit.GetResupplyNote() > 0.f) { Text(TEXT("Resupplied"), W * 0.5f, H * 0.68f, 20, Ink.CopyWithNewOpacity(FMath::Min(1.f, Kit.GetResupplyNote())), 0.5f); }

	// Crossing clock, top centre.
	const bool bSiege = Game->GetSiege() && Game->GetSiege()->IsOn();
	if (bSiege) { DrawSites(*Soldier, *Game); DrawSiege(*Soldier, *Game); DrawWork(*Soldier, *Game); DrawOrders(*Soldier, *Game); DrawRadar(*Soldier, *Game); }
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
		{ K(ERFEAction::Interact), TEXT("Use, or hold at a rack to swap kit") },
		{ K(ERFEAction::Order), TEXT("Pick the soldier you point at") },
		{ FString::Printf(TEXT("%s %s %s %s"), *K(ERFEAction::OrderReed), *K(ERFEAction::OrderBell), *K(ERFEAction::OrderFollow), *K(ERFEAction::OrderHold)), TEXT("Send to Reed, to Bell, follow, hold here") },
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
		const float Wide = 600.f * S, High = 36.f * S;
		RowBoxes[Index] = FBox2D(FVector2D(X, Y), FVector2D(X + Wide, Y + High));
		const bool bOn = PC.Row == Index;
		if (bOn) { DrawRect(FLinearColor(1.f, 0.7f, 0.2f, 0.13f), X, Y, Wide, High); DrawRect(RFEColor::Saffron(), X, Y, 4.f * S, High); }
		Text(Name, X + 20.f * S, Y + 6.f * S, 19, bOn ? Ink : Faint);
		Text(Value, X + Wide - 20.f * S, Y + 6.f * S, 19, bOn ? RFEColor::Saffron() : Ink, 1.f, true);
	};
	const float L = W * 0.5f - 640.f * S, R = W * 0.5f + 40.f * S, Top = 170.f * S, Line = 40.f * S;
	Text(TEXT("SETTINGS"), L + 20.f * S, Top - 44.f * S, 22, Ink, 0.f, true);
	Text(TEXT("KEYS"), R + 20.f * S, Top - 44.f * S, 22, Ink, 0.f, true);
	const TPair<const TCHAR*, FString> Settings[] = {
		{ TEXT("Look sensitivity"), FString::Printf(TEXT("%.2f"), P.LookSensitivity) },
		{ TEXT("Aimed sensitivity"), FString::Printf(TEXT("%.2f"), P.AimSensitivity) },
		{ TEXT("Field of view"), FString::Printf(TEXT("%.0f"), P.FieldOfView) },
		{ TEXT("Peek"), P.bPeekToggle ? TEXT("Toggle") : TEXT("Hold") },
		{ TEXT("Camera motion"), FString::Printf(TEXT("%.0f%%"), P.CameraMotion * 100.f) },
		{ TEXT("Invert look"), P.bInvertLook ? TEXT("On") : TEXT("Off") },
		{ TEXT("Music volume"), P.MusicVolume > 0.f ? FString::Printf(TEXT("%.0f%%"), P.MusicVolume * 100.f) : FString(TEXT("Off")) } };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Settings); ++i) { DrawRow(i, L, Top + i * Line, Settings[i].Key, Settings[i].Value); }
	for (int32 i = 0; i < static_cast<int32>(ERFEAction::Count); ++i)
	{
		const int32 Index = ARFEPlayerController::FirstBinding + i;
		const bool bAsking = PC.Row == Index && PC.Ask == EAsk::Key;
		DrawRow(Index, R, Top + i * Line, ARFESoldier::ActionName(static_cast<ERFEAction>(i)), bAsking ? TEXT("Press a key") : P.KeyName(static_cast<ERFEAction>(i)));
	}
	DrawRow(ARFEPlayerController::Restore, L, Top + 8 * Line, TEXT("Restore default controls"), PC.Ask == EAsk::Restore ? TEXT("Enter to confirm") : TEXT(""));

	FString Hint = TEXT("Up and Down   Choose        Left and Right   Change        Enter or click   Rebind");
	const ERFEAction Action = static_cast<ERFEAction>(FMath::Clamp(PC.Row - ARFEPlayerController::FirstBinding, 0, static_cast<int32>(ERFEAction::Count) - 1));
	if (PC.Ask == EAsk::Key) { Hint = FString::Printf(TEXT("%s is on %s. Press its new key, or Esc to keep it."), ARFESoldier::ActionName(Action), *P.KeyName(Action)); }
	else if (PC.Ask == EAsk::Conflict)
	{
		Hint = FString::Printf(TEXT("%s already uses %s.   S   Swap the two keys      R   Move it here and unbind %s      Esc   Cancel"),
			ARFESoldier::ActionName(PC.Displaced), *PC.Proposed.GetDisplayName().ToString(), ARFESoldier::ActionName(PC.Displaced));
	}
	else if (PC.Ask == EAsk::Restore) { Hint = TEXT("This puts every key and both sensitivities back.   Enter   Restore      Esc   Keep mine"); }
	Text(Hint, W * 0.5f, H - 150.f * S, 21, PC.Ask == EAsk::None ? Faint : RFEColor::Saffron(), 0.5f);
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
		Text(TEXT("Two bunkers, one high road and six minutes. Hold at least one of them."), W * 0.5f, Y, 21, Faint, 0.5f);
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
		const bool bLow = Site->GetStructure() <= 50.f;
		const float Beat = 0.55f + 0.45f * FMath::Sin(GetWorld()->GetTimeSeconds() * 9.f);
		DrawRect(Shade, X - 10.f * S, Y - 6.f * S, Wide + 20.f * S, 72.f * S);
		if (bHit) { DrawRect(RFEColor::Coral().CopyWithNewOpacity(0.25f + 0.6f * Beat), X - 10.f * S, Y - 6.f * S, Wide + 20.f * S, 3.f * S); }
		Text(FString(Site->GetName2()).ToUpper(), X, Y, 20, Ink, 0.f, true);
		const FString State = !Site->IsStanding() ? (Site->IsContested() ? TEXT("DOWN   CONTESTED") : Site->BuildAlpha() > 0.f ? FString::Printf(TEXT("DOWN   REBUILD %d%%"), FMath::FloorToInt32(Site->BuildAlpha() * 100.f)) : FString(TEXT("DOWN   REBUILD IT"))) : FString(bHit ? TEXT("UNDER ATTACK") : TEXT("HOLDING"));
		Text(State, X + Wide, Y + 2.f * S, 17, !Site->IsStanding() || bHit ? RFEColor::Coral() : Faint, 1.f, bHit);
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
			DrawRect(bLow ? RFEColor::Coral() : RFEColor::Bone(), X, Y + 45.f * S, Wide * Site->GetStructure() / 100.f, 11.f * S);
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

void ARFEHUD::DrawSiege(const ARFESoldier& Soldier, const ARFEGameMode& Game)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const ARFESiege& Siege = *Game.GetSiege();
	const int32 Left = FMath::Max(0, FMath::CeilToInt32(ARFESiege::Length - Siege.GetClock()));
	Text(FString::Printf(TEXT("%d:%02d"), Left / 60, Left % 60), W * 0.5f, 22.f * S, 32, Ink, 0.5f, true);
	Text(FString::Printf(TEXT("WAVE %d OF %d"), Siege.GetWave() + 1, ARFESiege::Waves), W * 0.5f, 60.f * S, 16, Ink, 0.5f);
	float Y = 108.f * S;
	if (Siege.GetFallen() > 0.f)
	{
		Text(FString::Printf(TEXT("BOTH BUNKERS ARE DOWN   %d"), FMath::CeilToInt32(URFETuning::Get().LoseTime - Siege.GetFallen())), W * 0.5f, Y, 28, RFEColor::Coral(), 0.5f, true);
		Text(TEXT("Raise one with a Spindle from the outdoor locker"), W * 0.5f, Y + 36.f * S, 18, Ink, 0.5f);
		Y += 72.f * S;
	}
	if (Game.Upgrades > 0)
	{
		Text(Game.Upgrades > 1 ? TEXT("2 UPGRADES READY") : TEXT("UPGRADE READY"), W * 0.5f, Y, 22, RFEColor::Mint(), 0.5f, true);
		Text(TEXT("Take a Spindle to the yellow box outside either bunker"), W * 0.5f, Y + 28.f * S, 17, Ink, 0.5f);
		Y += 60.f * S;
	}
	if (Siege.IsRoadTask())
	{
		Text(TEXT("Hold the high road for a shield level"), W * 0.5f, Y, 17, Ink, 0.5f);
		DrawRect(Shade, W * 0.5f - 110.f * S, Y + 26.f * S, 220.f * S, 6.f * S);
		DrawRect(RFEColor::Saffron(), W * 0.5f - 110.f * S, Y + 26.f * S, 220.f * S * FMath::Clamp(Siege.GetRoadHeld() / URFETuning::Get().HoldRoadTime, 0.f, 1.f), 6.f * S);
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
	for (const ARFETrooper* Man : Siege.GetSquad())
	{
		const FVector2D P = Place(Man->GetActorLocation());
		if (!Man->IsAlive() || P.Size() > R - 4.f * S) { continue; }
		const float E = (Man == Siege.GetSelected() ? 5.f : 3.2f) * S;
		DrawRect(Man == Siege.GetSelected() ? RFEColor::Mint() : FLinearColor(0.25f, 0.62f, 1.f), CX + P.X - E, CY + P.Y - E, E * 2, E * 2);
	}
	for (const ARFEFoe* F : Siege.GetFoes())
	{
		if (!F->IsUp() || F->GetPhase() == ARFETarget::EPhase::Under) { continue; }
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

/** With a Spindle in hand, everything it can mend shows through the walls. */
void ARFEHUD::DrawWork(const ARFESoldier& Soldier, const ARFEGameMode& Game)
{
	const bool bSpindle = Soldier.Kit->GetKind() == ERFEKit::Spindle;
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
	for (const int32 Side : { -1, 1 })
	{
		const ARFESite* Site = Game.GetMap()->Site(Side);
		if (Game.Upgrades > 0 && Site->IsStanding() && Site->GetLevel() < 2) { Mark(Site->GetJunction()->GetActorLocation(), RFEColor::Mint(), 13.f, TEXT("Upgrade   ")); }
		else if (bSpindle && !Site->IsStanding()) { Mark(Site->GetJunction()->GetActorLocation(), RFEColor::Coral(), 13.f, TEXT("Rebuild   ")); }
		else if (bSpindle && Site->GetShield() < Site->ShieldMax() * 0.95f) { Mark(Site->GetJunction()->GetActorLocation(), RFEColor::Mint(), 9.f, TEXT("Shield   ")); }
		if (!bSpindle || !Site->IsStanding()) { continue; }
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
		const TPair<ERFEAction, const TCHAR*> Rows[] = { { ERFEAction::OrderReed, TEXT("Go to Reed") }, { ERFEAction::OrderBell, TEXT("Go to Bell") }, { ERFEAction::OrderFollow, TEXT("Follow me") }, { ERFEAction::OrderHold, TEXT("Hold this spot") } };
		const float X = W * 0.5f + 120.f * S, Y = H * 0.5f - 60.f * S;
		DrawRect(Shade, X, Y, 270.f * S, 158.f * S);
		DrawRect(RFEColor::Mint(), X, Y, 4.f * S, 158.f * S);
		Text(FString::Printf(TEXT("%s   %s"), *Man->Called().ToUpper(), Man->GetKit() == ERFEKit::Tine ? TEXT("rifle") : Man->GetKit() == ERFEKit::Kiln ? TEXT("flame") : TEXT("repairs")), X + 18.f * S, Y + 8.f * S, 20, RFEColor::Mint(), 0.f, true);
		for (int32 i = 0; i < 4; ++i)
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
