// The siege cannon and the outpost.
#include "RFESelfTest.h"
#include "RoomForEight.h"
#include "RFEGame.h"
#include "RFELane.h"
#include "RFEOutwork.h"
#include "RFESiege.h"
#include "RFEMonsters.h"
#include "RFEWeather.h"
#include "RFEWorks.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFESwarm.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "Engine/World.h"

void ARFESelfTest::AddOutworks()
{
	Check(TEXT("Shooting never earns the cannon, repairing does"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(500, 900, 0), 0); for (int32 i = 0; i < 3; ++i) { G.SpawnAt(ERFEFoe::Skirl, -1, Map->Reed() + FVector(1500, 850 + i * 60, 0)); } }
		if (Phase == 0 && T > 0.3f) { Look(0, -4); Press(EKeys::LeftMouseButton); Phase = 1; }
		if (Phase == 1 && T > 5.f)
		{
			Release(EKeys::LeftMouseButton);
			A = G.GetCredit();
			B = G.Kills;
			for (ARFEFoe* F : G.GetFoes()) { if (F->IsUp()) { F->SetDormant(true); } }
			Me->Kit->Equip(ERFEKit::Patcher);
			G.CallCannon();
			G.GetCannon()->Remove();
			G.BeginEmpty();
			Me->Kit->Equip(ERFEKit::Patcher);
			// A wounded soldier within reach.
			ARFETrooper* Man = G.Recruit(ERFEKit::Rattler);
			Place(Map->Reed() + FVector(-600, -900, 0), 0);
			Man->Appear(Map->Reed() + FVector(-450, -900, 0), ERFEOrder::Hold);
			Man->Give(ERFEOrder::Hold, Map->Reed() + FVector(-450, -900, 0));
			Man->Hurt(70.f, FVector::ZeroVector);
			Phase = 2;
			C = T;
			return EResult::Running;
		}
		if (Phase == 2 && T > C + 0.4f) { Look(0, -8); Press(EKeys::LeftMouseButton); Phase = 3; }
		if (Phase == 3 && T > C + 3.f) { Release(EKeys::LeftMouseButton); return Expect(A == 0.f && G.GetCredit() > 0.5f, FString::Printf(TEXT("%.1f after 4.7 s of shooting, %.1f after patching one soldier"), A, G.GetCredit())); }
		return EResult::Running;
	}, 12.f);

	Check(TEXT("The airship waits for the third wave however early the bar fills"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(-60, 0, 0), 0); G.Credit(500.f); G.SetClock(120.f); }
		if (Phase == 0 && T > 1.f) { A = G.IsCannonCalled(); G.SetClock(URFETuning::Get().CannonFrom + 1.f); Phase = 1; }
		if (Phase == 1 && T > 1.5f) { return Expect(A == 0.f && G.IsCannonCalled(), TEXT("full bar at 2:00 did nothing, with the swarm the airship set off")); }
		return EResult::Running;
	}, 4.f);

	Check(TEXT("The cannon lands beside the bunker, plants itself and opens fire"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		const ARFECannon& Gun = *G.GetCannon();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(-60, 0, 0), 0); G.CallCannon(); }
		if (Phase == 0 && Gun.GetStage() == ARFECannon::EStage::Ready) { A = T; Phase = 1; for (int32 i = 0; i < 20; ++i) { G.SpawnAt(ERFEFoe::Skirl, -1, Map->Reed() + FVector(4200 + (i % 5) * 90, -900 + (i / 5) * 90, 0)); } }
		if (Phase == 1) { for (ARFEFoe* F : G.GetFoes()) { if (F->IsActive()) { F->SetActorTickEnabled(false); } } B = FMath::Max(B, static_cast<float>(G.CountUp())); }
		if (Phase == 1 && Gun.Shots == 1 && Gun.LastReached > 0)
		{
			const float Off = FVector::Dist2D(Gun.GetActorLocation(), Map->Reed());
			for (ARFEFoe* F : G.GetFoes()) { F->SetActorTickEnabled(true); }
			return Expect(A < 13.f && Off < 1200.f && Gun.LastReached >= 5 && Gun.LastReached <= 10, FString::Printf(TEXT("firing position after %.1f s, %.0f m from Reed. First shell broke %d of %.0f"), A, Off / 100.f, Gun.LastReached, B));
		}
		return EResult::Running;
	}, 30.f);

	Check(TEXT("The cannon wears as it fires, stops at nothing and comes back with a Patcher"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFECannon& Gun = *G.GetCannon();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(-60, 0, 0), 0); G.CallCannon(); }
		if (Phase == 0 && Gun.GetStage() == ARFECannon::EStage::Ready)
		{
			Gun.Hit(1000.f, Gun.GetActorLocation());
			A = Gun.GetHealth();
			Me->Kit->Equip(ERFEKit::Patcher);
			Place(Gun.GetActorLocation() + FVector(-240, 0, 0), 0);
			G.SpawnAt(ERFEFoe::Husher, -1, Map->Reed() + FVector(5000, -900, 0));
			Phase = 1;
			C = T;
		}
		if (Phase == 1 && T > C + 0.5f) { B = Gun.Shots; Look(0, -14); Press(EKeys::LeftMouseButton); Phase = 2; C = T; }
		if (Phase == 2 && T > C + 4.f) { Release(EKeys::LeftMouseButton); return Expect(A == 0.f && B == 0.f && Gun.GetHealth() > 30.f && G.GetCredit() > 0.f, FString::Printf(TEXT("silent at 0, %.0f after 4 s of work"), Gun.GetHealth())); }
		return EResult::Running;
	}, 22.f);

	Check(TEXT("Enemies nearby go for the cannon"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFECannon& Gun = *G.GetCannon();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(-60, 0, 0), 0); G.CallCannon(); }
		if (Phase == 0 && Gun.GetStage() == ARFECannon::EStage::Ready) { for (int32 i = 0; i < 10; ++i) { G.SpawnAt(ERFEFoe::Skirl, -1, Gun.GetActorLocation() + FVector(1500, i * 80 - 400, 0)); } Phase = 1; C = T; }
		if (Phase == 1) { B = FMath::Max(B, static_cast<float>(G.Raiding(&Gun))); }
		if (Phase == 1 && T > C + 11.f)
		{
			const float Own = Gun.Shots * URFETuning::Get().CannonWear;
			return Expect(B >= 1.f && B <= URFETuning::Get().MaxRaiders && Gun.GetHealth() < 100.f - Own - 1.f, FString::Printf(TEXT("%.0f of 10 went for it and left it at %.0f, %.0f of that its own wear"), B, Gun.GetHealth(), Own));
		}
		return EResult::Running;
	}, 32.f);

	Check(TEXT("Fifteen seconds of Patcher work raise an outpost that supplies and heals"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFEOutpost& P = *G.GetPlots()[0];
		if (T == 0.f)
		{
			G.BeginEmpty();
			Me->Kit->Equip(ERFEKit::Patcher);
			Place(P.GetActorLocation() + FVector(-330, 0, 0), 0);
			A = P.CanWeld(*Me);
			G.AllowOutpost();
		}
		if (Phase == 0 && T > 0.4f) { Look(0, -20); Press(EKeys::LeftMouseButton); Phase = 1; C = T; }
		if (Phase == 1 && P.IsStanding()) { B = T - C; Release(EKeys::LeftMouseButton); Place(P.PostAt(0), 0); Me->TakeSpike(50.f, FVector(5000, 0, 100)); Phase = 2; C = T; }
		if (Phase == 2 && T > C + 0.3f && Mark.X == 0.f) { Mark.X = Me->IsSupplied() ? 1.f : -1.f; Mark.Y = Me->GetHealth(); }
		if (Phase == 2 && T > C + 6.f)
		{
			bool bOthers = false;
			for (const ARFEOutpost* O : G.GetPlots()) { bOthers |= O->IsFree(); }
			return Expect(A == 0.f && FMath::IsNearlyEqual(B, 15.f, 0.6f) && Mark.X > 0.f && Me->GetHealth() > Mark.Y + 5.f && bOthers, FString::Printf(TEXT("built in %.1f s, supplied, health %.0f to %.0f, a second one allowed"), B, Mark.Y, Me->GetHealth()));
		}
		return EResult::Running;
	}, 26.f);

	Check(TEXT("Four soldiers can be sent to the outpost, a fifth is turned away, and they come home"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFEOutpost& P = *G.GetPlots()[2];
		if (T == 0.f)
		{
			G.BeginEmpty();
			Place(Map->Reed() + FVector(-60, 0, 0), 0);
			G.AllowOutpost();
			P.Raise();
			for (int32 i = 0; i < 5; ++i)
			{
				ARFETrooper* M = G.Recruit(ERFEKit::Rattler);
				M->Appear(P.Rear() + FVector(-700, i * 120 - 240, 0), ERFEOrder::Reed);
				G.SelectThis(M);
				G.Order(ERFEOrder::Outpost);
				A += M->GetOrder() == ERFEOrder::Outpost;
			}
		}
		int32 In = 0, Home = 0;
		for (const ARFETrooper* M : G.GetSquad()) { In += M->IsAlive() && M->IsManning() && P.Holds(M->Feet()); Home += M->IsAlive() && M->IsInside(M->Belongs()) && M->Belongs() != 0; }
		if (Phase == 0 && T > 36.f) { FString Where; for (const ARFETrooper* M : G.GetSquad()) { if (M->IsAlive()) { Where += FString::Printf(TEXT("%s order %d manning %d at %.0f %.0f %.0f. "), *M->Called(), static_cast<int32>(M->GetOrder()), M->IsManning(), M->Feet().X, M->Feet().Y, M->Feet().Z); } } return Expect(false, Where); }
		if (Phase == 0 && In == 4) { B = T; Phase = 1; C = T; }
		if (Phase == 1 && T > C + 1.f) { G.SelectThis(nullptr); for (ARFETrooper* M : G.GetSquad()) { if (M->IsAlive() && M->IsManning()) { M->Give(ERFEOrder::Bell); } } Phase = 2; C = T; }
		if (Phase == 2 && Home >= 5) { return Expect(A == 4.f, FString::Printf(TEXT("%.0f accepted, all in place after %.1f s, back in the bunkers %.1f s later"), A, B, T - C)); }
		return EResult::Running;
	}, 40.f);

	Check(TEXT("The outpost can be lost, and its rubble keeps the spot for a minute"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFEOutpost& P = *G.GetPlots()[0];
		if (T == 0.f)
		{
			G.BeginEmpty();
			Place(Map->Reed() + FVector(-60, 0, 0), 0);
			G.AllowOutpost();
			P.Raise();
			A = Map->Ways().IsOpen(P.GetActorLocation());
			for (int32 i = 0; i < 6; ++i) { G.SpawnAt(ERFEFoe::Skirl, -1, P.GetActorLocation() + FVector(1300, i * 90 - 220, 0)); }
		}
		if (Phase == 0 && T > 8.f) { B = P.GetHealth(); P.Hit(1000.f, P.GetActorLocation()); for (ARFEFoe* F : G.GetFoes()) { if (F->IsUp()) { F->SetDormant(true); } } Phase = 1; }
		if (Phase == 1 && T > 9.f)
		{
			const FString Why = P.Refuse();
			return Expect(A == 0.f && B < 60.f && !P.IsStanding() && !P.IsFree() && !Why.IsEmpty() && G.GetPlots()[1]->IsFree() && Map->Ways().IsOpen(P.GetActorLocation()), FString::Printf(TEXT("clawed from 60 to %.0f, then lost. The spot says: %s. Another spot is free"), B, *Why));
		}
		return EResult::Running;
	}, 14.f);

	Check(TEXT("An outpost does not save the night when both bunkers are down"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(-900, 0, 0), 0); G.AllowOutpost(); G.GetPlots()[2]->Raise(); for (const int32 Side : { -1, 1 }) { Map->Site(Side)->Hit(10000.f, Map->Center(Side)); Map->Site(Side)->Hit(10000.f, Map->Center(Side)); } }
		if (T > 2.f) { return Expect(G.GetFallen() > 1.f && G.GetOutpost(), FString::Printf(TEXT("losing clock at %.1f s with the outpost up"), G.GetFallen())); }
		return EResult::Running;
	}, 5.f);
}
