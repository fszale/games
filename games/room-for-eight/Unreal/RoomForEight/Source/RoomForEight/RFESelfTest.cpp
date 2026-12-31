#include "RFESelfTest.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFEKit.h"
#include "RFELane.h"
#include "RFEMusic.h"
#include "RFESky.h"
#include "Misc/App.h"
#include "Sound/SoundWave.h"
#include "RFESoldier.h"
#include "RFETargets.h"
#include "RFETuning.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

ARFESelfTest::ARFESelfTest()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

void ARFESelfTest::BeginPlay()
{
	Super::BeginPlay();
	bShots = FParse::Param(FCommandLine::Get(), TEXT("RFEShots"));
	if (FParse::Param(FCommandLine::Get(), TEXT("RFESiegeShots"))) { bShots = true; AddSiegeShots(); }
	else if (bShots) { AddShots(); }
	else
	{
		// -RFEGroup=Movement, Combat or Tools runs one part, so the parts can run side by side.
		FString Group;
		FParse::Value(FCommandLine::Get(), TEXT("RFEGroup="), Group);
		if (Group.IsEmpty() || Group == TEXT("Movement")) { AddMovement(); }
		if (Group.IsEmpty() || Group == TEXT("Combat")) { AddCombat(); }
		if (Group.IsEmpty() || Group == TEXT("Tools")) { AddTools(); }
		if (Group.IsEmpty() || Group == TEXT("Sorties")) { AddSorties(); }
		if (Group.IsEmpty() || Group == TEXT("Arrivals")) { AddArrivals(); }
		// Three scripted fights for the numbers. Slow, so only on request.
		if (Group.IsEmpty() || Group == TEXT("Healing")) { AddHealing(); }
		if (Group.IsEmpty() || Group == TEXT("Music")) { AddMusic(); }
		if (Group.IsEmpty() || Group == TEXT("Sites")) { AddSites(); }
		if (Group.IsEmpty() || Group == TEXT("Squad")) { AddSquad(); }
		if (Group.IsEmpty() || Group == TEXT("Hunters")) { AddHunters(); }
		if (Group.IsEmpty() || Group == TEXT("Weapons")) { AddWeapons(); }
		if (Group.IsEmpty() || Group == TEXT("Feel")) { AddFeel(); }
		if (Group.IsEmpty() || Group == TEXT("Outworks")) { AddOutworks(); }
		if (Group.IsEmpty() || Group == TEXT("Works")) { AddWorks(); }
		if (Group.IsEmpty() || Group == TEXT("Voices")) { AddVoices(); }
		// A whole siege takes six minutes of game time.
		if (Group == TEXT("Night")) { AddNight(); }
		// Needs sound switched on, so only on request.
		if (Group == TEXT("AudioSync")) { AddAudioSync(); }
		if (Group == TEXT("Fights")) { AddFights(); }
		if (Group == TEXT("Frames")) { AddFrames(); }
		if (Group == TEXT("SiegeFrames")) { AddSiegeFrames(); }
	}
}

void ARFESelfTest::Check(const FString& Name, TFunction<EResult(float)> Run, float Limit)
{
	// -RFEOnly=trench keeps the checks with that in their name.
	FString Only;
	if (FParse::Value(FCommandLine::Get(), TEXT("RFEOnly="), Only) && !Name.Contains(Only)) { return; }
	Checks.Add({ Name, MoveTemp(Run), Limit });
}
void ARFESelfTest::Shot(const FString& Name, TFunction<void()> Pose, float Settle)
{
	FString Only;
	if (FParse::Value(FCommandLine::Get(), TEXT("RFEOnly="), Only) && !Name.Contains(Only)) { return; }
	Shots.Add({ Name, MoveTemp(Pose), Settle });
}

void ARFESelfTest::Press(const FKey& Key)
{
	if (Down.Contains(Key)) { return; }
	Down.Add(Key);
	GetWorld()->GetFirstPlayerController()->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
}

void ARFESelfTest::Release(const FKey& Key)
{
	if (!Down.Contains(Key)) { return; }
	Down.Remove(Key);
	GetWorld()->GetFirstPlayerController()->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
}

void ARFESelfTest::ReleaseAll()
{
	for (const FKey& Key : Down.Array()) { Release(Key); }
}

void ARFESelfTest::Look(float Yaw, float Pitch) { Me->GetController()->SetControlRotation(FRotator(Pitch, Yaw, 0)); }
void ARFESelfTest::LookAt(const FVector& Point) { Me->GetController()->SetControlRotation((Point - Me->Eyes->GetComponentLocation()).Rotation()); }
void ARFESelfTest::Place(const FVector& Feet, float Yaw) { Me->ResetAt(FTransform(FRotator(0, Yaw, 0), Feet + FVector(0, 0, 93))); }

bool ARFESelfTest::Follow(const TArray<FVector>& Points)
{
	while (Waypoint < Points.Num() && FVector::Dist2D(Me->Feet(), Points[Waypoint]) < 75.f) { ++Waypoint; }
	if (Waypoint >= Points.Num()) { return true; }
	Look((Points[Waypoint] - Me->Feet()).Rotation().Yaw);
	Press(EKeys::W);
	return false;
}

bool ARFESelfTest::Clear(const FVector& From, const FVector& To) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFETest), false, Me);
	// Muzzles sit inside their own hit volumes, so targets never count as cover.
	for (ARFETarget* Target : TActorRange<ARFETarget>(GetWorld())) { Params.AddIgnoredActor(Target); }
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_RFEWeapon, Params);
}

ARFESelfTest::EResult ARFESelfTest::Expect(bool bOk, const FString& InDetail)
{
	Detail = InDetail;
	return bOk ? EResult::Pass : EResult::Fail;
}

