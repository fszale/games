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
		for (ARFESkirl* Skirl : Map->Skirls) { Skirl->Revive(); }
		for (ARFESpitter* Spitter : Map->Spitters) { Spitter->Revive(); }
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
	if (bNow) { FlushPressedKeys(); }
	else { URFEProfile::Get().SaveConfig(); }
}

bool ARFEPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	const FKey Key = Params.Key;
	const bool bDown = Params.Event == IE_Pressed;
	const bool bPausedNow = IsPaused();
	if (bDown && Key == EKeys::Escape) { SetPaused(!bPausedNow); return true; }
	if (bDown && Key == EKeys::F1) { bShowHelp = !bShowHelp; return true; }
	if (!bPausedNow) { return Super::InputKey(Params); }
	if (bDown || Params.Event == IE_Repeat)
	{
		URFEProfile& P = URFEProfile::Get();
		if (Key == EKeys::Right) { P.LookSensitivity = FMath::Min(5.f, P.LookSensitivity + 0.05f); }
		else if (Key == EKeys::Left) { P.LookSensitivity = FMath::Max(0.05f, P.LookSensitivity - 0.05f); }
		else if (Key == EKeys::PageUp) { P.AimSensitivity = FMath::Min(5.f, P.AimSensitivity + 0.05f); }
		else if (Key == EKeys::PageDown) { P.AimSensitivity = FMath::Max(0.05f, P.AimSensitivity - 0.05f); }
		else if (Key == EKeys::Up) { P.FieldOfView = FMath::Min(115.f, P.FieldOfView + 1.f); }
		else if (Key == EKeys::Down) { P.FieldOfView = FMath::Max(70.f, P.FieldOfView - 1.f); }
	}
	if (bDown)
	{
		URFEProfile& P = URFEProfile::Get();
		if (Key == EKeys::P) { P.bPeekToggle = !P.bPeekToggle; }
		else if (Key == EKeys::I) { P.bInvertLook = !P.bInvertLook; }
		else if (Key == EKeys::M) { P.CameraMotion = P.CameraMotion > 0.75f ? 0.5f : P.CameraMotion > 0.25f ? 0.f : 1.f; }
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
	}
	// Releases still reach the soldier, so nothing sticks after resuming.
	return Params.Event == IE_Released ? Super::InputKey(Params) : true;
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
		const FLinearColor C(0.7f, 0.06f, 0.03f, Soldier->GetHurt() * 0.35f);
		const float E = 70.f * S;
		DrawRect(C, 0, 0, W, E);
		DrawRect(C, 0, H - E, W, E);
		DrawRect(C, 0, E, E, H - E * 2);
		DrawRect(C, W - E, E, E, H - E * 2);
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
	if (Kit.GetKind() == ERFEKit::Tine)
	{
		const bool bLow = Kit.GetMagazine() <= URFETuning::Get().TineMagazine / 4;
		Text(Kit.IsReloading() ? FString(TEXT("RELOADING")) : FString::Printf(TEXT("%d / %d"), Kit.GetMagazine(), Kit.GetReserve()), KX, H - 94.f * S, 34, bLow ? RFEColor::Saffron() : Ink, 1.f, true);
	}
	else if (Kit.GetKind() == ERFEKit::Kiln)
	{
		Text(Kit.IsOverheated() ? FString(TEXT("OVERHEATED")) : FString::Printf(TEXT("HEAT %d"), FMath::RoundToInt32(Kit.GetHeat())), KX, H - 94.f * S, 34, Kit.IsOverheated() ? RFEColor::Coral() : Ink, 1.f, true);
	}
	else
	{
		const ARFESeam* Seam = Kit.GetSeam();
		Text(!Seam ? TEXT("FIND A BREACH") : Seam->GetIntegrity() >= 100.f ? TEXT("SEALED") : Seam->HasPlate() ? *FString::Printf(TEXT("PLATE %.0f s"), Seam->GetPlateLeft()) : TEXT("SEAM OPEN"), KX, H - 94.f * S, 30, Ink, 1.f, true);
	}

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
	}

	const ARFEPlayerController* PC = Cast<ARFEPlayerController>(PlayerOwner);
	if (PC && PC->IsPaused()) { DrawPause(); return; }
	if (PC && PC->bShowHelp)
	{
		static const TCHAR* Lines[] = {
			TEXT("W A S D   Move      Shift   Sprint"), TEXT("Ctrl   Crouch, or slide from a sprint"), TEXT("Space   Vault a low wall"),
			TEXT("V hold   Peek up into the slit"), TEXT("Left mouse   Fire, flame or weld"), TEXT("Right mouse   Aim, vent or brace a plate"),
			TEXT("R   Reload or cool"), TEXT("E   Use, hold at a rack to swap kit"), TEXT("Esc   Pause and settings      F1   Hide this") };
		const float BX = 40.f * S, BY = 40.f * S;
		DrawRect(Shade, BX, BY, 430.f * S, (UE_ARRAY_COUNT(Lines) * 27.f + 24.f) * S);
		for (int32 i = 0; i < UE_ARRAY_COUNT(Lines); ++i) { Text(Lines[i], BX + 16.f * S, BY + (12.f + i * 27.f) * S, 17, Ink); }
	}
}

void ARFEHUD::DrawPause()
{
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const URFEProfile& P = URFEProfile::Get();
	DrawRect(FLinearColor(0.01f, 0.015f, 0.02f, 0.82f), 0, 0, W, H);
	Text(TEXT("PAUSED"), W * 0.5f, H * 0.2f, 46, Ink, 0.5f, true);
	const TPair<FString, FString> Rows[] = {
		{ TEXT("Look sensitivity    Left / Right"), FString::Printf(TEXT("%.2f"), P.LookSensitivity) },
		{ TEXT("Aimed sensitivity    Page Down / Page Up"), FString::Printf(TEXT("%.2f"), P.AimSensitivity) },
		{ TEXT("Field of view    Down / Up"), FString::Printf(TEXT("%.0f"), P.FieldOfView) },
		{ TEXT("Peek    P"), P.bPeekToggle ? TEXT("Toggle") : TEXT("Hold") },
		{ TEXT("Camera motion    M"), FString::Printf(TEXT("%.0f%%"), P.CameraMotion * 100.f) },
		{ TEXT("Invert look    I"), P.bInvertLook ? TEXT("On") : TEXT("Off") } };
	float Y = H * 0.32f;
	for (const TPair<FString, FString>& Row : Rows)
	{
		Text(Row.Key, W * 0.5f - 300.f * S, Y, 21, Ink);
		Text(Row.Value, W * 0.5f + 300.f * S, Y, 21, RFEColor::Saffron(), 1.f, true);
		Y += 40.f * S;
	}
	Text(TEXT("Esc   Resume        Backspace   Restart lane        End   Quit"), W * 0.5f, H * 0.68f, 21, Faint, 0.5f);
}
