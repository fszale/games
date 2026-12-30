#include "RFESelfTest.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFEKit.h"
#include "RFELane.h"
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
	if (bShots) { AddShots(); }
	else
	{
		// -RFEGroup=Movement, Combat or Tools runs one part, so the parts can run side by side.
		FString Group;
		FParse::Value(FCommandLine::Get(), TEXT("RFEGroup="), Group);
		if (Group.IsEmpty() || Group == TEXT("Movement")) { AddMovement(); }
		if (Group.IsEmpty() || Group == TEXT("Combat")) { AddCombat(); }
		if (Group.IsEmpty() || Group == TEXT("Tools")) { AddTools(); }
	}
}

void ARFESelfTest::Check(const FString& Name, TFunction<EResult(float)> Run, float Limit) { Checks.Add({ Name, MoveTemp(Run), Limit }); }
void ARFESelfTest::Shot(const FString& Name, TFunction<void()> Pose, float Settle) { Shots.Add({ Name, MoveTemp(Pose), Settle }); }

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
		Detail.Reset();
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
		if (Phase == 0 && Me->Feet().X < Rib.X + 130.f) { Press(EKeys::SpaceBar); Phase = 1; A = T; }
		if (Phase == 1 && Me->IsVaulting()) { Phase = 2; }
		if (Phase == 2 && !Me->IsVaulting()) { Phase = 3; B = T - A; C = Me->SpeedXY(); Mark = Me->Feet(); }
		if (Phase < 3) { return T > 2.f ? Expect(false, FString::Printf(TEXT("stuck in phase %d at x %.0f"), Phase, Me->Feet().X - Rib.X)) : EResult::Running; }
		return Expect(Mark.X < Rib.X - 20.f && C > 500.f && B < 0.7f, FString::Printf(TEXT("%.2f s, leaves at %.0f cm/s"), B, C));
	});

	Check(TEXT("Vault refuses a bunker wall"), [this](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(220, -90, 0), 0); Mark = Me->Feet(); }
		if (T > 0.2f) { Press(EKeys::SpaceBar); }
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
		if (T == 0.f) { Place(Map->Reed() + FVector(205, -90, 0), 0); Press(EKeys::V); }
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

	Check(TEXT("Tine hits what the sight covers through the slit"), [this](float T)
	{
		ARFESkirl* Target = Map->Skirls[1];
		if (T == 0.f) { Place(Map->Reed() + FVector(205, -90, 0), 0); Press(EKeys::V); Press(EKeys::RightMouseButton); }
		LookAt(Target->Center());
		if (Phase == 0 && T > 0.7f) { A = Target->GetHealth(); Press(EKeys::LeftMouseButton); Phase = 1; }
		if (Phase == 1 && Me->Kit->ShotsFired > B) { Release(EKeys::LeftMouseButton); Phase = 2; C = Target->GetHealth(); }
		if (T == 0.f) { B = Me->Kit->ShotsFired; }
		if (Phase < 2) { return EResult::Running; }
		return Expect(FMath::IsNearlyEqual(A - C, URFETuning::Get().TineDamage, 0.1f), FString::Printf(TEXT("30 m, %.0f damage"), A - C));
	}, 4.f);

	Check(TEXT("Hinge takes triple damage"), [this](float T)
	{
		ARFESkirl* Target = Map->Skirls[0];
		if (T == 0.f) { Place(Target->GetActorLocation() + FVector(-600, 0, 0), 0); Press(EKeys::RightMouseButton); B = Me->Kit->ShotsFired; }
		LookAt(Target->GetActorLocation() + FVector(-8, 0, 0).RotateAngleAxis(Target->GetActorRotation().Yaw, FVector::UpVector) + FVector(0, 0, 109));
		if (Phase == 0 && T > 0.5f) { A = Target->GetHealth(); Press(EKeys::LeftMouseButton); Phase = 1; }
		if (Phase == 1 && Me->Kit->ShotsFired > B) { Release(EKeys::LeftMouseButton); C = A - Target->GetHealth(); Phase = 2; }
		if (Phase < 2) { return EResult::Running; }
		return Expect(FMath::IsNearlyEqual(C, URFETuning::Get().TineDamage * URFETuning::Get().HingeMultiplier, 0.1f), FString::Printf(TEXT("%.0f damage"), C));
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
			return Expect(Me->Kit->GetMagazine() == 30 && Me->Kit->GetReserve() == 90 - Moved && FMath::IsNearlyEqual(T - B, 1.9f, 0.06f),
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

// Kiln, Spindle, racks, pause

void ARFESelfTest::AddTools()
{
	auto RackSpot = [this](float Y) { return Map->Reed() + FVector(-262, Y, 125); };

	Check(TEXT("Rack exchange takes three seconds"), [this, RackSpot](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-140, -185, 0), 180); }
		LookAt(RackSpot(-185));
		if (Phase == 0 && T > 0.3f) { Press(EKeys::E); Phase = 1; A = T; }
		if (Phase == 1 && Me->Kit->GetKind() == ERFEKit::Kiln) { return Expect(FMath::IsNearlyEqual(T - A, 3.f, 0.08f), FString::Printf(TEXT("Kiln after %.2f s"), T - A)); }
		return EResult::Running;
	}, 5.f);

	Check(TEXT("A hit cancels the exchange and keeps the old kit"), [this, RackSpot](float T)
	{
		if (T == 0.f) { Place(Map->Reed() + FVector(-140, -185, 0), 180); }
		LookAt(RackSpot(-185));
		if (Phase == 0 && T > 0.3f) { Press(EKeys::E); Phase = 1; }
		if (Phase == 1 && T > 2.8f) { Me->TakeSpike(10.f, Map->Reed() + FVector(4000, 0, 200)); Phase = 2; }
		return T < 4.5f ? EResult::Running : Expect(Me->Kit->GetKind() == ERFEKit::Tine && Me->GetInteractAlpha() == 0.f, TEXT("still the Tine with the key held"));
	}, 6.f);

	Check(TEXT("Kiln burns at 5 m, not at 10 m or through a wall"), [this](float T)
	{
		ARFESkirl* Target = Map->Skirls[0];
		const FVector At = Target->GetActorLocation();
		if (T == 0.f) { Me->Kit->Equip(ERFEKit::Kiln); Place(At + FVector(-1000, 0, 0), 0); }
		if (Phase == 0) { LookAt(Target->Center()); if (T > 0.5f) { Press(EKeys::LeftMouseButton); } if (T > 1.f) { A = Target->GetHealth(); Phase = 1; Release(EKeys::LeftMouseButton); Me->SetActorLocation(At + FVector(-500, 0, 95)); } }
		else if (Phase == 1 && T > 1.2f) { LookAt(Target->Center()); Press(EKeys::LeftMouseButton); if (T > 1.6f) { B = Target->GetHealth(); Phase = 2; Release(EKeys::LeftMouseButton); } }
		else if (Phase == 2)
		{
			// Behind Reed's north wall, with a runner's stopping point just outside.
			ARFESkirl* Near = Map->Skirls[1];
			Near->SetRoute({ Map->Reed() + FVector(480, 0, 0) });
			Near->Revive();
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

	Check(TEXT("Kiln overheats, locks, and vents early"), [this](float T)
	{
		if (T == 0.f) { Me->Kit->Equip(ERFEKit::Kiln); Place(Map->Reed() + FVector(-600, -900, 0), 180); }
		if (Phase == 0 && T > 0.5f) { Press(EKeys::LeftMouseButton); Phase = 1; A = T; }
		if (Phase == 1 && Me->Kit->IsOverheated()) { B = T - A; Phase = 2; A = T; }
		if (Phase == 2 && T > A + 0.5f) { C = Me->Kit->IsBusy() ? 1.f : 0.f; Release(EKeys::LeftMouseButton); Press(EKeys::RightMouseButton); Phase = 3; A = T; }
		if (Phase == 3 && !Me->Kit->IsOverheated())
		{
			return Expect(FMath::IsNearlyEqual(B, 4.55f, 0.3f) && C == 0.f && T - A < 1.5f, FString::Printf(TEXT("%.2f s of flame, locked, vented in %.2f s"), B, T - A));
		}
		return EResult::Running;
	}, 9.f);

	Check(TEXT("Spindle seals the breach at ten points a second"), [this](float T)
	{
		ARFESeam* Seam = Map->Seams[0];
		if (T == 0.f) { Me->Kit->Equip(ERFEKit::Spindle); Place(Map->Reed() + FVector(170, 240, 0), 0); B = Seam->GetIntegrity(); }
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
		if (T == 0.f) { Me->Kit->Equip(ERFEKit::Spindle); Place(Map->Reed() + FVector(150, 240, 0), 0); A = Clear(Outside, Inside); }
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
			Tap(EKeys::Right);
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
	Shot(TEXT("06_kiln"), [this]() { ReleaseAll(); Me->Kit->Equip(ERFEKit::Kiln); Place(Map->Reed() + FVector(1250, -900, 0), 40); LookAt(Map->Skirls[0]->Center()); Press(EKeys::LeftMouseButton); }, 1.3f);
	Shot(TEXT("07_spindle"), [this]() { ReleaseAll(); Me->Kit->Equip(ERFEKit::Spindle); Place(Map->Reed() + FVector(440, 300, 0), 200); LookAt(Map->Seams[0]->GetActorLocation()); Press(EKeys::LeftMouseButton); }, 2.6f);
	Shot(TEXT("08_causeway"), [this]() { ReleaseAll(); Me->Kit->Equip(ERFEKit::Tine); Place(FVector(-180, -1100, Map->DeckHeight), 82); }, 1.f);
	Shot(TEXT("09_trench"), [this]() { Place(FVector(-Map->TrenchSouth, -1300, -240), 90); }, 1.f);
	Shot(TEXT("10_bell_bend"), [this]() { Place(Map->Bell() + FVector(420, 100, 0), 48); }, 1.f);
	Shot(TEXT("11_sortie"), [this]() { Place(Map->Reed() + FVector(1130, -120, 0), 0); Press(EKeys::LeftControl); Press(EKeys::V); }, 1.f);
	Shot(TEXT("14_help"), [this]() { ReleaseAll(); Place(Map->Reed() + FVector(-140, -185, 0), 180); LookAt(Map->Reed() + FVector(-262, -185, 125)); Press(EKeys::E); Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())->bShowHelp = true; }, 1.6f);
	Shot(TEXT("15_pause"), [this]() { ReleaseAll(); Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())->SetPaused(true); }, 0.4f);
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