void ARFESelfTest::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Me = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0));
	Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	Map = Game ? Game->GetMap() : nullptr;
	if (!Me || !Map) { return; }
	if (Warmup > 0.f)
	{
		Warmup -= DeltaSeconds;
		for (ARFESpitter* Spitter : Map->Spitters) { Spitter->bScripted = !bShots; }
		return;
	}
	const double Now64 = FPlatformTime::Seconds();
	if (LastFrame > 0.) { FrameTimes.Add(static_cast<float>((Now64 - LastFrame) * 1000.)); }
	LastFrame = Now64;
	if (bShots) { TickShots(DeltaSeconds); return; }
	if (Index >= Checks.Num()) { return; }

	if (bFresh)
	{
		ReleaseAll();
		Game->ResetLane();
		Time = A = B = C = 0.f;
		Waypoint = Phase = 0;
		Mark = FVector::ZeroVector;
		Detail.Reset();
		GetMutableDefault<URFETuning>()->HealDelay = GetDefault<URFETuning>()->HealDelay > 1000.f ? HealDelay : GetDefault<URFETuning>()->HealDelay;
		HealDelay = GetDefault<URFETuning>()->HealDelay;
		bFresh = false;
	}
	else { Time += DeltaSeconds; }

	const FCheck& Now = Checks[Index];
	EResult R = Now.Run(Time);
	if (R == EResult::Running && Time > Now.Limit) { R = Expect(false, FString::Printf(TEXT("timed out in phase %d. %s"), Phase, *Detail)); }
	if (R == EResult::Running) { return; }
	const bool bPass = R == EResult::Pass;
	UE_LOG(LogRFE, Display, TEXT("RFETEST %s | %s | %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Now.Name, *Detail);
	if (bPass) { ++Passed; } else { Failures.Add(Now.Name); }
	bFresh = true;
	if (++Index >= Checks.Num()) { Finish(); }
}

void ARFESelfTest::Finish()
{
	ReleaseAll();
	UE_LOG(LogRFE, Display, TEXT("RFETEST DONE | %d of %d passed | failed: %s"), Passed, Checks.Num(), Failures.IsEmpty() ? TEXT("none") : *FString::Join(Failures, TEXT(", ")));
	if (!FrameTimes.IsEmpty())
	{
		FrameTimes.Sort();
		float Sum = 0.f;
		for (const float F : FrameTimes) { Sum += F; }
		UE_LOG(LogRFE, Display, TEXT("RFETEST FRAMES | %d frames, mean %.2f ms, 99th percentile %.2f ms, worst %.1f ms"), FrameTimes.Num(), Sum / FrameTimes.Num(), FrameTimes[FrameTimes.Num() * 99 / 100], FrameTimes.Last());
	}
	UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
}

// Movement

void ARFESelfTest::AddMovement()
{
	Check(TEXT("Walk speed and quick start"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-600, -900, 0), 180); Press(EKeys::W); }
		if (B == 0.f && Me->SpeedXY() > URFETuning::Get().WalkSpeed * 0.9f) { B = T; }
		if (T < 1.f) { return EResult::Running; }
		const float V = Me->SpeedXY();
		return Expect(FMath::IsNearlyEqual(V, URFETuning::Get().WalkSpeed, 5.f) && B > 0.f && B < 0.25f, FString::Printf(TEXT("%.0f cm/s, 90%% after %.2f s"), V, B));
	});

	Check(TEXT("Mouse axes turn the view"), [this](float T)
	{
		if (T == 0.f) { Look(0, 0); }
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (T < 0.2f)
		{
			A += 1.f;
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX, IE_Axis, 10.f, 1));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseY, IE_Axis, 5.f, 1));
			return EResult::Running;
		}
		const FRotator R = PC->GetControlRotation().GetNormalized();
		const float Sens = URFEProfile::Get().LookSensitivity;
		return Expect(FMath::IsNearlyEqual(R.Yaw / Sens, A * 0.7, 0.75) && FMath::IsNearlyEqual(R.Pitch / Sens, A * 0.35, 0.4), FString::Printf(TEXT("%.0f counts right and %.0f up gave yaw %.1f, pitch %.1f"), A * 10, A * 5, R.Yaw, R.Pitch));
	});

	Check(TEXT("Causeway crossing takes six seconds"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-180, 415, 0), 90); Press(EKeys::LeftShift); Phase = 0; }
		const float X = -180.f;
		Follow({ FVector(X, 0, 0), Map->Bell() + FVector(X, -405, 0) });
		if (Game->GetLastTime(ERFERoute::Causeway) <= 0.f) { return EResult::Running; }
		const float Took = Game->GetLastTime(ERFERoute::Causeway);
		return Expect(FMath::IsNearlyEqual(Took, 6.f, 0.3f), FString::Printf(TEXT("%.2f s"), Took));
	});

	Check(TEXT("Covered trench takes ten seconds"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-360, 380, 0), 135); Press(EKeys::LeftShift); }
		const float D = Map->TrenchSouth;
		Follow({ FVector(-460, -1700, 0), FVector(-D + 60, -1700, 0), FVector(-D, -1600, 0), FVector(-D, 1600, 0), FVector(-D + 60, 1700, 0), FVector(-460, 1700, 0), Map->Bell() + FVector(-340, -340, 0) });
		if (Game->GetLastTime(ERFERoute::Trench) <= 0.f) { return EResult::Running; }
		const float Took = Game->GetLastTime(ERFERoute::Trench);
		return Expect(FMath::IsNearlyEqual(Took, 10.f, 0.4f), FString::Printf(TEXT("%.2f s"), Took));
	});

	Check(TEXT("Trench floor is hidden from the salt fan"), [this](float T)
	{
		if (T == 0.f) { Place(FVector(-Map->TrenchSouth, -900, -240), 90); }
		if (T < 0.4f) { return EResult::Running; }
		int32 Exposed = 0;
		for (int32 i = 0; i < Map->Spitters.Num(); ++i)
		{
			for (float Y = -1600.f; Y <= 1600.f; Y += 80.f)
			{
				if (Clear(Map->Spitters[i]->Muzzle(), FVector(-Map->TrenchSouth, Y, -75))) { ++Exposed; }
			}
		}
		return Expect(Exposed == 0, FString::Printf(TEXT("%d of 123 sight lines open"), Exposed));
	});

	Check(TEXT("Causeway is exposed to the salt fan"), [this](float T)
	{
		int32 Seen = 0, Total = 0;
		for (float Y = -1100.f; Y <= 1100.f; Y += 100.f)
		{
			++Total;
			bool bAny = false;
			for (const ARFESpitter* Spitter : Map->Spitters) { bAny |= Clear(Spitter->Muzzle(), FVector(-180, Y, Map->DeckHeight + 165)); }
			Seen += bAny ? 1 : 0;
		}
		return Expect(Seen > Total * 0.6f, FString::Printf(TEXT("a standing head is visible at %d of %d points"), Seen, Total));
	});

	Check(TEXT("Sprint flows into a slide"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-900, -900, 0), 180); Press(EKeys::W); Press(EKeys::LeftShift); }
		if (Phase == 0 && T > 0.7f) { Press(EKeys::LeftControl); Phase = 1; Mark = Me->Feet(); A = T; }
		if (Phase == 1)
		{
			C = FMath::Max(C, Me->SpeedXY());
			if (Me->IsSliding()) { B = Me->Eyes->GetComponentLocation().Z - Me->Feet().Z; }
			else if (T > A + 0.3f) { Phase = 2; Mark.X = FVector::Dist2D(Me->Feet(), Mark); Mark.Y = T - A; Release(EKeys::LeftShift); Release(EKeys::W); }
		}
		if (Phase < 2) { return EResult::Running; }
		return Expect(C > 760.f && Mark.X > 400.f && Mark.X < 750.f && B < 100.f && Me->bIsCrouched, FString::Printf(TEXT("peak %.0f cm/s, %.1f m in %.2f s, eyes at %.0f cm, still crouched"), C, Mark.X / 100.f, Mark.Y, B));
	});

	Check(TEXT("Crouch key release stands back up"), [this](float T)
	{
		if (T == 0.f) { Press(EKeys::LeftControl); }
		if (T > 0.4f && Phase == 0) { A = Me->Eyes->GetComponentLocation().Z - Me->Feet().Z; Release(EKeys::LeftControl); Phase = 1; }
		if (T < 1.f) { return EResult::Running; }
		B = Me->Eyes->GetComponentLocation().Z - Me->Feet().Z;
		return Expect(FMath::IsNearlyEqual(A, 105.f, 3.f) && FMath::IsNearlyEqual(B, 165.f, 3.f), FString::Printf(TEXT("%.0f then %.0f cm"), A, B));
	});

	Check(TEXT("Sprinting vault clears a broken rib"), [this](float T)
	{
		const FVector Rib = Map->Reed() + FVector(-760, -150, 0);
		if (T == 0.f) { Place(Rib + FVector(420, 0, 0), 180); Press(EKeys::W); Press(EKeys::LeftShift); }
		if (Phase == 0 && Me->Feet().X < Rib.X + 130.f) { Press(EKeys::C); Phase = 1; A = T; }
		if (Phase == 1 && Me->IsVaulting()) { Phase = 2; }
		if (Phase == 2 && !Me->IsVaulting()) { Phase = 3; B = T - A; C = Me->SpeedXY(); Mark = Me->Feet(); }
		if (Phase < 3) { return T > 2.f ? Expect(false, FString::Printf(TEXT("stuck in phase %d at x %.0f"), Phase, Me->Feet().X - Rib.X)) : EResult::Running; }
		return Expect(Mark.X < Rib.X - 20.f && C > 500.f && B < 0.7f, FString::Printf(TEXT("%.2f s, leaves at %.0f cm/s"), B, C));
	});

	Check(TEXT("Vault refuses a bunker wall"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(220, -90, 0), 0); Mark = Me->Feet(); }
		if (T > 0.2f) { Press(EKeys::C); }
		if (Me->IsVaulting()) { return Expect(false, TEXT("vaulted")); }
		return T > 0.6f ? Expect(FVector::Dist(Mark, Me->Feet()) < 5.f, TEXT("stayed put")) : EResult::Running;
	});

	Check(TEXT("Aiming cancels a sprint at once"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-900, -900, 0), 180); Press(EKeys::W); Press(EKeys::LeftShift); }
		if (Phase == 0 && T > 0.6f) { A = Me->IsSprinting() ? 1.f : 0.f; Press(EKeys::RightMouseButton); Phase = 1; B = T; C = 0.f; }
		else if (Phase == 1 && !Me->IsSprinting()) { Phase = 2; C = T - B; }
		if (T < 1.2f) { return EResult::Running; }
		return Expect(A > 0.f && Phase == 2 && C < 0.06f && Me->SpeedXY() < URFETuning::Get().AimSpeed + 5.f, FString::Printf(TEXT("stopped after %.3f s, now %.0f cm/s"), C, Me->SpeedXY()));
	});
	Check(TEXT("Standing jump: right height, no second push in the air"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-600, -900, 0), 180); }
		if (Phase == 0 && T > 0.3f) { Press(EKeys::SpaceBar); Phase = 1; A = Me->Feet().Z; }
		if (Phase >= 1) { B = FMath::Max(B, static_cast<float>(Me->Feet().Z) - A); }
		// Hammer the key all the way up and down.
		if (Phase == 1 && T > 0.36f && Me->IsAirborne()) { if (FMath::Fmod(T, 0.1f) < 0.05f) { Release(EKeys::SpaceBar); } else { Press(EKeys::SpaceBar); } C = T; }
		if (Phase == 1 && T > 0.5f && !Me->IsAirborne()) { Release(EKeys::SpaceBar); Phase = 2; }
		if (T < 1.6f) { return EResult::Running; }
		return Expect(FMath::IsNearlyEqual(B, URFETuning::Get().JumpHeight, 6.f) && C - 0.3f < 0.85f && !Me->IsAirborne(), FString::Printf(TEXT("%.0f cm, %.2f s in the air"), B, C - 0.3f));
	});

	Check(TEXT("Sprinting jump keeps its speed"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-900, -900, 0), 180); Press(EKeys::W); Press(EKeys::LeftShift); }
		if (Phase == 0 && T > 0.7f) { A = Me->SpeedXY(); Press(EKeys::SpaceBar); Phase = 1; B = 10000.f; }
		if (Phase == 1 && T > 0.75f)
		{
			if (Me->IsAirborne()) { B = FMath::Min(B, Me->SpeedXY()); C += 1.f; }
			else { return Expect(C > 5.f && A > 600.f && B > A - 15.f, FString::Printf(TEXT("%.0f before, never below %.0f in the air, %.0f on landing"), A, B, Me->SpeedXY())); }
		}
		return EResult::Running;
	}, 3.f);

	Check(TEXT("Jumping out of a slide keeps the slide's speed"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-900, -900, 0), 180); Press(EKeys::W); Press(EKeys::LeftShift); }
		if (Phase == 0 && T > 0.7f) { Press(EKeys::LeftControl); Phase = 1; }
		if (Phase == 1 && T > 0.9f && Me->IsSliding()) { A = Me->SpeedXY(); Press(EKeys::SpaceBar); Phase = 2; return EResult::Running; }
		if (Phase == 2 && Me->IsAirborne()) { B = FMath::Max(B, Me->SpeedXY()); C = Me->IsSliding() ? 0.f : 1.f; }
		if (T < 1.3f) { return EResult::Running; }
		return Expect(B > A - 40.f && A > 650.f && C == 1.f, FString::Printf(TEXT("%.0f sliding, %.0f airborne"), A, B));
	});

	Check(TEXT("A jump in the trench stops at the lids"), [this](float T)
	{
		if (T == 0.f) { Place(FVector(-Map->TrenchSouth, -850, -Map->DeckHeight), 90); A = -1000.f; }
		if (T > 0.3f) { if (T < 1.6f && FMath::Fmod(T, 0.3f) < 0.15f) { Press(EKeys::SpaceBar); } else { Release(EKeys::SpaceBar); } }
		A = FMath::Max(A, static_cast<float>(Me->Eyes->GetComponentLocation().Z));
		B = FMath::Max(B, static_cast<float>(Me->Feet().Z) + 240.f);
		if (T < 2.4f) { return EResult::Running; }
		return Expect(A < -24.f && B > 15.f && Me->Feet().Z < -230.f, FString::Printf(TEXT("eyes peak %.0f cm under the salt, feet rise %.0f cm"), -A, B));
	});

	Check(TEXT("No jump, peek or vault gets a body through the slit"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(120, -90, 0), 0); Press(EKeys::W); Press(EKeys::LeftShift); }
		const int32 Step = FMath::FloorToInt32(T / 0.2f);
		if (Step % 2) { Press(EKeys::SpaceBar); Press(EKeys::C); Release(EKeys::V); Press(EKeys::LeftControl); }
		else { Release(EKeys::SpaceBar); Release(EKeys::C); Press(EKeys::V); Release(EKeys::LeftControl); }
		A = FMath::Max(A, static_cast<float>(Me->Feet().X));
		B = FMath::Max(B, static_cast<float>(Me->Eyes->GetComponentLocation().X));
		if (T < 5.f) { return EResult::Running; }
		return Expect(A < 240.f && B < 270.f && Me->GetShelter() == -1, FString::Printf(TEXT("5 s of jumping at it: body stopped at x %.0f, eyes at %.0f, wall at 270"), A, B));
	}, 6.f);

	Check(TEXT("Jump and vault stay separate, and both can be rebound"), [this](float T)
	{
		URFEProfile& P = URFEProfile::Get();
		const FVector Rib = Map->Reed() + FVector(-760, -150, 0);
		if (T == 0.f) { Kept = P.Bindings; Place(Rib + FVector(90, 0, 0), 180); }
		if (Phase == 0 && T > 0.3f) { Press(EKeys::SpaceBar); Phase = 1; }
		if (Phase == 1) { A = FMath::Max(A, Me->IsVaulting() ? 1.f : 0.f); B = FMath::Max(B, Me->IsAirborne() ? 1.f : 0.f); }
		if (Phase == 1 && T > 1.3f)
		{
			Release(EKeys::SpaceBar);
			P.Bind(ERFEAction::Vault, EKeys::G);
			P.Bind(ERFEAction::Jump, EKeys::J);
			Me->ApplyBindings();
			// Write the file, forget everything, read it back.
			P.SaveConfig();
			P.Bindings.Empty();
			P.ReloadConfig();
			Me->ApplyBindings();
			C = P.KeyName(ERFEAction::Vault) == TEXT("G") && P.KeyName(ERFEAction::Jump) == TEXT("J") ? 1.f : 0.f;
			Phase = 2;
		}
		if (Phase == 2 && T > 1.6f) { Press(EKeys::C); Press(EKeys::SpaceBar); Mark.X = FMath::Max(Mark.X, Me->IsVaulting() || Me->IsAirborne() ? 1.0 : 0.0); }
		if (Phase == 2 && T > 2.f) { ReleaseAll(); Mark.Y = 0.f; Press(EKeys::G); Phase = 3; }
		if (Phase == 3) { Mark.Y = FMath::Max(Mark.Y, Me->IsVaulting() ? 1.0 : 0.0); }
		if (T < 2.7f) { return EResult::Running; }
		P.Bindings = Kept;
		P.SaveConfig();
		Me->ApplyBindings();
		return Expect(A == 0.f && B == 1.f && C == 1.f && Mark.X == 0.f && Mark.Y == 1.f, FString::Printf(TEXT("Space vaulted %.0f and jumped %.0f, saved %.0f, old keys did %.0f, G vaulted %.0f"), A, B, C, Mark.X, Mark.Y));
	}, 4.f);
}

