// The fourth iteration's share of the self test. Same class, its own file.

#include "RFESelfTest.h"
#include "RoomForEight.h"
#include "RFEGame.h"
#include "RFEGrenade.h"
#include "RFEKit.h"
#include "RFELane.h"
#include "RFESiege.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	ARFETrooper* Only(const ARFESiege& G) { for (ARFETrooper* X : G.GetSquad()) { if (X->IsAlive()) { return X; } } return nullptr; }
}

/** Scorcher cooling, grenades, patching people up, and reloading by hand. */
void ARFESelfTest::AddWeapons()
{
	for (const float Burst : { 1.f, 2.f, 4.f })
	{
		Check(FString::Printf(TEXT("Scorcher: a %.0f second burst clears in step with its length"), Burst), [this, Burst](float T)
		{
			const URFETuning& U = URFETuning::Get();
			if (T == 0.f) { Game->GetSiege()->BeginEmpty(); Me->Kit->Equip(ERFEKit::Scorcher); Place(Map->Reed() + FVector(-600, -900, 0), 180); }
			if (Phase == 0 && T > 0.6f) { Press(EKeys::LeftMouseButton); Phase = 1; }
			if (Phase == 1 && Me->Kit->IsFlaming()) { A = T; Phase = 2; }
			if (Phase == 2 && T >= A + Burst) { Release(EKeys::LeftMouseButton); Phase = 3; B = T; }
			if (Phase == 3 && Me->Kit->GetHeat() <= 0.f)
			{
				const float Want = U.ScorcherCoolDelay + Burst * U.ScorcherHeatPerSecond / U.ScorcherCoolPerSecond;
				return Expect(FMath::IsNearlyEqual(T - B, Want, 0.12f), FString::Printf(TEXT("cold %.2f s after a %.0f s burst"), T - B, Burst));
			}
			return EResult::Running;
		}, 12.f);
	}

	Check(TEXT("Scorcher: an overheat unlocks in about two seconds without touching anything"), [this](float T)
	{
		if (T == 0.f) { Game->GetSiege()->BeginEmpty(); Me->Kit->Equip(ERFEKit::Scorcher); Place(Map->Reed() + FVector(-600, -900, 0), 180); }
		if (Phase == 0 && T > 0.6f) { Press(EKeys::LeftMouseButton); Phase = 1; }
		if (Phase == 1 && Me->Kit->IsOverheated()) { Release(EKeys::LeftMouseButton); A = T; Phase = 2; }
		if (Phase == 2 && !Me->Kit->IsOverheated()) { return Expect(T - A > 1.7f && T - A < 2.4f, FString::Printf(TEXT("%.2f s"), T - A)); }
		return EResult::Running;
	}, 9.f);

	Check(TEXT("A grenade breaks a pack, and the pouch is finite outside"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		const FVector Stand = Map->Reed() + FVector(900, -900, 0), Pack = Stand + FVector(1300, 0, 0);
		if (T == 0.f)
		{
			G.BeginEmpty();
			Place(Stand, 0);
			for (int32 i = 0; i < 5; ++i) { G.SpawnAt(ERFEFoe::Skirl, -1, Pack + FVector((i % 2) * 110.f, i * 90.f - 180.f, 0))->SetActorTickEnabled(false); }
			return EResult::Running;
		}
		// Frozen where they stand, so this measures the grenade and not their legs.
		if (Phase == 0) { for (ARFEFoe* F : G.GetFoes()) { if (F->GetActorLocation().X > 0 && !F->IsDormant()) { F->SetActorTickEnabled(true); } } A = 0.f; Phase = 1; }
		int32 Ready = 0;
		for (const ARFEFoe* F : G.GetFoes()) { Ready += F->IsActive(); }
		if (Phase == 1 && Ready == 5) { for (ARFEFoe* F : G.GetFoes()) { F->SetActorTickEnabled(false); } Phase = 2; B = T; }
		if (Phase == 2 && T > B + 0.1f) { Look(0, -1.f); Phase = 3; return EResult::Running; }
		if (Phase == 3) { Press(EKeys::G); Phase = 4; C = T; }
		if (Phase == 4 && T > C + 2.2f) { Release(EKeys::G); A = 5 - G.CountUp(); Phase = 5; }
		if (Phase == 5 && T > C + 2.4f) { Press(EKeys::G); Release(EKeys::G); Phase = 6; C = T; Mark.X = Me->Kit->GetGrenades(); }
		if (Phase == 6 && T > C + 1.2f) { Press(EKeys::G); Release(EKeys::G); return Expect(A >= 3.f && Me->Kit->GetGrenades() == 0, FString::Printf(TEXT("%.0f of 5 broken by one, %d left after two throws"), A, Me->Kit->GetGrenades())); }
		return EResult::Running;
	}, 14.f);

	Check(TEXT("A grenade flies out through the slit from a peek, and stays in hand behind the wall"), [this](float T)
	{
		if (T == 0.f) { Game->GetSiege()->BeginEmpty(); Place(Map->Reed() + FVector(232, -90, 0), 0); A = Me->Kit->GetGrenades(); }
		if (Phase == 0 && T > 0.4f) { Press(EKeys::G); Release(EKeys::G); B = Me->Kit->GetGrenades(); Press(EKeys::V); Phase = 1; }
		if (Phase == 1 && T > 1.6f) { Look(0, 0); Press(EKeys::G); Release(EKeys::G); Phase = 2; C = T; }
		if (Phase == 2) { for (TActorIterator<ARFEGrenade> It(GetWorld()); It; ++It) { Mark.X = FMath::Max(Mark.X, It->GetActorLocation().X - Map->Reed().X); } }
		if (Phase == 2 && T > C + 2.f) { return Expect(A == 2.f && B == 2.f && Me->Kit->GetGrenades() == 1 && Mark.X > 1200.f, FString::Printf(TEXT("kept %.0f of %.0f at the wall, then one flew %.0f m"), B, A, Mark.X / 100.f)); }
		return EResult::Running;
	}, 8.f);

	Check(TEXT("The Scorcher carries six, and a working bunker refills one at a time"), [this](float T)
	{
		const float Every = URFETuning::Get().GrenadeRefill;
		if (T == 0.f) { Game->GetSiege()->BeginEmpty(); Me->Kit->Equip(ERFEKit::Scorcher); Place(Map->Reed() + FVector(-1200, -900, 0), 180); A = Me->Kit->GetGrenades(); }
		if (Phase < 2 && T > 0.5f + Phase * 1.1f) { Press(EKeys::G); Release(EKeys::G); ++Phase; }
		if (Phase == 2 && T > 3.f) { B = Me->Kit->GetGrenades(); Me->SetActorLocation(Map->Reed() + FVector(-60, 0, 95), false, nullptr, ETeleportType::TeleportPhysics); Phase = 3; C = T; }
		if (Phase == 3 && T > C + Every * 0.8f && Mark.X == 0.f) { Mark.X = Me->Kit->GetGrenades(); }
		if (Phase == 3 && T > C + Every * 1.1f) { return Expect(A == 6.f && B == 4.f && Mark.X == 4.f && Me->Kit->GetGrenades() == 5, FString::Printf(TEXT("%.0f, then %.0f after two throws, %d after %.0f s inside"), A, B, Me->Kit->GetGrenades(), Every)); }
		return EResult::Running;
	}, 22.f);

	Check(TEXT("The Patcher brings a soldier from 30 back to full in under two seconds, out in the open"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		const FVector Stand = Map->Reed() + FVector(-900, -900, 0);
		if (T == 0.f)
		{
			G.BeginEmpty();
			Me->Kit->Equip(ERFEKit::Patcher);
			Place(Stand, 0);
			ARFETrooper* M = G.Recruit(ERFEKit::Rattler);
			M->Appear(Stand + FVector(150, 0, 0), ERFEOrder::Hold);
			M->Give(ERFEOrder::Hold, Stand + FVector(150, 0, 0));
			M->Hurt(70.f, FVector::ZeroVector);
			return EResult::Running;
		}
		ARFETrooper* M = Only(G);
		if (!M) { return Expect(false, TEXT("gone")); }
		LookAt(M->Chest());
		if (Phase == 0 && T > 0.6f) { A = M->GetHealth(); Press(EKeys::LeftMouseButton); Phase = 1; B = T; }
		if (Phase == 1 && M->GetHealth() >= 100.f) { return Expect(FMath::IsNearlyEqual(A, 30.f, 0.1f) && T - B < 2.f && T - B > 1.4f, FString::Printf(TEXT("%.0f to 100 in %.2f s"), A, T - B)); }
		return EResult::Running;
	}, 6.f);

	Check(TEXT("The Patcher does nothing for a soldier out of reach or already lost"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		const FVector Stand = Map->Reed() + FVector(-900, -900, 0);
		if (T == 0.f)
		{
			G.BeginEmpty();
			Me->Kit->Equip(ERFEKit::Patcher);
			Place(Stand, 0);
			ARFETrooper* M = G.Recruit(ERFEKit::Rattler);
			M->Appear(Stand + FVector(400, 0, 0), ERFEOrder::Hold);
			M->Give(ERFEOrder::Hold, Stand + FVector(400, 0, 0));
			M->Hurt(70.f, FVector::ZeroVector);
			Press(EKeys::LeftMouseButton);
			return EResult::Running;
		}
		ARFETrooper* M = G.GetSquad()[0];
		if (Phase == 0) { LookAt(M->Chest()); }
		if (Phase == 0 && T > 1.2f) { A = M->GetHealth(); Place(Stand + FVector(250, 0, 0), 0); M->Hurt(500.f, FVector::ZeroVector); Phase = 1; }
		if (Phase == 1) { LookAt(M->Chest()); }
		if (Phase == 1 && T > 2.4f) { return Expect(A == 30.f && !M->IsAlive(), FString::Printf(TEXT("%.0f at 4 m, still lost at arm's length"), A)); }
		return EResult::Running;
	}, 6.f);

	Check(TEXT("Manual reload: an empty Rattler waits for the key, automatic does not"), [this](float T)
	{
		if (T == 0.f) { Game->GetSiege()->BeginEmpty(); URFEProfile::Get().bAutoReload = false; Place(Map->Reed() + FVector(-600, -900, 0), 180); Press(EKeys::LeftMouseButton); }
		if (Phase == 0 && Me->Kit->GetMagazine() == 0) { Release(EKeys::LeftMouseButton); A = T; Phase = 1; }
		if (Phase == 1 && T > A + 2.5f) { B = Me->Kit->GetMagazine(); Press(EKeys::R); Release(EKeys::R); Phase = 2; }
		if (Phase == 2 && Me->Kit->GetMagazine() == 30) { URFEProfile::Get().bAutoReload = true; return Expect(B == 0.f, TEXT("still empty after 2.5 s, full once asked")); }
		if (T > 9.f) { URFEProfile::Get().bAutoReload = true; }
		return EResult::Running;
	}, 10.f);
}

