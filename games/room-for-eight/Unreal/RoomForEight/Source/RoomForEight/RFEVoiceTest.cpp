// The squad radio.
#include "RFESelfTest.h"
#include "RoomForEight.h"
#include "RFEGame.h"
#include "RFELane.h"
#include "RFESiege.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFETrooper.h"
#include "RFEVoices.h"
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
		for (int32 i = 0; i < V.Said.Num(); ++i)
		{
			if (V.Said[i].Rank < 0) { ++Ows; continue; }
			++Spoken;
			Jokes += V.Said[i].Rank == 0;
			Different.Add(V.Said[i].Key);
			for (int32 k = 0; k < i; ++k) { if (V.Said[i].Rank < 3 && V.Said[k].Rank >= 0 && V.Said[k].Key == V.Said[i].Key && V.Said[i].At - V.Said[k].At < 120.f) { ++Twice; } }
		}
		return Expect(Twice == 0 && Different.Num() >= 15 && Ows > 0, FString::Printf(TEXT("%d radio lines in %.0f s, %d different, %d of them jokes, %d cries of pain, %d repeats"), Spoken, T, Different.Num(), Jokes, Ows, Twice));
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
}