// Combat

void ARFESelfTest::AddCombat()
{
	Check(TEXT("Slit: sill hides the salt until you peek"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(205, -90, 0), 0); }
		const FVector Out(3000, 0, 0);
		if (Phase == 0 && T > 0.4f)
		{
			const FVector Eye = Me->Eyes->GetComponentLocation();
			A = Clear(Eye, Eye + Out) ? 1.f : 0.f;
			Press(EKeys::V);
			Phase = 1;
		}
		if (T < 1.f) { return EResult::Running; }
		const FVector Eye = Me->Eyes->GetComponentLocation();
		const FVector Muzzle = Me->Kit->MuzzlePoint();
		const bool bLevel = Clear(Eye, Eye + Out);
		const bool bBore = Clear(Eye, Muzzle) && Clear(Muzzle, Muzzle + Out);
		const bool bHigh = Clear(Eye, Eye + FRotator(25, 0, 0).RotateVector(Out));
		const bool bLow = Clear(Eye, Eye + FRotator(-25, 0, 0).RotateVector(Out));
		return Expect(A == 0.f && bLevel && bBore && !bHigh && !bLow, FString::Printf(TEXT("standing sees out %d. Peeking: level %d, muzzle %d, high %d, low %d"), A > 0.f, bLevel, bBore, bHigh, bLow));
	});

	Check(TEXT("Incoming sight lines match the player's view"), [this](float T)
	{
		// The shooter must see the head exactly when the eyes see the shooter.
		if (T == 0.f) { Place(Map->Reed() + FVector(205, -90, 0), 0); }
		const ARFESpitter* Shooter = Map->Spitters[0];
		FVector Aim;
		const bool bIn = Shooter->CanHit(*Me, Aim);
		const bool bOut = Clear(Me->Eyes->GetComponentLocation(), Shooter->Muzzle() + (Me->HeadPoint() - Shooter->Muzzle()).GetSafeNormal() * 80.f);
		if (Phase == 0 && T > 0.4f) { A = bIn; B = bOut; Press(EKeys::V); Phase = 1; }
		if (Phase == 1 && T > 1.f) { C = bIn && bOut ? 1.f : 0.f; Release(EKeys::V); Phase = 2; }
		if (T < 1.6f) { return EResult::Running; }
		return Expect(A == 0.f && B == 0.f && C == 1.f && !bIn && !bOut, FString::Printf(TEXT("behind sill in %.0f out %.0f, peeking both %.0f, ducked in %d out %d"), A, B, C, bIn, bOut));
	});

	Check(TEXT("A real spike wounds a peeking soldier"), [this](float T)
	{
		if (T == 0.f) { StopHealing(); Place(Map->Reed() + FVector(205, -90, 0), 0); Press(EKeys::V); }
		if (Phase == 0 && T > 0.6f)
		{
			FVector Aim;
			if (!Map->Spitters[0]->CanHit(*Me, Aim)) { return Expect(false, TEXT("no line")); }
			Map->Spitters[0]->FireNow(Aim);
			Phase = 1;
		}
		return T < 2.5f ? EResult::Running : Expect(Me->GetHealth() == 100.f - URFETuning::Get().SpikeDamage, FString::Printf(TEXT("health %.0f"), Me->GetHealth()));
	});

	Check(TEXT("The sill stops the same spike when you duck"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(205, -90, 0), 0); Press(EKeys::V); }
		if (Phase == 0 && T > 0.6f)
		{
			FVector Aim;
			if (!Map->Spitters[0]->CanHit(*Me, Aim)) { return Expect(false, TEXT("no line")); }
			Map->Spitters[0]->FireNow(Aim);
			Release(EKeys::V);
			Phase = 1;
		}
		return T < 2.5f ? EResult::Running : Expect(Me->GetHealth() == 100.f, FString::Printf(TEXT("health %.0f, ducked as it fired"), Me->GetHealth()));
	});

	Check(TEXT("Rattler hits what the sight covers through the slit"), [this](float T)
	{
		ARFESkirl* Target = Map->Skirls[1];
		if (T == 0.f) { Place(Map->Reed() + FVector(205, -90, 0), 0); Press(EKeys::V); Press(EKeys::RightMouseButton); }
		LookAt(Target->Center());
		if (Phase == 0 && T > 0.7f) { A = Target->GetHealth(); Press(EKeys::LeftMouseButton); Phase = 1; }
		if (Phase == 1 && Me->Kit->ShotsFired > B) { Release(EKeys::LeftMouseButton); Phase = 2; C = Target->GetHealth(); }
		if (T == 0.f) { B = Me->Kit->ShotsFired; }
		if (Phase < 2) { return EResult::Running; }
		return Expect(FMath::IsNearlyEqual(A - C, URFETuning::Get().RattlerDamage, 0.1f), FString::Printf(TEXT("30 m, %.0f damage"), A - C));
	}, 4.f);

	Check(TEXT("Hinge takes triple damage"), [this](float T)
	{
		ARFESkirl* Target = Map->Skirls[0];
		if (T == 0.f) { Place(Target->GetActorLocation() + FVector(-600, 0, 0), 0); Press(EKeys::RightMouseButton); B = Me->Kit->ShotsFired; }
		LookAt(Target->GetActorLocation() + FVector(-8, 0, 0).RotateAngleAxis(Target->GetActorRotation().Yaw, FVector::UpVector) + FVector(0, 0, 109));
		if (Phase == 0 && T > 0.5f) { A = Target->GetHealth(); Press(EKeys::LeftMouseButton); Phase = 1; }
		if (Phase == 1 && Me->Kit->ShotsFired > B) { Release(EKeys::LeftMouseButton); C = A - Target->GetHealth(); Phase = 2; }
		if (Phase < 2) { return EResult::Running; }
		return Expect(FMath::IsNearlyEqual(C, URFETuning::Get().RattlerDamage * URFETuning::Get().HingeMultiplier, 0.1f), FString::Printf(TEXT("%.0f damage"), C));
	}, 4.f);

	Check(TEXT("Recoil climbs, then settles near the aim point"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-600, -900, 0), 180); Look(180, 5); Press(EKeys::RightMouseButton); }
		if (Phase == 0 && T > 0.4f) { Press(EKeys::LeftMouseButton); Phase = 1; A = T; B = Me->Kit->GetMagazine(); }
		if (Phase == 1 && T > A + 0.7f) { Release(EKeys::LeftMouseButton); Phase = 2; Mark.Y = B - Me->Kit->GetMagazine(); }
		const float Pitch = FRotator::NormalizeAxis(Me->GetControlRotation().Pitch);
		C = FMath::Max(C, Pitch);
		if (T < 2.4f) { return EResult::Running; }
		return Expect(C > 6.f && FMath::Abs(Pitch - 5.f) < 0.4f && Mark.Y >= 7 && Mark.Y <= 9, FString::Printf(TEXT("%.0f rounds in 0.7 s, peak %.1f, back to %.2f from 5.0"), Mark.Y, C, Pitch));
	});

	Check(TEXT("Reload timing and ammunition count"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-600, -900, 0), 180); Press(EKeys::LeftMouseButton); }
		if (Phase == 0 && Me->Kit->GetMagazine() <= 20) { Release(EKeys::LeftMouseButton); A = Me->Kit->GetMagazine(); Phase = 1; }
		else if (Phase == 1) { Press(EKeys::R); Phase = 2; }
		else if (Phase == 2 && Me->Kit->IsReloading()) { B = T; Phase = 3; }
		else if (Phase == 3 && !Me->Kit->IsReloading())
		{
			const int32 Moved = 30 - A;
			return Expect(Me->Kit->GetMagazine() == 30 && Me->Kit->GetReserve() == 150 - Moved && FMath::IsNearlyEqual(T - B, 1.5f, 0.04f),
				FString::Printf(TEXT("%.2f s, %d / %d after firing %d"), T - B, Me->Kit->GetMagazine(), Me->Kit->GetReserve(), Moved));
		}
		return EResult::Running;
	}, 8.f);

	Check(TEXT("Going down returns the player to Reed"), [this](float T)
	{
		if (T == 0.f) { Place(FVector(-180, 0, Map->DeckHeight), 0); }
		if (Phase < 5 && T > 0.3f + Phase * 0.2f) { Me->TakeSpike(URFETuning::Get().SpikeDamage, FVector(4000, 0, 200)); ++Phase; }
		if (Phase == 5 && A == 0.f) { A = Me->IsDown() ? 1.f : -1.f; }
		if (T < 5.f) { return EResult::Running; }
		return Expect(A == 1.f && !Me->IsDown() && Me->GetHealth() == 100.f && FVector::Dist2D(Me->Feet(), Map->Reed()) < 300.f, TEXT("five hits of 22 down a soldier, who returns at full health"));
	});
}

// Scorcher, Patcher, racks, pause