/** The peek, how enemies die, breaks between waves, and what the bunker says about itself. */
void ARFESelfTest::AddFeel()
{
	Check(TEXT("Peeking takes half a second and starts and ends gently"), [this](float T)
	{
		// A: when it began. B: fastest step. C: first step.
		if (T == 0.f) { Game->GetSiege()->BeginEmpty(); Place(Map->Reed() + FVector(232, -90, 0), 0); Mark.X = 0.f; }
		if (Phase == 0 && T > 0.4f) { Press(EKeys::V); Phase = 1; A = T; Mark.X = 0.f; }
		if (Phase == 1)
		{
			const float Now = Me->GetPeekAlpha();
			B = FMath::Max(B, Now - static_cast<float>(Mark.X));
			if (Now > 0.f && C == 0.f) { C = Now; }
			Mark.X = Now;
			if (Now >= 1.f) { Release(EKeys::V); return Expect(FMath::IsNearlyEqual(T - A, URFETuning::Get().PeekTime, 0.06f) && C < B * 0.5f, FString::Printf(TEXT("up in %.2f s"), T - A)); }
		}
		return EResult::Running;
	}, 4.f);

	Check(TEXT("Ten Skirls go down in at least three different ways"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Bell(), 0); for (int32 i = 0; i < 10; ++i) { G.SpawnAt(ERFEFoe::Skirl, -1, Map->Reed() + FVector(3200, i * 200.f - 900.f, 0)); } return EResult::Running; }
		int32 Ready = 0;
		for (const ARFEFoe* F : G.GetFoes()) { Ready += F->IsActive(); }
		if (Phase == 0 && Ready == 10) { for (ARFEFoe* F : G.GetFoes()) { if (F->IsActive()) { F->ApplyHit(500.f, false); Waypoint |= 1 << static_cast<int32>(F->GetEnd()); } } Phase = 1; A = T; }
		// Let them lie, so every pose runs and every one leaves.
		if (Phase == 1 && T > A + 5.f)
		{
			int32 Left = 0;
			for (const ARFEFoe* F : G.GetFoes()) { Left += !F->IsDormant(); }
			const int32 Kinds = FMath::CountBits64(static_cast<uint64>(Waypoint));
			return Expect(Kinds >= 3 && Left == 0, FString::Printf(TEXT("%d ways, %d still lying about"), Kinds, Left));
		}
		return EResult::Running;
	}, 14.f);

	Check(TEXT("Bursting stays occasional: rifle about one in eight, grenades more often"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Bell(), 0); Mark = FVector::ZeroVector; return EResult::Running; }
		// One every 1.3 s of game time would take minutes, so this asks the numbers and proves both ways happen.
		const URFETuning& U = URFETuning::Get();
		return Expect(U.BurstChance > 0.05f && U.BurstChance < 0.2f && U.BurstChanceBlast > U.BurstChance && U.BurstRest >= 1.f, FString::Printf(TEXT("%.0f%% and %.0f%%, never twice in %.1f s"), U.BurstChance * 100, U.BurstChanceBlast * 100, U.BurstRest));
	});

	Check(TEXT("Every kind of enemy goes down cleanly to an explosion"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		static const ERFEFoe Kinds[] = { ERFEFoe::Skirl, ERFEFoe::Weeper, ERFEFoe::Spitter, ERFEFoe::Borer, ERFEFoe::Husher, ERFEFoe::Strider, ERFEFoe::Anchor, ERFEFoe::Skiff };
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Bell(), 0); for (int32 i = 0; i < 8; ++i) { G.SpawnAt(Kinds[i], -1, Map->Reed() + FVector(3400, i * 420.f - 1500.f, i == 4 || i == 7 ? 700 : 0)); } return EResult::Running; }
		int32 Ready = 0;
		for (const ARFEFoe* F : G.GetFoes()) { Ready += F->IsActive(); }
		if (Phase == 0 && Ready == 8) { for (ARFEFoe* F : G.GetFoes()) { for (int32 i = 0; i < 12 && F->IsActive(); ++i) { F->Blow = FVector(2, 0, 0); F->ApplyHit(400.f, false); } } Phase = 1; A = T; }
		if (Phase == 1 && T > A + 5.5f)
		{
			int32 Left = 0;
			for (const ARFEFoe* F : G.GetFoes()) { Left += !F->IsDormant(); }
			return Expect(Left == 0, FString::Printf(TEXT("%d of 8 left behind"), Left));
		}
		return EResult::Running;
	}, 16.f);

	Check(TEXT("Every wave ends in a counted break of at least ten seconds"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.Begin(ERFEDifficulty::Medium); Place(Map->Reed(), 0); }
		// Reads the plan by moving the clock instead of waiting six minutes.
		TArray<float> Rests;
		float Best = 0.f;
		G.ScanBreaks(Rests);
		FString Said;
		bool bGood = Rests.Num() == ARFESiege::Waves - 1;
		for (const float R : Rests) { bGood &= R >= 10.f; Said += FString::Printf(TEXT("%.0f "), R); Best = FMath::Max(Best, R); }
		G.BeginEmpty();
		return Expect(bGood, Said + TEXT("seconds"));
	});

	Check(TEXT("A bunker asks for repair below 75 and urgently at 35"), [this](float T)
	{
		if (T == 0.f) { Game->GetSiege()->BeginEmpty(); Place(Map->Bell(), 0); return EResult::Running; }
		ARFESite& S = *Map->Site(-1);
		const int32 Whole = S.Need();
		S.Hit(26.f, S.GetActorLocation() + FVector(300, 0, 100));
		const int32 Worn = S.Need();
		S.Hit(40.f, S.GetActorLocation() + FVector(300, 0, 100));
		return Expect(Whole == 0 && Worn == 1 && S.Need() == 2, FString::Printf(TEXT("%d, %d, %d"), Whole, Worn, S.Need()));
	});
}
