// The squad radio.
#include "RFESelfTest.h"
#include "RoomForEight.h"
#include "RFEGame.h"
#include "RFELane.h"
#include "RFESiege.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFESwarm.h"
#include "RFETrooper.h"
#include "RFEVoices.h"
#include "RFEDrills.h"
#include "Engine/World.h"

void ARFESelfTest::AddVoices()
{
	Check(TEXT("A warning cuts off a joke, and a joke never cuts in"), [this](float T)
	{
		ARFEVoices& V = *Game->GetVoices();
		if (T == 0.f) { Game->StartSiege(); Game->GetSiege()->BeginEmpty(); Game->GetSiege()->Begin(ERFEDifficulty::Easy); V.Hush(); V.Said.Reset(); Place(Map->Reed() + FVector(-60, 0, 0), 0); }
		if (Phase == 0 && T > 0.3f) { V.Hush(); V.Said.Reset(); A = V.Chat(); B = V.Chat(); Phase = 1; C = T; }
		if (Phase == 1 && T > C + 0.4f) { V.Call(TEXT("ReedLow")); Phase = 2; C = T; }
		if (Phase == 2 && T > C + 0.2f)
		{
			const bool bCut = V.Said.Num() == 2 && V.Said[0].bCut && V.Said[0].Rank == 0 && V.Said[1].Rank == 3;
			return Expect(A == 1.f && B == 0.f && bCut && V.Said[1].At - V.Said[0].At < 0.5f, TEXT("joke stopped mid-word, warning on air the same frame, a second joke refused"));
		}
		return EResult::Running;
	}, 4.f);

	Check(TEXT("Nobody repeats a line within two minutes over a whole siege"), [this](float T)
	{
		ARFEVoices& V = *Game->GetVoices();
		if (T == 0.f) { Game->StartSiege(); V.Said.Reset(); Place(Map->Reed() + FVector(-60, 0, 0), 0); A = 0; }
		Me->SetActorTickEnabled(true);
		// Orders and patches on top, more often than anyone would give them.
		if (T > A) { A = T + 7.f; ARFESiege& G = *Game->GetSiege(); if (G.IsOn() && G.Alive() > 0) { for (ARFETrooper* M : G.GetSquad()) { if (M->IsAlive()) { ARFEVoices::Cue(this, FMath::RandBool() ? TEXT("AckReed") : TEXT("Thanks"), M); break; } } } }
		if (T < 170.f && Game->GetSiege()->IsOn()) { return EResult::Running; }
		int32 Twice = 0, Spoken = 0, Jokes = 0, Ows = 0;
		TSet<FString> Different;
		FString Which;
		for (int32 i = 0; i < V.Said.Num(); ++i)
		{
			if (V.Said[i].Rank < 0) { ++Ows; continue; }
			++Spoken;
			Jokes += V.Said[i].Rank == 0;
			Different.Add(V.Said[i].Key);
			for (int32 k = 0; k < i; ++k) { if (V.Said[i].Rank < 3 && V.Said[k].Rank >= 0 && V.Said[k].Key == V.Said[i].Key && V.Said[i].At - V.Said[k].At < 120.f) { ++Twice; Which += TEXT(" ") + V.Said[i].Key + FString::Printf(TEXT(" at %.0f and %.0f"), V.Said[k].At, V.Said[i].At); } }
		}
		// Nobody at the keyboard can lose it before the time is up. The checks after this one need a level that is on.
		if (!Game->GetSiege()->IsOn()) { Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())->Open(ARFEPlayerController::EScreen::None); Game->StartSiege(); }
		return Expect(Twice == 0 && Different.Num() >= 15 && Ows > 0, FString::Printf(TEXT("%d radio lines in %.0f s, %d different, %d of them jokes, %d cries of pain, %d repeats%s"), Spoken, T, Different.Num(), Jokes, Ows, Twice, *Which));
	}, 200.f);

	Check(TEXT("Current jokes stop after their last day, and enough others remain"), [this](float T)
	{
		int32 Dated = 0, Later = 0, Ever = 0, Starts = 0;
		for (const FRFELine& L : ARFEVoices::Lines())
		{
			if (FCString::Strcmp(L.When, TEXT("Banter")) != 0) { continue; }
			Dated += L.Until != 0 && ARFEVoices::InDate(L, 20270101);
			Later += L.Until != 0 && ARFEVoices::InDate(L, 20280101);
			Ever += L.Until == 0;
			Starts += L.Until == 0 && L.Turn == 0;
		}
		return Expect(Dated > 0 && Later == 0 && Starts >= 20, FString::Printf(TEXT("%d dated lines now, none in a year, %d conversations that never expire"), Dated, Starts));
	}, 1.f);

	Check(TEXT("Being hurt is heard, and patched soldiers say thanks"), [this](float T)
	{
		ARFEVoices& V = *Game->GetVoices();
		if (T == 0.f) { Game->GetSiege()->BeginEmpty(); Me->Kit->Equip(ERFEKit::Patcher); V.Hush(); V.Said.Reset(); Place(Map->Reed() + FVector(-600, -900, 0), 0); ARFETrooper* M = Game->GetSiege()->Recruit(ERFEKit::Rattler); M->Appear(Map->Reed() + FVector(-450, -900, 0), ERFEOrder::Hold); M->Give(ERFEOrder::Hold, Map->Reed() + FVector(-450, -900, 0)); M->Hurt(40.f, FVector::ZeroVector); Waypoint = 0; }
		if (Waypoint < 6 && T > 0.5f + Waypoint * 1.5f) { ++Waypoint; Me->TakeSpike(1.f, FVector(4000, 0, 100)); }
		if (Phase == 0 && T > 9.5f) { Look(0, -8); Press(EKeys::LeftMouseButton); Phase = 1; }
		if (T > 14.f)
		{
			Release(EKeys::LeftMouseButton);
			int32 Ows = 0, Thanks = 0;
			for (const ARFEVoices::FSaid& X : V.Said) { Ows += X.Key.StartsWith(TEXT("V_p")); Thanks += X.Key.StartsWith(TEXT("th")); }
			return Expect(Ows >= 2 && Thanks == 1, FString::Printf(TEXT("%d cries from 6 hits, %d thanks"), Ows, Thanks));
		}
		return EResult::Running;
	}, 16.f);

	Check(TEXT("The radio reaches one person by name and a whole group, without stopping the game"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f)
		{
			Waypoint = 0;
			G.BeginEmpty();
			Place(Map->Reed() + FVector(-60, 0, 0), 0);
			for (int32 i = 0; i < 4; ++i) { G.Recruit(ERFEKit::Rattler)->Station(i < 2 ? -1 : 1); }
		}
		if (Phase == 0 && T > 0.3f) { Press(EKeys::Q); Release(EKeys::Q); Phase = 1; }
		if (Phase == 1 && T > 0.5f)
		{
			// The list is Everyone, All at Reed, All at Bell, then names.
			const TArray<ARFESiege::FRadioRow> Rows = G.RadioRows();
			B = Rows.Num();
			A = G.IsRadioOn() && !GetWorld()->IsPaused();
			Press(EKeys::MouseScrollDown);
			Mark.X = G.RadioRow;
			Press(EKeys::Two);
			Release(EKeys::Two);
			Phase = 2;
		}
		if (Phase == 2 && T > 0.8f) { for (const ARFETrooper* M : G.GetSquad()) { C += M->IsAlive() && M->Belongs() == 1; } G.RadioRow = G.RadioRows().IndexOfByPredicate([](const ARFESiege::FRadioRow& R) { return R.Men.Num() == 1; }); Press(EKeys::One); Release(EKeys::One); Phase = 3; }
		if (Phase == 3 && T > 1.1f)
		{
			int32 Home = 0;
			for (const ARFETrooper* M : G.GetSquad()) { Home += M->IsAlive() && M->Belongs() == -1; }
			if (Waypoint == 0) { Waypoint = 1; Press(EKeys::Q); Release(EKeys::Q); return EResult::Running; }
			if (T < 1.4f) { return EResult::Running; }
			return Expect(A == 1.f && B == 8.f && Mark.X == 1.f && C == 4.f && Home == 1 && !G.IsRadioOn(), FString::Printf(TEXT("%.0f rows, wheel moved to %.0f, both from Reed now belong to Bell (%.0f), then one called back (%d)"), B, Mark.X, C, Home));
		}
		return EResult::Running;
	}, 4.f);

	Check(TEXT("Training runs from first to last lesson when each thing is done"), [this](float T)
	{
		ARFEDrills& D = *Game->GetDrills();
		ARFESiege& G = *Game->GetSiege();
		const FVector R = Map->Reed();
		if (T == 0.f) { Game->StartTraining(); A = -1.f; C = 0.f; Waypoint = 0; }
		if (D.GetStep() != A) { A = D.GetStep(); C = T; ++Waypoint; Release(EKeys::V); Release(EKeys::LeftMouseButton); Phase = 0; }
		const float In = T - C;
		auto Tap = [this](const FKey& K) { Press(K); Release(K); };
		auto Clear = [&]() { for (ARFEFoe* F : G.GetFoes()) { if (F->IsUp()) { F->SetDormant(true); } } };
		switch (D.GetStep())
		{
		case ARFEDrills::Move: if (Phase == 0 && In > 0.6f) { Place(R + FVector(205, -90, 0), 0); Phase = 1; } break;
		case ARFEDrills::Peek: if (Phase == 0 && In > 0.3f) { Press(EKeys::V); Phase = 1; } break;
		case ARFEDrills::Shoot: if (In > 2.f) { Clear(); } break;
		case ARFEDrills::Throw: if (Phase == 0) { Place(R + FVector(500, -900, 0), 0); Phase = 1; } if (Phase == 1 && In > 0.6f) { Tap(EKeys::G); Phase = 2; } if (In > 2.f) { Clear(); } break;
		case ARFEDrills::Swap: if (In > 0.6f) { Me->Kit->Equip(ERFEKit::Patcher); } break;
		case ARFEDrills::Weld: if (In > 0.6f) { Map->Site(-1)->Restore(); } break;
		case ARFEDrills::Mend: if (In > 0.6f && Phase == 0) { Place(R + FVector(-470, 60, 0), 180); Phase = 1; } if (Phase == 1 && In > 0.9f) { Look(180, -8); Press(EKeys::LeftMouseButton); Phase = 2; } break;
		case ARFEDrills::Burn: Me->Kit->Equip(ERFEKit::Scorcher); if (In > 1.5f) { Clear(); } break;
		case ARFEDrills::Send: if (Phase == 0) { Place(R + FVector(-900, 60, 0), 0); Phase = 1; } if (Phase == 1 && In > 0.5f) { Look(0, -6); Phase = 2; } else if (Phase == 2) { Tap(EKeys::T); Phase = 3; } else if (Phase == 3) { Tap(EKeys::Two); Phase = 4; } break;
		case ARFEDrills::Radio: if (Phase == 0 && In > 0.4f) { Tap(EKeys::Q); Phase = 1; } else if (Phase == 1) { G.RadioRow = G.RadioRows().IndexOfByPredicate([](const ARFESiege::FRadioRow& R) { return R.Men.Num() == 1; }); Tap(EKeys::One); Phase = 2; } break;
		default: break;
		}
		if (D.IsDone()) { D.End(); return Expect(Waypoint == ARFEDrills::Count + 1, FString::Printf(TEXT("%d lessons in %.0f s"), Waypoint - 1, T)); }
		return T > 50.f ? Expect(false, FString::Printf(TEXT("stuck in lesson %d"), D.GetStep() + 1)) : EResult::Running;
	}, 52.f);
}