void ARFESelfTest::AddTools()
{
	auto RackSpot = [this](float Y) { return Map->Reed() + FVector(-262, Y, 125); };

	Check(TEXT("Rack exchange takes three seconds"), [this, RackSpot](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-140, -185, 0), 180); }
		LookAt(RackSpot(-185));
		if (Phase == 0 && T > 0.3f) { Press(EKeys::E); Phase = 1; A = T; }
		if (Phase == 1 && Me->Kit->GetKind() == ERFEKit::Scorcher) { return Expect(FMath::IsNearlyEqual(T - A, 3.f, 0.08f), FString::Printf(TEXT("Scorcher after %.2f s"), T - A)); }
		return EResult::Running;
	}, 5.f);

	Check(TEXT("An exchange turns hits away and ends on the next frame"), [this, RackSpot](float T)
	{
		// A: health after a hit during the hold. B: after one just before. C: after one right at the end.
		const FVector From = Map->Reed() + FVector(4000, 0, 200);
		if (T == 0.f) { StopHealing(); Place(Map->Reed() + FVector(-140, -185, 0), 180); }
		LookAt(RackSpot(-185));
		if (Phase == 0 && T > 0.3f) { Me->TakeSpike(10.f, From); B = Me->GetHealth(); Press(EKeys::E); Phase = 1; }
		else if (Phase == 1 && T > 2.f)
		{
			Me->TakeSpike(50.f, From);
			A = Me->GetHealth();
			Mark.X = Me->Kit->GetKind() == ERFEKit::Rattler && Me->IsExchanging() ? 1.f : 0.f;
			Press(EKeys::W);
			Mark.Y = Me->SpeedXY();
			Phase = 2;
		}
		else if (Phase == 2 && Me->Kit->GetKind() == ERFEKit::Scorcher)
		{
			Release(EKeys::W);
			const bool bEnded = !Me->IsExchanging();
			Me->TakeSpike(10.f, From);
			C = Me->GetHealth();
			return Expect(B == 90.f && A == 90.f && C == 80.f && Mark.X == 1.f && Mark.Y < 5.f && bEnded, FString::Printf(TEXT("90 before, %.0f after 50 damage mid-swap, %.0f after 10 on the completing frame"), A, C));
		}
		return EResult::Running;
	}, 6.f);

	Check(TEXT("Letting go or looking away ends the protection"), [this, RackSpot](float T)
	{
		const FVector From = Map->Reed() + FVector(4000, 0, 200);
		if (T == 0.f) { StopHealing(); Place(Map->Reed() + FVector(-140, -185, 0), 180); }
		if (Phase != 3) { LookAt(RackSpot(-185)); }
		if (Phase == 0 && T > 0.3f) { Press(EKeys::E); Phase = 1; }
		if (Phase == 1 && T > 2.f) { A = Me->IsExchanging() ? 1.f : 0.f; Release(EKeys::E); Phase = 2; B = T; return EResult::Running; }
		if (Phase == 2 && T > B + 0.05f)
		{
			Me->TakeSpike(10.f, From);
			C = Me->GetHealth();
			Press(EKeys::E);
			Phase = 4;
			B = T;
		}
		if (Phase == 4 && T > B + 1.f) { Mark.X = Me->IsExchanging() ? 1.f : 0.f; Look(0, 0); Phase = 3; B = T; return EResult::Running; }
		if (Phase == 3)
		{
			Look(0, 0);
			if (T < B + 0.1f) { return EResult::Running; }
			Me->TakeSpike(10.f, From);
			return Expect(A == 1.f && C == 90.f && Mark.X == 1.f && Me->GetHealth() == 80.f && Me->Kit->GetKind() == ERFEKit::Rattler, FString::Printf(TEXT("hit after release left %.0f, hit after looking away left %.0f"), C, Me->GetHealth()));
		}
		return EResult::Running;
	}, 6.f);

	Check(TEXT("No exchange for the same kit, and none in a fallen bunker"), [this, RackSpot](float T)
	{
		const FVector From = Map->Reed() + FVector(4000, 0, 200);
		if (T == 0.f) { StopHealing(); Place(Map->Reed() + FVector(-140, -290, 0), 180); }
		if (Phase == 0)
		{
			LookAt(RackSpot(-290));
			if (T > 0.3f) { Press(EKeys::E); }
			if (T > 0.8f) { Me->TakeSpike(10.f, From); A = Me->GetHealth(); Release(EKeys::E); Place(Map->Reed() + FVector(-140, -185, 0), 180); Phase = 1; B = T; }
			return EResult::Running;
		}
		LookAt(RackSpot(-185));
		if (Phase == 1 && T > B + 0.3f) { Press(EKeys::E); Phase = 2; B = T; }
		// The shelter falls with the hold half done.
		if (Phase == 2 && T > B + 1.5f) { C = Me->IsExchanging() ? 1.f : 0.f; Map->SetWorking(-1, false); Phase = 3; B = T; return EResult::Running; }
		if (Phase == 3 && T > B + 0.03f) { Me->TakeSpike(10.f, From); Mark.X = Me->GetHealth(); Phase = 4; }
		if (Phase == 4 && T > B + 3.5f)
		{
			Map->SetWorking(-1, true);
			return Expect(A == 90.f && C == 1.f && Mark.X == 90.f && Me->Kit->GetKind() == ERFEKit::Rattler, FString::Printf(TEXT("hit at the matching rack left %.0f, hit after the collapse left %.0f, still the Rattler"), A, Mark.X));
		}
		return EResult::Running;
	}, 9.f);

	Check(TEXT("Welding a breach gives no protection"), [this](float T)
	{
		if (T == 0.f) { StopHealing(); Me->Kit->Equip(ERFEKit::Patcher); Place(Map->Reed() + FVector(170, 240, 0), 0); }
		LookAt(Map->Seams[0]->GetActorLocation());
		if (T > 0.5f) { Press(EKeys::LeftMouseButton); }
		if (T < 1.2f) { return EResult::Running; }
		A = Me->Kit->IsWelding() ? 1.f : 0.f;
		Me->TakeSpike(10.f, Map->Reed() + FVector(4000, 0, 200));
		return Expect(A == 1.f && Me->GetHealth() == 90.f, FString::Printf(TEXT("health %.0f"), Me->GetHealth()));
	});

	Check(TEXT("Scorcher burns at 5 m, not at 10 m or through a wall"), [this](float T)
	{
		ARFESkirl* Target = Map->Skirls[0];
		const FVector At = Target->GetActorLocation();
		if (T == 0.f) { Me->Kit->Equip(ERFEKit::Scorcher); Place(At + FVector(-1000, 0, 0), 0); }
		if (Phase == 0) { LookAt(Target->Center()); if (T > 0.5f) { Press(EKeys::LeftMouseButton); } if (T > 1.f) { A = Target->GetHealth(); Phase = 1; Release(EKeys::LeftMouseButton); Me->SetActorLocation(At + FVector(-500, 0, 95)); } }
		else if (Phase == 1 && T > 1.2f) { LookAt(Target->Center()); Press(EKeys::LeftMouseButton); if (T > 1.6f) { B = Target->GetHealth(); Phase = 2; Release(EKeys::LeftMouseButton); } }
		else if (Phase == 2)
		{
			// Behind Reed's north wall, with a runner's stopping point just outside.
			ARFESkirl* Near = Map->Skirls[1];
			Near->SetRoute({ Map->Reed() + FVector(480, 0, 0) });

			Me->SetActorLocation(Map->Reed() + FVector(180, 0, 95));
			LookAt(Near->Center());
			Phase = 3;
		}
		else if (Phase == 3 && T > 2.f)
		{
			LookAt(Map->Skirls[1]->Center());
			Press(EKeys::LeftMouseButton);
			if (T > 2.6f)
			{
				C = Map->Skirls[1]->GetHealth();
				Map->Skirls[1]->SetRoute({ Map->Reed() + FVector(3300, 330, 0) });
				return Expect(A == 90.f && B < 60.f && C == 90.f, FString::Printf(TEXT("health of 90 left: %.0f at 10 m, %.0f at 5 m, %.0f behind the wall"), A, B, C));
			}
		}
		return EResult::Running;
	}, 5.f);

	Check(TEXT("Scorcher overheats, locks, and vents early"), [this](float T)
	{
		if (T == 0.f) { Me->Kit->Equip(ERFEKit::Scorcher); Place(Map->Reed() + FVector(-600, -900, 0), 180); }
		if (Phase == 0 && T > 0.5f) { Press(EKeys::LeftMouseButton); Phase = 1; A = T; }
		if (Phase == 1 && Me->Kit->IsOverheated()) { B = T - A; Phase = 2; A = T; }
		if (Phase == 2 && T > A + 0.5f) { C = Me->Kit->IsBusy() ? 1.f : 0.f; Release(EKeys::LeftMouseButton); Press(EKeys::RightMouseButton); Phase = 3; A = T; }
		if (Phase == 3 && !Me->Kit->IsOverheated())
		{
			return Expect(FMath::IsNearlyEqual(B, 4.55f, 0.3f) && C == 0.f && T - A < 1.5f, FString::Printf(TEXT("%.2f s of flame, locked, vented in %.2f s"), B, T - A));
		}
		return EResult::Running;
	}, 9.f);

	Check(TEXT("Patcher seals the breach at ten points a second"), [this](float T)
	{
		ARFESeam* Seam = Map->Seams[0];
		if (T == 0.f) { Me->Kit->Equip(ERFEKit::Patcher); Place(Map->Reed() + FVector(170, 240, 0), 0); B = Seam->GetIntegrity(); }
		LookAt(Seam->GetActorLocation());
		if (Phase == 0 && T > 0.6f) { Press(EKeys::LeftMouseButton); Press(EKeys::D); Phase = 1; A = T; }
		if (Phase == 1 && T > A + 0.4f && T < A + 0.6f) { C = FMath::Max(C, Me->SpeedXY()); }
		if (Phase == 1 && T > A + 0.6f) { Release(EKeys::D); }
		if (Seam->GetIntegrity() < 100.f) { return EResult::Running; }
		return Expect(FMath::IsNearlyEqual(T - A, (100.f - B) / 10.f, 0.3f) && C < URFETuning::Get().WeldSpeed + 5.f && Me->Kit->GetMagazine() == 30,
			FString::Printf(TEXT("%.0f to 100 in %.2f s, strafing at %.0f cm/s, no weapon fired"), B, T - A, C));
	}, 12.f);

	Check(TEXT("Breach lets spikes in, a plate stops them for ten seconds"), [this](float T)
	{
		ARFESeam* Seam = Map->Seams[0];
		const FVector Inside = Seam->GetActorLocation() + FVector(-120, 0, 0), Outside = Seam->GetActorLocation() + FVector(200, 0, 0);
		if (T == 0.f) { Me->Kit->Equip(ERFEKit::Patcher); Place(Map->Reed() + FVector(150, 240, 0), 0); A = Clear(Outside, Inside); }
		LookAt(Seam->GetActorLocation());
		if (Phase == 0 && T > 0.6f) { Press(EKeys::RightMouseButton); Phase = 1; }
		if (Phase == 1 && Seam->HasPlate()) { B = Clear(Outside, Inside) ? 0.f : 1.f; C = T; Phase = 2; Release(EKeys::RightMouseButton); }
		if (Phase == 2 && !Seam->HasPlate())
		{
			return Expect(A == 1.f && B == 1.f && Clear(Outside, Inside) && FMath::IsNearlyEqual(T - C, 10.f, 0.1f), FString::Printf(TEXT("plate held %.1f s"), T - C));
		}
		return EResult::Running;
	}, 14.f);

	Check(TEXT("Practice shooters stop when the switch is off"), [this](float T)
	{
		if (T == 0.f)
		{
			Place(FVector(-180, 0, Map->DeckHeight), 0);
			for (ARFESpitter* Spitter : Map->Spitters) { Spitter->bScripted = false; }
			Game->SetIncomingFire(false);
		}
		if (Phase == 0 && T > 5.f) { A = Me->GetHealth(); Game->SetIncomingFire(true); Phase = 1; B = T; }
		if (Phase == 1 && Me->GetHealth() < 100.f)
		{
			for (ARFESpitter* Spitter : Map->Spitters) { Spitter->bScripted = true; }
			return Expect(A == 100.f, FString::Printf(TEXT("no hits in 5 s off, first hit %.1f s after switching on"), T - B));
		}
		return EResult::Running;
	}, 14.f);

	Check(TEXT("Pause freezes play and settings save"), [this](float T)
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		URFEProfile& P = URFEProfile::Get();
		auto Tap = [PC](const FKey& Key)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
		};
		if (T == 0.f) { Place(Map->Reed() + FVector(-600, -900, 0), 180); A = P.LookSensitivity; Press(EKeys::W); }
		if (Phase == 0 && T > 0.5f) { Tap(EKeys::Escape); Mark = Me->Feet(); Phase = 1; return EResult::Running; }
		if (Phase == 1)
		{
			B += 1.f;
			if (B < 20.f) { return EResult::Running; }
			C = FVector::Dist(Mark, Me->Feet());
			Cast<ARFEPlayerController>(PC)->Open(ARFEPlayerController::EScreen::Controls);
			Tap(EKeys::Right);
			Tap(EKeys::Escape);
			Tap(EKeys::Escape);
			Phase = 2;
			float Saved = 0.f;
			GConfig->GetFloat(TEXT("/Script/RoomForEight.RFEProfile"), TEXT("LookSensitivity"), Saved, GGameUserSettingsIni);
			const bool bOk = C < 1.f && !PC->IsPaused() && FMath::IsNearlyEqual(Saved, A + 0.05f, 0.001f);
			const FString Note = FString::Printf(TEXT("moved %.1f cm in 20 paused frames, sensitivity %.2f saved as %.2f"), C, A + 0.05f, Saved);
			P.LookSensitivity = A;
			P.SaveConfig();
			return Expect(bOk, Note);
		}
		return EResult::Running;
	});
}

