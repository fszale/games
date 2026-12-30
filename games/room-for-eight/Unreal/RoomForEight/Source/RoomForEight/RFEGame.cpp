#include "RFEGame.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEKit.h"
#include "RFELane.h"
#include "RFESelfTest.h"
#include "RFESoldier.h"
#include "RFETargets.h"
#include "RFETuning.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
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
	if (FParse::Param(FCommandLine::Get(), TEXT("RFETest")) || FParse::Param(FCommandLine::Get(), TEXT("RFEShots")))
	{
		GetWorld()->SpawnActor<ARFESelfTest>();
	}
}

FTransform ARFEGameMode::SpawnPoint() const
{
	return FTransform(FRotator::ZeroRotator, (Map ? Map->Reed() : FVector::ZeroVector) + FVector(60, -90, 95));
}

void ARFEGameMode::ResetLane()
{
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

void ARFEPlayerController::SetPaused(bool bNow)
{
	UGameplayStatics::SetGamePaused(this, bNow);
	Ask = EAsk::None;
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

/** One press while paused. Repeats only move and nudge. */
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
	else if (Key == EKeys::Escape) { SetPaused(false); }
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
	else if (Key == EKeys::BackSpace)
	{
		SetPaused(false);
		if (ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>()) { Game->ResetLane(); }
	}
	else if (Key == EKeys::End)
	{
		P.SaveConfig();
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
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
		return bDown || Params.Event == IE_Repeat ? MenuKey(Params.Key, !bDown) : true;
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
		const FLinearColor C = (Kit.WasHinge() ? RFEColor::Saffron() : Ink).CopyWithNewOpacity(Kit.GetHitMark());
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
	else if (const ARFESeam* Seam = Kit.GetSeam())
	{
		Ring(X, Y, 40.f * S, Seam->GetIntegrity() / 100.f, RFEColor::Bone());
		if (Kit.GetBraceAlpha() > 0.f) { Ring(X, Y, 50.f * S, Kit.GetBraceAlpha(), RFEColor::Saffron()); }
		Text(FString::Printf(TEXT("%d%%"), FMath::FloorToInt32(Seam->GetIntegrity())), X, Y + 48.f * S, 18, Ink, 0.5f);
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
		Text(TEXT("Returning to Reed"), W * 0.5f, H * 0.5f, 20, Faint, 0.5f);
		return;
	}

	DrawCrosshair(*Soldier);

	// Health, low left.
	const float X = 56.f * S, Y = H - 70.f * S;
	DrawRect(Ink, X, Y + 6.f * S, 16.f * S, 4.f * S);
	DrawRect(Ink, X + 6.f * S, Y, 4.f * S, 16.f * S);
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
		const ARFESeam* Seam = Kit.GetSeam();
		Text(!Seam ? TEXT("FIND A BREACH") : Seam->GetIntegrity() >= 100.f ? TEXT("SEALED") : Seam->HasPlate() ? *FString::Printf(TEXT("PLATE %.0f s"), Seam->GetPlateLeft()) : TEXT("SEAM OPEN"), KX, KY, 30, Ink, 1.f, true);
	}
	if (Kit.IsSpent()) { Text(Kit.GetKind() == ERFEKit::Tine ? TEXT("OUT OF ROUNDS   Return to a bunker") : TEXT("OUT OF FUEL   Return to a bunker"), W * 0.5f, H * 0.68f, 22, RFEColor::Coral(), 0.5f, true); }
	else if (Kit.GetResupplyNote() > 0.f) { Text(TEXT("Resupplied"), W * 0.5f, H * 0.68f, 20, Ink.CopyWithNewOpacity(FMath::Min(1.f, Kit.GetResupplyNote())), 0.5f); }

	// Crossing clock, top centre.
	if (Game->IsCrossing()) { Text(FString::Printf(TEXT("%.1f"), Game->GetCrossingTime()), W * 0.5f, 36.f * S, 30, Ink, 0.5f, true); }
	FString Laps;
	if (Game->GetLastTime(ERFERoute::Causeway) > 0.f) { Laps += FString::Printf(TEXT("Causeway %.1f s   "), Game->GetLastTime(ERFERoute::Causeway)); }
	if (Game->GetLastTime(ERFERoute::Trench) > 0.f) { Laps += FString::Printf(TEXT("Trench %.1f s   "), Game->GetLastTime(ERFERoute::Trench)); }
	if (Game->GetLastTime(ERFERoute::Open) > 0.f) { Laps += FString::Printf(TEXT("Open ground %.1f s"), Game->GetLastTime(ERFERoute::Open)); }
	if (!Laps.IsEmpty()) { Text(Laps.TrimEnd(), W * 0.5f, 76.f * S, 17, Faint, 0.5f); }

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
	if (PC && PC->IsPaused()) { DrawPause(*PC); return; }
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

void ARFEHUD::DrawPause(const ARFEPlayerController& PC)
{
	using EAsk = ARFEPlayerController::EAsk;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const URFEProfile& P = URFEProfile::Get();
	DrawRect(FLinearColor(0.01f, 0.015f, 0.02f, 0.86f), 0, 0, W, H);
	Text(TEXT("PAUSED"), W * 0.5f, 60.f * S, 46, Ink, 0.5f, true);
	RowBoxes.SetNum(ARFEPlayerController::Rows);
	auto DrawRow = [&](int32 Index, float X, float Y, const FString& Name, const FString& Value)
	{
		const float Wide = 600.f * S, High = 40.f * S;
		RowBoxes[Index] = FBox2D(FVector2D(X, Y), FVector2D(X + Wide, Y + High));
		const bool bOn = PC.Row == Index;
		if (bOn) { DrawRect(FLinearColor(1.f, 0.7f, 0.2f, 0.13f), X, Y, Wide, High); DrawRect(RFEColor::Saffron(), X, Y, 4.f * S, High); }
		Text(Name, X + 20.f * S, Y + 8.f * S, 20, bOn ? Ink : Faint);
		Text(Value, X + Wide - 20.f * S, Y + 8.f * S, 20, bOn ? RFEColor::Saffron() : Ink, 1.f, true);
	};
	const float L = W * 0.5f - 640.f * S, R = W * 0.5f + 40.f * S, Top = 200.f * S;
	Text(TEXT("SETTINGS"), L + 20.f * S, Top - 44.f * S, 22, Ink, 0.f, true);
	Text(TEXT("CONTROLS"), R + 20.f * S, Top - 44.f * S, 22, Ink, 0.f, true);
	const TPair<const TCHAR*, FString> Settings[] = {
		{ TEXT("Look sensitivity"), FString::Printf(TEXT("%.2f"), P.LookSensitivity) },
		{ TEXT("Aimed sensitivity"), FString::Printf(TEXT("%.2f"), P.AimSensitivity) },
		{ TEXT("Field of view"), FString::Printf(TEXT("%.0f"), P.FieldOfView) },
		{ TEXT("Peek"), P.bPeekToggle ? TEXT("Toggle") : TEXT("Hold") },
		{ TEXT("Camera motion"), FString::Printf(TEXT("%.0f%%"), P.CameraMotion * 100.f) },
		{ TEXT("Invert look"), P.bInvertLook ? TEXT("On") : TEXT("Off") } };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Settings); ++i) { DrawRow(i, L, Top + i * 44.f * S, Settings[i].Key, Settings[i].Value); }
	for (int32 i = 0; i < static_cast<int32>(ERFEAction::Count); ++i)
	{
		const int32 Index = ARFEPlayerController::FirstBinding + i;
		const bool bAsking = PC.Row == Index && PC.Ask == EAsk::Key;
		DrawRow(Index, R, Top + i * 44.f * S, ARFESoldier::ActionName(static_cast<ERFEAction>(i)), bAsking ? TEXT("Press a key") : P.KeyName(static_cast<ERFEAction>(i)));
	}
	DrawRow(ARFEPlayerController::Restore, L, Top + 8 * 44.f * S, TEXT("Restore default controls"), PC.Ask == EAsk::Restore ? TEXT("Enter to confirm") : TEXT(""));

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
	Text(TEXT("Esc   Resume        Backspace   Restart lane        End   Quit"), W * 0.5f, H - 100.f * S, 21, Faint, 0.5f);
}