// Ammunition, fuel and the bunker doorway

void ARFESelfTest::AddSorties()
{
	const FVector HatchOut(-420, 0, 0);

	Check(TEXT("The bunker feeds the rifle for more than 180 rounds"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(0, 0, 0), 180); Look(180, 60); Press(EKeys::LeftMouseButton); B = Me->Kit->ShotsFired; C = 1000.f; }
		const int32 Fired = Me->Kit->ShotsFired - static_cast<int32>(B);
		C = FMath::Min(C, static_cast<float>(Me->Kit->GetReserve()));
		if (Me->Kit->IsReloading()) { if (Phase % 2 == 0) { A = T; ++Phase; } }
		else if (Phase % 2 == 1) { Mark.X = T - A; ++Phase; }
		if (Fired < 220) { return EResult::Running; }
		return Expect(C == 150.f && Phase >= 13 && FMath::IsNearlyEqual(Mark.X, 1.5, 0.04), FString::Printf(TEXT("%d rounds in %.0f s with %d reloads of %.2f s, spare never below %.0f"), Fired, T, Phase / 2, Mark.X, C));
	}, 45.f);

	Check(TEXT("An empty magazine reloads with the trigger released"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-600, -900, 0), 180); Press(EKeys::LeftMouseButton); }
		if (Phase == 0 && Me->Kit->GetMagazine() == 0) { Release(EKeys::LeftMouseButton); Phase = 1; A = T; }
		if (Phase == 1 && Me->Kit->GetMagazine() == 30) { return Expect(Me->Kit->GetReserve() == 120 && T - A < 1.75f, FString::Printf(TEXT("full again %.2f s after the last round, %d spare"), T - A, Me->Kit->GetReserve())); }
		return EResult::Running;
	}, 8.f);

	Check(TEXT("A reload started outside finishes on bunker supply"), [this, HatchOut](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + HatchOut, 0); Press(EKeys::LeftMouseButton); Look(180, 0); }
		if (Phase == 0 && Me->Kit->GetMagazine() <= 10) { Release(EKeys::LeftMouseButton); A = Me->Kit->GetMagazine(); Phase = 1; return EResult::Running; }
		if (Phase == 1) { Press(EKeys::R); Phase = 2; return EResult::Running; }
		if (Phase == 2 && Me->Kit->IsReloading()) { B = T; C = Me->Kit->IsSupplied() ? 1.f : 0.f; Look(0, 0); Press(EKeys::W); Phase = 3; }
		if (Phase == 3 && Me->Feet().X > Map->Reed().X - 60.f) { Release(EKeys::W); }
		if (Phase == 3 && !Me->Kit->IsReloading())
		{
			return Expect(C == 0.f && Me->Kit->IsSupplied() && FMath::IsNearlyEqual(T - B, 1.5f, 0.04f) && Me->Kit->GetMagazine() == 30 && Me->Kit->GetReserve() == 150,
				FString::Printf(TEXT("one reload of %.2f s across the door, %.0f to %d loaded, %d spare"), T - B, A, Me->Kit->GetMagazine(), Me->Kit->GetReserve()));
		}
		return EResult::Running;
	}, 8.f);

	Check(TEXT("A reload carried outside is paid from the pouch"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-210, 0, 0), 180); Press(EKeys::LeftMouseButton); }
		if (Phase == 0 && Me->Kit->GetMagazine() <= 10) { Release(EKeys::LeftMouseButton); A = Me->Kit->GetMagazine(); Phase = 1; return EResult::Running; }
		if (Phase == 1) { Press(EKeys::R); Press(EKeys::W); Phase = 2; return EResult::Running; }
		if (Phase == 2 && Me->Kit->IsReloading()) { B = T; Phase = 3; }
		if (Phase == 3 && !Me->Kit->IsReloading())
		{
			return Expect(!Me->Kit->IsSupplied() && Me->Kit->GetMagazine() == 30 && Me->Kit->GetReserve() == 150 - (30 - A) && FMath::IsNearlyEqual(T - B, 1.5f, 0.04f), FString::Printf(TEXT("%.2f s, %d spare after loading %.0f"), T - B, Me->Kit->GetReserve(), 30 - A));
		}
		return EResult::Running;
	}, 8.f);

	Check(TEXT("Outside: 180 rounds, dry, nothing refills, then Bell supplies"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Bell() + FVector(-420, 0, 0), 180); Press(EKeys::LeftMouseButton); B = Me->Kit->ShotsFired; }
		if (Phase == 0 && Me->Kit->IsSpent()) { A = Me->Kit->ShotsFired - B; Release(EKeys::LeftMouseButton); C = T; Phase = 1; }
		if (Phase == 1 && T > C + 0.3f)
		{
			// Neither the trigger, a swap in the field nor new targets bring anything back.
			Press(EKeys::LeftMouseButton);
			Me->Kit->Equip(ERFEKit::Scorcher);
			Me->Kit->Equip(ERFEKit::Rattler);
			for (ARFESkirl* S : Map->Skirls) { S->Restart(); }
			Phase = 2;
		}
		if (Phase == 2 && T > C + 2.5f)
		{
			Release(EKeys::LeftMouseButton);
			Mark.X = Me->Kit->GetMagazine() + Me->Kit->GetReserve() + (Me->Kit->ShotsFired - B - A);
			Look(0, 0);
			Press(EKeys::W);
			Phase = 3;
		}
		if (Phase == 3 && Me->Kit->IsSupplied()) { Mark.Y = T; Phase = 4; }
		if (Phase == 4 && Me->Feet().X > -60.f) { Release(EKeys::W); }
		if (Phase == 4 && Me->Kit->GetMagazine() == 30)
		{
			return Expect(A == 180.f && Mark.X == 0.f && Me->Kit->GetReserve() == 150, FString::Printf(TEXT("%.0f rounds in %.1f s, still empty 2.5 s later, 30 / 150 %.2f s after the door"), A, C, T - Mark.Y));
		}
		return EResult::Running;
	}, 45.f);

	Check(TEXT("Leaving again carries a finite 150"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-200, 0, 0), 180); Press(EKeys::W); }
		if (Phase == 0 && Me->Feet().X < -500.f) { Release(EKeys::W); A = Me->Kit->GetReserve(); Press(EKeys::LeftMouseButton); Phase = 1; }
		if (Phase == 1 && Me->Kit->GetMagazine() <= 15) { Release(EKeys::LeftMouseButton); B = Me->Kit->GetMagazine(); Phase = 2; return EResult::Running; }
		if (Phase == 2) { Press(EKeys::R); Phase = 3; return EResult::Running; }
		if (Phase == 3 && Me->Kit->GetMagazine() == 30) { return Expect(A == 150.f && Me->Kit->GetReserve() == 150 - (30 - B), FString::Printf(TEXT("%d spare after topping up %.0f"), Me->Kit->GetReserve(), 30 - B)); }
		return EResult::Running;
	}, 8.f);

	Check(TEXT("Leaning out of the slit is still inside, the roofline is not"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(232, -90, 0), 0); Press(EKeys::V); }
		if (Phase == 0 && T > 0.8f)
		{
			A = Me->GetShelter();
			B = Me->Kit->MuzzlePoint().X;
			Place(Map->Reed() + FVector(330 + 90, -90, 0), 180);
			Phase = 1;
			C = T;
			return EResult::Running;
		}
		if (T < 1.2f) { return EResult::Running; }
		return Expect(A == -1.f && B > 285.f && Me->GetShelter() == 0, FString::Printf(TEXT("muzzle at x %.0f past the wall: supplied. Muzzle pointing in from outside: not"), B));
	});

	Check(TEXT("Scorcher fuel: finite outside, venting refunds nothing, heat crosses the door"), [this](float T)
	{
		const float Fuel = Me->Kit->GetFuel();
		if (T == 0.f) { Me->Kit->Equip(ERFEKit::Scorcher); Place(Map->Reed() + FVector(-420, 0, 0), 180); }
		if (Phase == 0 && T > 0.5f) { Press(EKeys::LeftMouseButton); Phase = 1; A = T; }
		if (Phase == 1 && T > A + 3.f) { Release(EKeys::LeftMouseButton); Phase = 2; return EResult::Running; }
		if (Phase == 2) { B = Me->Kit->GetFuel(); Press(EKeys::RightMouseButton); Phase = 3; A = T; return EResult::Running; }
		if (Phase == 3 && T > A + 0.15f)
		{
			Release(EKeys::RightMouseButton);
			C = Me->Kit->GetFuel();
			Mark.X = Me->Kit->GetHeat();
			Look(0, 0);
			Press(EKeys::W);
			Phase = 4;
			return EResult::Running;
		}
		if (Phase == 4)
		{
			if (!Me->Kit->IsSupplied()) { Mark.X = Me->Kit->GetHeat(); return EResult::Running; }
			return Expect(FMath::IsNearlyEqual(B, 1.f - 3.f / URFETuning::Get().ScorcherFuelSeconds, 0.01f) && C == B && Fuel == 1.f && FMath::Abs(Mark.X - Me->Kit->GetHeat()) < 3.f && Mark.X > 5.f,
				FString::Printf(TEXT("3 s of flame left %.0f%% fuel, venting left %.0f%%, the door refilled to %.0f%% with heat %.0f before and %.0f after"), B * 100, C * 100, Fuel * 100, Mark.X, Me->Kit->GetHeat()));
		}
		return EResult::Running;
	}, 10.f);

	Check(TEXT("Scorcher runs dry after its fuel, not before"), [this](float T)
	{
		if (T == 0.f) { Me->Kit->Equip(ERFEKit::Scorcher); Place(Map->Reed() + FVector(-600, -900, 0), 180); A = 0.f; }
		if (T < 0.5f) { return EResult::Running; }
		// Two seconds of flame, then vent back to cold.
		if (Me->Kit->IsSpent()) { return Expect(FMath::IsNearlyEqual(A, URFETuning::Get().ScorcherFuelSeconds, 0.6f), FString::Printf(TEXT("%.1f s of flame in total"), A)); }
		if (Phase == 0) { Press(EKeys::LeftMouseButton); if (B > 0.f) { A += T - B; } B = T; if (Me->Kit->GetHeat() > 60.f) { Release(EKeys::LeftMouseButton); Press(EKeys::RightMouseButton); Phase = 1; } }
		else if (Me->Kit->GetHeat() < 5.f) { Release(EKeys::RightMouseButton); Phase = 0; B = 0.f; }
		return EResult::Running;
	}, 70.f);
}

// Getting health back

void ARFESelfTest::AddHealing()
{
	Check(TEXT("Healing: two seconds' wait, slow near critical, then faster"), [this](float T)
	{
		// Fires the whole time. A, B, C: when health passes 50, 75 and 100.
		if (T == 0.f) { Place(Map->Reed() + FVector(0, 0, 0), 180); Me->TakeSpike(75.f, Map->Reed() + FVector(4000, 0, 200)); Look(180, 60); Press(EKeys::LeftMouseButton); }
		const float H = Me->GetHealth();
		if (T > 1.9f && Phase == 0) { Mark.X = H; Phase = 1; }
		if (H >= 50.f && A == 0.f) { A = T; }
		if (H >= 75.f && B == 0.f) { B = T; }
		if (H < 100.f) { return EResult::Running; }
		C = T;
		return Expect(Mark.X == 25.f && FMath::IsNearlyEqual(A, 8.06f, 0.15f) && FMath::IsNearlyEqual(B, 11.81f, 0.15f) && FMath::IsNearlyEqual(C, 14.93f, 0.15f) && Me->Kit->ShotsFired > 0,
			FString::Printf(TEXT("from 25: still %.0f at 1.9 s, 50 at %.1f s, 75 at %.1f s, full at %.1f s, firing throughout"), Mark.X, A, B, C));
	}, 20.f);

	Check(TEXT("Popping in and out heals nothing, nor do the salt and the trench"), [this](float T)
	{
		static const FVector In(0, 0, 0), Out(-600, 0, 0);
		// Moves the body without the fresh health that Place gives.
		auto Put = [this](const FVector& Feet) { Me->SetActorLocation(Feet + FVector(0, 0, 93), false, nullptr, ETeleportType::TeleportPhysics); };
		if (T == 0.f) { Place(Map->Reed() + Out, 180); Me->TakeSpike(50.f, Map->Reed() + FVector(4000, 0, 200)); }
		const int32 Step = FMath::FloorToInt32(T / 1.7f);
		if (Step >= 6)
		{
			if (Phase < 100) { Put(FVector(-Map->TrenchSouth, 0, -Map->DeckHeight)); Phase = 100; A = Me->GetHealth(); }
			return T < 14.f ? EResult::Running : Expect(A == 50.f && Me->GetHealth() == 50.f, FString::Printf(TEXT("%.0f after three visits of 1.7 s, %.0f after the trench"), A, Me->GetHealth()));
		}
		if (Phase != Step + 1) { if (Phase > 0) { Put(Map->Reed() + (Step % 2 ? In : Out)); } Phase = Step + 1; }
		return EResult::Running;
	}, 16.f);

	Check(TEXT("A hit costs health but never stops the healing, and can still kill"), [this](float T)
	{
		const FVector From = Map->Bell() + FVector(4000, 0, 200);
		if (T == 0.f) { Place(Map->Bell(), 0); Me->TakeSpike(60.f, From); Press(EKeys::LeftControl); }
		if (Phase == 0 && T > 4.f) { A = Me->GetHealth(); Me->TakeSpike(22.f, From); B = Me->GetHealth(); Phase = 1; C = T; return EResult::Running; }
		if (Phase == 1 && T > C + 0.5f) { Mark.X = Me->GetHealth(); Me->TakeSpike(60.f, From); Phase = 2; return EResult::Running; }
		if (Phase < 2) { return EResult::Running; }
		return Expect(A > 45.f && B == A - 22.f && Mark.X > B + 1.f && Me->IsDown(), FString::Printf(TEXT("crouched at %.0f, hit to %.0f, %.1f half a second later, then down"), A, B, Mark.X));
	});

	Check(TEXT("A fallen bunker stops healing at once, and a rebuilt one makes you wait again"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed(), 180); Me->TakeSpike(60.f, Map->Reed() + FVector(4000, 0, 200)); }
		if (Phase == 0 && T > 3.f) { Map->SetWorking(-1, false); A = Me->GetHealth(); Phase = 1; }
		if (Phase == 1 && T > 5.f) { B = Me->GetHealth(); Map->SetWorking(-1, true); Phase = 2; }
		if (Phase == 2 && T > 6.9f) { C = Me->GetHealth(); Phase = 3; }
		if (T < 8.f) { return EResult::Running; }
		return Expect(A > 41.f && B == A && C == A && Me->GetHealth() > A + 2.f, FString::Printf(TEXT("%.1f at the collapse, %.1f two seconds later, %.1f before the new wait ends, then %.1f"), A, B, C, Me->GetHealth()));
	}, 10.f);
}

// The score

void ARFESelfTest::AddMusic()
{
	Check(TEXT("Seven loops of one length that never stop when silent"), [this](float T)
	{
		int32 Good = 0;
		for (const TCHAR* Name : { TEXT("Mus_Breath"), TEXT("Mus_Drums"), TEXT("Mus_Pulse"), TEXT("Mus_Voices"), TEXT("Mus_Answer"), TEXT("Mus_March"), TEXT("Mus_Glass") })
		{
			const USoundWave* W = Cast<USoundWave>(ARFEFx::Sound(Name));
			if (W && W->bLooping && W->VirtualizationMode == EVirtualizationMode::PlayWhenSilent && FMath::IsNearlyEqual(W->Duration, 64.f, 0.001f) && W->NumChannels == 2) { ++Good; }
		}
		return Expect(Good == 7 && Map->Music && Map->Music->GetLoaded() == 7, FString::Printf(TEXT("%d of 7, 64 s each"), Good));
	});

	Check(TEXT("The score builds on a bar line, ducks for a hit and settles again"), [this](float T)
	{
		// A: bar position when the mood changed. B: worst wait for it. Mark: levels along the way.
		ARFEMusic& M = *Map->Music;
		const FVector Away = Map->Reed() + FVector(-2600, -300, 0);
		// An empty lane. A runner that happens to reach Bell brings the second group in.
		if (T == 0.f) { Map->SetPractice(false); Place(Away, 180); }
		if (Phase == 0 && T > 12.f) { Mark.X = M.GetMood() == ARFEMusic::EMood::Quiet ? M.GetLevel(ARFEMusic::Drums) : 9.f; Phase = 1; B = T; Press(EKeys::LeftMouseButton); }
		if (Phase == 1 && M.GetMood() != ARFEMusic::EMood::Quiet)
		{
			const double In = FMath::Fmod(M.GetClock(), ARFEMusic::BarSeconds);
			A = static_cast<float>(FMath::Min(In, ARFEMusic::BarSeconds - In));
			B = T - B;
			Phase = 2;
			C = T;
		}
		if (Phase == 2 && T > C + 1.f) { Mark.Y = M.GetLevel(ARFEMusic::Drums) + M.GetLevel(ARFEMusic::Voices) * 10.f; Phase = 3; }
		if (Phase == 3 && T > C + 11.f)
		{
			Mark.Z = M.GetLevel(ARFEMusic::Voices);
			Release(EKeys::LeftMouseButton);
			Me->TakeSpike(1.f, Away + FVector(4000, 0, 0));
			Phase = 4;
			C = T;
		}
		if (Phase == 4 && T > C + 0.2f) { Waypoint = FMath::RoundToInt32(M.GetDuck() * 100.f); Phase = 5; }
		if (Phase == 5 && T > C + 16.f)
		{
			Map->SetPractice(true);
			return Expect(Mark.X == 0.f && A < 0.05f && B <= 2.1f && FMath::IsNearlyEqual(Mark.Y, 1.0, 0.01) && Mark.Z > 0.8 && Mark.Z < 0.9 && Waypoint < 50 && M.GetMood() == ARFEMusic::EMood::Quiet && M.GetLevel(ARFEMusic::Drums) == 0.f && M.GetDuck() > 0.95f,
				FString::Printf(TEXT("drums in %.1f s after the first shot, %.0f ms off the bar. Voices join later at %.2f. A hit drops it to %d%% in 0.2 s. Before %.2f, one second in %.2f, at the end mood %d, drums %.2f, duck %.2f"), B, A * 1000.f, Mark.Z, Waypoint, Mark.X, Mark.Y, static_cast<int32>(M.GetMood()), M.GetLevel(ARFEMusic::Drums), M.GetDuck()));
		}
		return EResult::Running;
	}, 50.f);

	Check(TEXT("Music volume: own slider, works while paused, saves, silent at zero"), [this](float T)
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		ARFEPlayerController* RFE = Cast<ARFEPlayerController>(PC);
		URFEProfile& P = URFEProfile::Get();
		auto Tap = [PC](const FKey& Key)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
		};
		if (T < 0.5f) { return EResult::Running; }
		const float Kept0 = P.MusicVolume;
		const double Clock = Map->Music->GetClock();
		P.MusicVolume = 0.1f;
		Tap(EKeys::Escape);
		RFE->Open(ARFEPlayerController::EScreen::Controls);
		const int32 Row = RFE->Row;
		RFE->Row = ARFEPlayerController::Music;
		Tap(EKeys::Left);
		const float One = P.MusicVolume;
		Tap(EKeys::Left);
		Tap(EKeys::Left);
		const float Out = Map->Music->GetOutput(ARFEMusic::Breath);
		Tap(EKeys::Escape);
		Tap(EKeys::Escape);
		RFE->Row = Row;
		float Saved = -1.f;
		GConfig->GetFloat(TEXT("/Script/RoomForEight.RFEProfile"), TEXT("MusicVolume"), Saved, GGameUserSettingsIni);
		P.MusicVolume = Kept0;
		P.SaveConfig();
		return Expect(FMath::IsNearlyEqual(One, 0.05f, 0.001f) && Out == 0.f && Saved == 0.f && Clock > 0.0, FString::Printf(TEXT("10%% to %.0f%% to off, saved as %.0f"), One * 100.f, Saved));
	});
}

void ARFESelfTest::AddAudioSync()
{
	Check(TEXT("The audio engine keeps all seven loops in step"), [this](float T)
	{
		// Silent at the speakers, playing for real underneath.
		FApp::SetVolumeMultiplier(0.f);
		FApp::SetUnfocusedVolumeMultiplier(0.f);
		if (T > 10.f && T < 40.f)
		{
			float Low = 1.e9f, High = -1.e9f;
			for (int32 i = 0; i < ARFEMusic::Stems; ++i) { const float At = FMath::Frac(Map->Music->GetProgress(i)) * 64.f; Low = FMath::Min(Low, At); High = FMath::Max(High, At); }
			A = FMath::Max(A, High - Low);
			// Reports arrive a buffer at a time, so one frame can catch some loops a buffer ahead. A real offset shows in every frame.
			Mark.X = Phase++ == 0 ? High - Low : FMath::Min(Mark.X, static_cast<double>(High - Low));
			Mark.Y += High - Low < 0.001f ? 1.0 : 0.0;
			B = High;
			C = FMath::Max(C, FMath::Abs(High - static_cast<float>(FMath::Fmod(Map->Music->GetClock(), 64.0))));
		}
		if (T < 40.f) { return EResult::Running; }
		return Expect(B > 20.f && Mark.X < 0.001 && A < 0.03f && C < 0.12f, FString::Printf(TEXT("%.0f s played, loops together in %.1f%% of %d frames, never more than %.1f ms apart, bar clock within %.0f ms of the audio"), B, 100.0 * Mark.Y / FMath::Max(1, Phase), Phase, A * 1000.f, C * 1000.f));
	}, 45.f);
}

// Where the Chorus comes from, and what passes overhead

void ARFESelfTest::AddArrivals()
{
	Check(TEXT("Runners' burrows are hidden from both bunkers and the high road"), [this](float T)
	{
		TArray<FVector> Eyes;
		for (const FVector& Site : { Map->Reed(), Map->Bell() })
		{
			for (float Y = -300.f; Y <= 160.f; Y += 46.f) { for (const float Z : { 165.f, 186.f, 200.f }) { Eyes.Add(Site + FVector(240, Y, Z)); Eyes.Add(Site + FVector(312, Y, Z)); } }
		}
		for (float Y = -1200.f; Y <= 1200.f; Y += 100.f) { Eyes.Add(FVector(-180, Y, Map->DeckHeight + 165)); }
		int32 Seen = 0, Lines = 0;
		FString Where;
		for (const ARFESkirl* S : Map->Skirls)
		{
			if (S->GetPhase() == ARFETarget::EPhase::Active) { continue; }
			const FVector Hole = S->GetBurrow()->GetActorLocation();
			for (const FVector& Eye : Eyes)
			{
				for (const float Z : { 20.f, 90.f, 150.f })
				{
					++Lines;
					if (Clear(Eye, Hole + FVector(0, 0, Z))) { ++Seen; Where = FString::Printf(TEXT("%s sees %s"), *Eye.ToCompactString(), *(Hole + FVector(0, 0, Z)).ToCompactString()); }
				}
			}
		}
		return Expect(Seen == 0 && Lines > 1000, FString::Printf(TEXT("%d of %d sight lines open. %s"), Seen, Lines, *Where));
	});

	Check(TEXT("Ninety seconds of arrivals without a jump, a flicker or a shared entrance"), [this](float T)
	{
		// Mark.X counts bad steps, Mark.Y arrivals, Mark.Z the most plates lifting at once near one moment.
		const float Dt = GetWorld()->GetDeltaSeconds();
		if (T == 0.f) { Place(Map->Reed() + FVector(100, 0, 0), 0); LastAt.Reset(); LastPhase.Reset(); Mark = FVector::ZeroVector; Detail = TEXT("none"); }
		TArray<ARFETarget*> All;
		for (ARFESkirl* S : Map->Skirls) { All.Add(S); }
		for (ARFESpitter* S : Map->Spitters) { All.Add(S); }
		LastAt.SetNum(All.Num());
		LastPhase.SetNum(All.Num());
		int32 Rising = 0;
		for (int32 i = 0; i < All.Num(); ++i)
		{
			const FVector At = All[i]->GetActorLocation();
			const ARFETarget::EPhase P = All[i]->GetPhase();
			Rising += P == ARFETarget::EPhase::Emerging ? 1 : 0;
			if (T > 0.f)
			{
				const ARFETarget::EPhase Was = static_cast<ARFETarget::EPhase>(LastPhase[i]);
				const float Moved = FVector::Dist(At, LastAt[i]);
				// Rising out of the ground tops out near 5 m/s. Running is 7.2 m/s, plus slope.
				const float Allowed = 1400.f * Dt + 3.f;
				if (P != ARFETarget::EPhase::Under && Was != ARFETarget::EPhase::Under && Moved > Allowed) { Mark.X += 1.f; Detail = FString::Printf(TEXT("target %d, phase %d to %d, moved %.0f cm (%.0f up) near %s at %.1f s"), i, LastPhase[i], static_cast<int32>(P), Moved, At.Z - LastAt[i].Z, *At.ToCompactString(), T); UE_LOG(LogRFE, Display, TEXT("RFETEST STEP | %s"), *Detail); }
				if (Was == ARFETarget::EPhase::Under && P == ARFETarget::EPhase::Emerging)
				{
					Mark.Y += 1.f;
					if (All[i]->GetDepth() < 240.f || FVector::Dist2D(At, All[i]->GetBurrow()->GetActorLocation()) > 5.f) { Mark.X += 1.f; Detail = FString::Printf(TEXT("target %d appeared at depth %.0f"), i, All[i]->GetDepth()); }
				}
			}
			LastAt[i] = At;
			LastPhase[i] = static_cast<uint8>(P);
		}
		// Break the standing ones now and then, so they recycle too.
		if (T > 5.f && FMath::Fmod(T, 9.f) < Dt) { for (int32 i = 0; i < 4; ++i) { Map->Skirls[i]->ApplyHit(1000.f, false); } Map->Spitters[1]->ApplyHit(1000.f, false); }
		if (T < 90.f) { return EResult::Running; }
		return Expect(Mark.X == 0.f && Mark.Y > 30.f, FString::Printf(TEXT("%.0f arrivals, %.0f bad steps. Last: %s"), Mark.Y, Mark.X, *Detail));
	}, 95.f);

	Check(TEXT("Dust shows over the ridge before a runner does"), [this](float T)
	{
		// Watched from Reed's slit. A is the first sight of the runner, with its own crest as the entrance.
		if (T == 0.f) { Place(Map->Reed() + FVector(205, -90, 0), 0); Press(EKeys::V); }
		const FVector Eye = Map->Reed() + FVector(312, -90, 196);
		const ARFESkirl* S = Map->Skirls[4];
		if (S->GetPhase() == ARFETarget::EPhase::Active && Clear(Eye, S->GetActorLocation() + FVector(0, 0, 100)))
		{
			const float X = S->GetActorLocation().X;
			return Expect(X > 8300.f && X < 9700.f, FString::Printf(TEXT("first visible %.1f s after the restart at x %.0f, on the crest at 8900"), T, X));
		}
		return EResult::Running;
	}, 14.f);

	Check(TEXT("Tugs and transports: smooth paths that begin and end out of sight"), [this](float T)
	{
		ARFESky* Sky = Map->SkyActor;
		const float Dt = GetWorld()->GetDeltaSeconds();
		if (T == 0.f) { Sky->BeginPass(0); A = Sky->CraftLocation().Size(); B = 0.f; Mark = Sky->CraftLocation(); C = 1.e9f; return EResult::Running; }
		if (Sky->IsPassing())
		{
			const FVector At = Sky->CraftLocation();
			B = FMath::Max(B, static_cast<float>(FVector::Dist(At, Mark)) / Dt);
			C = FMath::Min(C, static_cast<float>(FVector::Dist(At, Map->Reed())));
			Mark = At;
			return EResult::Running;
		}
		if (Phase == 0)
		{
			if (Sky->GetNextPass() < 44.f || Sky->GetNextPass() > 90.f || A < 150000.f || Mark.Size() < 150000.f || C < 15000.f) { return Expect(false, FString::Printf(TEXT("start %.0f m, end %.0f m, nearest %.0f m, next in %.0f s"), A / 100, Mark.Size() / 100, C / 100, Sky->GetNextPass())); }
			Phase = 1;
			Sky->BeginPass(1);
			Mark = Sky->CraftLocation();
			return EResult::Running;
		}
		return Expect(B < 20000.f, FString::Printf(TEXT("two passes. Ends 1.5 km out or more, nearest %.0f m, fastest %.0f m/s, next in %.0f s"), C / 100, B / 100, Sky->GetNextPass()));
	}, 160.f);
}

// Three paced fights for the record. The aim is steady but human: it settles, fires bursts and pauses.

void ARFESelfTest::AddFights()
{
	auto Fight = [this](const FString& Name, const FVector& Stand, float Length)
	{
		Check(Name, [this, Stand, Length](float T)
		{
			URFEKit& K = *Me->Kit;
			if (T == 0.f)
			{
				Place(Stand, 0);
				for (ARFESpitter* S : Map->Spitters) { S->bScripted = false; }
				LastAt.Reset();
				FightShots = K.ShotsFired;
				FightHits = K.ShotsHit;
				FightReloads = 0;
				B = C = 0.f;
				Mark = FVector::ZeroVector;
			}
			if (K.IsReloading() && A == 0.f) { A = T; }
			if (!K.IsReloading() && A > 0.f) { C += T - A; ++FightReloads; A = 0.f; }
			if (Me->IsDown()) { Mark.X = FMath::Max(Mark.X, 1.0); }
			if (Phase == 0)
			{
				Press(EKeys::V);
				ARFETarget* Best = nullptr;
				float Nearest = 9000.f;
				for (TActorIterator<ARFETarget> It(GetWorld()); It; ++It)
				{
					const float D = FVector::Dist(It->Center(), Me->Eyes->GetComponentLocation());
					if (It->IsUp() && It->GetDepth() < 40.f && D < Nearest && Clear(Me->Eyes->GetComponentLocation(), It->Center())) { Best = *It; Nearest = D; }
				}
				if (Best) { LookAt(Best->Center() + FVector(0, 0, 10) + FMath::VRand() * Nearest * 0.006f); }
				const bool bBurst = Best && FMath::Fmod(T, 1.1f) < 0.5f && !Me->IsDown();
				if (bBurst) { Press(EKeys::RightMouseButton); Press(EKeys::LeftMouseButton); } else { Release(EKeys::LeftMouseButton); }
				if (K.IsSpent()) { B = T; ReleaseAll(); Phase = 1; }
				else if (T >= Length) { ReleaseAll(); Phase = 2; }
				if (Phase < 2) { return EResult::Running; }
			}
			if (Phase == 1)
			{
				// Out of rounds: run home the way a player would.
				Press(EKeys::LeftShift);
				const bool bHome = Follow({ Map->Reed() + FVector(460, -650, 0), Map->Reed() + FVector(-480, -600, 0), Map->Reed() + FVector(-440, 0, 0), Map->Reed() + FVector(-120, 0, 0) });
				if (!bHome && !K.IsSupplied()) { return EResult::Running; }
				Phase = 2;
			}
			const FString Dry = B > 0.f ? FString::Printf(TEXT("dry at %.0f s, resupplied %.1f s later"), B, T - B) : FString(TEXT("never dry"));
			for (ARFESpitter* S : Map->Spitters) { S->bScripted = true; }
			return Expect(true, FString::Printf(TEXT("%.0f s, %d shots, %d hits, %d reloads averaging %.2f s, %s, ends %d loaded and %d spare, health %.0f, %s"),
				T, K.ShotsFired - FightShots, K.ShotsHit - FightHits, FightReloads, FightReloads ? C / FightReloads : 0.f, *Dry, K.GetMagazine(), K.GetReserve(), Me->GetHealth(), Mark.X > 0.f ? TEXT("went down") : TEXT("never down")));
		}, 200.f);
	};
	Fight(TEXT("Fight 1, from Reed's slit"), FVector(205, -2340, 0), 75.f);
	Fight(TEXT("Fight 2, sortie to the forward ribs"), FVector(1130, -2370, 0), 120.f);
	Fight(TEXT("Fight 3, on the high road"), FVector(-180, -760, 240), 120.f);
}

// Frame times with and without craft overhead. Needs a rendered run without a fixed frame rate.

void ARFESelfTest::AddFrames()
{
	struct FView { const TCHAR* Name; FVector At; float Yaw, Pitch; bool bPeek; };
	static const FView Views[] = {
		{ TEXT("Reed's slit"), FVector(205, -2340, 0), 0, 0, true },
		{ TEXT("High road, sky and peak"), FVector(-180, -300, 240), 0, 14, false },
		{ TEXT("Bell's cleft"), FVector(450, 2300, 0), 20, 5, false } };
	for (const FView& V : Views)
	{
		for (int32 Traffic = 0; Traffic < 3; ++Traffic)
		{
			const TCHAR* What = Traffic == 0 ? TEXT("empty sky") : Traffic == 1 ? TEXT("tug") : TEXT("two transports");
			Check(FString::Printf(TEXT("%s, %s"), V.Name, What), [this, V, Traffic](float T)
			{
				ARFESky* Sky = Map->SkyActor;
				if (T == 0.f)
				{
					Place(V.At, V.Yaw);
					if (V.bPeek) { Press(EKeys::V); }
					Times.Reset();
					Sky->bTraffic = false;
					if (Traffic) { Sky->BeginPass(Traffic - 1); } else { Sky->EndPass(); }
				}
				Look(V.Yaw, V.Pitch);
				Press(EKeys::LeftMouseButton);
				// Three seconds to settle, then twenty of measuring across the middle of the pass.
				const double Now = FPlatformTime::Seconds();
				if (T > 3.f) { Times.Add(static_cast<float>((Now - LastTick) * 1000.0)); }
				LastTick = Now;
				if (T < 23.f) { return EResult::Running; }
				Times.Sort();
				float Sum = 0.f;
				for (const float F : Times) { Sum += F; }
				Sky->bTraffic = true;
				return Expect(Times.Num() > 100, FString::Printf(TEXT("mean %.2f ms, 95th percentile %.2f, 99th %.2f, worst %.1f, %d frames"), Sum / Times.Num(), Times[Times.Num() * 95 / 100], Times[Times.Num() * 99 / 100], Times.Last(), Times.Num()));
			}, 25.f);
		}
	}
}

// Screenshots

void ARFESelfTest::AddShots()
{
	auto Observer = [this](const FVector& At, const FVector& Target, float Fov)
	{
		ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(At, (Target - At).Rotation());
		Cam->GetCameraComponent()->SetFieldOfView(Fov);
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		GetWorld()->GetFirstPlayerController()->SetViewTarget(Cam);
		GetWorld()->GetFirstPlayerController()->MyHUD->bShowHUD = false;
	};
	auto Own = [this]() { GetWorld()->GetFirstPlayerController()->SetViewTarget(Me); };

	Shot(TEXT("01_slit_ducked"), [this, Own]() { Own(); Place(Map->Reed() + FVector(205, -90, 0), 0); });
	Shot(TEXT("02_slit_peek"), [this]() { Press(EKeys::V); Look(3, -1); }, 1.4f);
	Shot(TEXT("03_slit_firing"), [this]() { Look(4, -1.2f); Press(EKeys::LeftMouseButton); }, 0.35f);
	Shot(TEXT("04_slit_aimed"), [this]() { ReleaseAll(); Press(EKeys::V); Press(EKeys::RightMouseButton); LookAt(Map->Skirls[1]->Center() + FVector(0, 0, 20)); }, 0.8f);
	Shot(TEXT("05_racks"), [this]() { ReleaseAll(); Place(Map->Reed() + FVector(150, -40, 0), 180); }, 0.8f);
	Shot(TEXT("06_kiln"), [this]() { ReleaseAll(); Me->Kit->Equip(ERFEKit::Scorcher); Place(Map->Reed() + FVector(1250, -900, 0), 40); LookAt(Map->Skirls[0]->Center()); Press(EKeys::LeftMouseButton); }, 1.3f);
	Shot(TEXT("07_spindle"), [this]() { ReleaseAll(); Me->Kit->Equip(ERFEKit::Patcher); Place(Map->Reed() + FVector(440, 300, 0), 200); LookAt(Map->Seams[0]->GetActorLocation()); Press(EKeys::LeftMouseButton); }, 2.6f);
	Shot(TEXT("08_causeway"), [this]() { ReleaseAll(); Me->Kit->Equip(ERFEKit::Rattler); Place(FVector(-180, -1100, Map->DeckHeight), 82); }, 1.f);
	Shot(TEXT("09_trench"), [this]() { Place(FVector(-Map->TrenchSouth, -1300, -240), 90); }, 1.f);
	Shot(TEXT("10_bell_bend"), [this]() { Place(Map->Bell() + FVector(420, 100, 0), 48); }, 1.f);
	Shot(TEXT("11_sortie"), [this]() { Place(Map->Reed() + FVector(1130, -120, 0), 0); Press(EKeys::LeftControl); Press(EKeys::V); }, 1.f);
	Shot(TEXT("14_help"), [this]() { ReleaseAll(); Place(Map->Reed() + FVector(-140, -185, 0), 180); LookAt(Map->Reed() + FVector(-262, -185, 125)); Press(EKeys::E); Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())->bShowHelp = true; }, 1.6f);
	Shot(TEXT("15_pause"), [this]() { ReleaseAll(); Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())->SetPaused(true); }, 0.4f);
	Shot(TEXT("16_flyby"), [this]() { ReleaseAll(); Place(FVector(-180, -300, Map->DeckHeight), 0); Look(4, 12); Game->SetIncomingFire(false); Map->SkyActor->BeginPass(1); }, 22.f);
	Shot(TEXT("17_ridge_dust"), [this, Observer]() { Observer(FVector(6200, -2500, 330), FVector(9000, -2750, 260), 60); for (ARFESkirl* S : Map->Skirls) { S->Restart(); } }, 5.1f);
	Shot(TEXT("18_cleft"), [this, Observer]() { Observer(FVector(1900, 3250, 300), FVector(4200, 3500, 110), 60); for (ARFESkirl* S : Map->Skirls) { S->Restart(); } }, 5.4f);
	Shot(TEXT("19_skirl"), [this, Observer]() { const FVector At = Map->Skirls[0]->GetActorLocation(); Observer(At + FVector(-330, 190, 150), At + FVector(20, 0, 85), 50); }, 1.f);
	Shot(TEXT("20_spitter"), [this, Observer]() { const FVector At = Map->Spitters[1]->GetActorLocation(); Observer(At + FVector(-420, 160, 190), At + FVector(0, 0, 160), 50); }, 1.f);
	Shot(TEXT("12_observer"), [this, Observer]() { ReleaseAll(); Observer(FVector(-4300, -600, 3300), FVector(500, 100, 0), 70); }, 1.5f);
	Shot(TEXT("13_reed_front"), [this, Observer]() { Observer(Map->Reed() + FVector(1500, 900, 330), Map->Reed() + FVector(0, 0, 130), 60); }, 1.2f);
}

void ARFESelfTest::TickShots(float DeltaSeconds)
{
	if (Index >= Shots.Num())
	{
		Time += DeltaSeconds;
		if (Time > 1.f) { UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); }
		return;
	}
	if (bFresh)
	{
		if (ARFEPlayerController* PC = Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())) { PC->bShowHelp = false; }
		if (GetWorld()->IsPaused()) { Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())->SetPaused(false); }
		Shots[Index].Pose();
		Time = 0.f;
		bFresh = bTaken = false;
		return;
	}
	Time += DeltaSeconds;
	if (Follow0)
	{
		AActor* Cam = GetWorld()->GetFirstPlayerController()->GetViewTarget();
		const FVector At = Follow0->GetActorLocation(), From = At + Follow0->GetActorRotation().RotateVector(Boom);
		if (Cam != Me) { Cam->SetActorLocationAndRotation(From, (At + FVector(0, 0, FMath::Max(0.0, Boom.Z * 0.55)) - From).Rotation()); }
	}
	if (!bTaken && Time >= Shots[Index].Settle)
	{
		bTaken = true;
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / Shots[Index].Name + TEXT(".png"), true, false);
	}
	else if (bTaken && Time >= Shots[Index].Settle + 0.12f)
	{
		++Index;
		bFresh = true;
		Time = 0.f;
	}
}
