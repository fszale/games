// Machine gun, turrets, dropship, mast, nest, flares, weather and the new kinds.
#include "RFESelfTest.h"
#include "RoomForEight.h"
#include "RFEGame.h"
#include "RFELane.h"
#include "RFEMonsters.h"
#include "RFEOutwork.h"
#include "RFESiege.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFESwarm.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "RFEWeather.h"
#include "RFEWorks.h"
#include "Engine/World.h"

void ARFESelfTest::AddWorks()
{
	Check(TEXT("The outpost gun: short bursts keep the belt full, an empty belt takes far longer"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFEOutpost& P = *G.GetPlots()[0];
		const URFETuning& Tune = URFETuning::Get();
		if (T == 0.f) { G.BeginEmpty(); G.AllowOutpost(); P.Raise(); Place(P.PostAt(0), 0); }
		if (Phase == 0 && T > 0.3f) { Me->Mount(P.GetGun()); Look(0, 0); Phase = 1; C = T; }
		// Four rounds, let go, wait for them to come back.
		if (Phase == 1 && T > C + 0.3f) { Press(EKeys::LeftMouseButton); Phase = 2; C = T; }
		if (Phase == 2 && T > C + 0.28f) { Release(EKeys::LeftMouseButton); B = P.GetGun()->GetRounds(); Phase = 3; C = T; }
		if (Phase == 3 && P.GetGun()->GetRounds() >= Tune.MountBelt) { A = (T - C) / FMath::Max(1.f, Tune.MountBelt - B); Press(EKeys::LeftMouseButton); Phase = 4; C = T; }
		if (Phase == 4 && P.GetGun()->IsDry()) { Mark.X = T - C; Release(EKeys::LeftMouseButton); Phase = 5; C = T; }
		if (Phase == 5 && Mark.Y == 0.f && !P.GetGun()->IsDry()) { Mark.Y = T - C; }
		if (Phase == 5 && P.GetGun()->GetRounds() >= Tune.MountBelt)
		{
			const float Full = T - C;
			const bool bOn = Me->GetMount() != nullptr;
			Me->Mount(nullptr);
			return Expect(bOn && B < Tune.MountBelt && B > 90.f && Mark.X > 6.f && Mark.Y > 1.5f && Full > 4.f, FString::Printf(TEXT("%.2f s for each round after a tap. %.1f s to empty it, ready again after %.1f s, full after %.1f s"), A, Mark.X, Mark.Y, Full));
		}
		return EResult::Running;
	}, 32.f);

	Check(TEXT("Behind the outpost gun every round goes where the player looks, and E lets go"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFEOutpost& P = *G.GetPlots()[0];
		if (T == 0.f) { G.BeginEmpty(); G.AllowOutpost(); P.Raise(); Place(P.PostAt(0), 0); }
		if (Phase == 0 && T > 0.3f) { Me->Mount(P.GetGun()); Foe = G.SpawnAt(ERFEFoe::Skirl, -1, P.GetActorLocation() + FVector(1700, 700, 0)); Phase = 1; C = T; }
		if (Phase == 1 && Foe->IsActive()) { Foe->SetActorTickEnabled(false); const FRotator R = (Foe->Center() - Me->GetPawnViewLocation()).Rotation(); Look(R.Yaw, R.Pitch); Phase = 2; C = T; }
		if (Phase == 2 && T > C + 0.1f) { const FRotator R = (Foe->Center() - Me->GetPawnViewLocation()).Rotation(); Look(R.Yaw, R.Pitch); Press(EKeys::LeftMouseButton); Phase = 3; C = T; }
		if (Phase == 3 && !Foe->IsUp()) { A = T - C; Release(EKeys::LeftMouseButton); Foe->SetActorTickEnabled(true); Phase = 4; C = T; }
		if (Phase == 4 && T > C + 0.2f) { Press(EKeys::E); Release(EKeys::E); Phase = 5; C = T; }
		if (Phase == 5 && T > C + 0.2f) { return Expect(!Me->GetMount() && A < 1.5f, FString::Printf(TEXT("a Skirl at 18 m, %d degrees to the side, went down in %.2f s"), 22, A)); }
		return EResult::Running;
	}, 10.f);

	Check(TEXT("Two outposts can stand, a third is refused"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); G.AllowOutpost(); G.GetPlots()[0]->Raise(); }
		if (Phase == 0 && T > 0.2f) { for (const ARFEOutpost* P : G.GetPlots()) { A += P->IsFree(); } G.GetPlots()[2]->Raise(); Phase = 1; }
		if (Phase == 1 && T > 0.5f) { for (const ARFEOutpost* P : G.GetPlots()) { B += P->IsFree(); C += P->IsStanding(); } return Expect(A > 0.f && B == 0.f && C == 2.f, FString::Printf(TEXT("%.0f spots open beside the first, %.0f beside the second"), A, B)); }
		return EResult::Running;
	}, 2.f);

	Check(TEXT("An outpost draws some of a crowd for a while, the rest go for the bunker"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFEOutpost& P = *G.GetPlots()[0];
		if (T == 0.f)
		{
			G.BeginEmpty();
			G.AllowOutpost();
			P.Raise();
			Place(Map->Bell() + FVector(-60, 0, 0), 0);
			for (int32 i = 0; i < 14; ++i) { G.SpawnAt(ERFEFoe::Skirl, -1, P.GetActorLocation() + FVector(1500 + (i / 7) * 130, (i % 7) * 120 - 360, 0)); }
		}
		A = FMath::Max(A, static_cast<float>(G.Raiding(&P)));
		if (T > 24.f)
		{
			const float Wall = URFETuning::Get().BunkerStructure - Map->Site(-1)->GetStructure();
			return Expect(A >= 1.f && A <= URFETuning::Get().OutpostRaiders && Wall > 1.f, FString::Printf(TEXT("at most %.0f of 14 at the outpost, now at %.0f. The bunker behind it lost %.0f"), A, P.GetHealth(), Wall));
		}
		return EResult::Running;
	}, 26.f);

	Check(TEXT("A Patcher builds a missile turret, which fires at flyers and at nothing on foot"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFETurret& X = *G.GetTurrets()[0];
		if (T == 0.f)
		{
			G.BeginEmpty();
			G.AllowOutpost();
			Me->Kit->Equip(ERFEKit::Patcher);
			Place(X.GetActorLocation() + FVector(-300, 0, 0), 0);
		}
		if (Phase == 0 && T > 0.4f) { Look(0, -20); Press(EKeys::LeftMouseButton); Phase = 1; C = T; }
		if (Phase == 1 && X.IsStanding())
		{
			A = T - C;
			Release(EKeys::LeftMouseButton);
			Place(Map->Bell() + FVector(-60, 0, 0), 0);
			Foe = G.SpawnAt(ERFEFoe::Skirl, 1, X.GetActorLocation() + FVector(2600, 0, 0));
			Phase = 2;
			C = T;
		}
		if (Phase == 2 && Foe->IsActive()) { Foe->SetActorTickEnabled(false); }
		if (Phase == 2 && T > C + 5.f) { B = X.Shots; Foe->SetActorTickEnabled(true); Foe->SetDormant(true); G.SpawnAt(ERFEFoe::Shrike, X.GetSide(), X.GetActorLocation() + FVector(4200, 300, 1500)); Phase = 3; C = T; }
		if (Phase == 3 && X.Downed > 0) { return Expect(FMath::IsNearlyEqual(A, URFETuning::Get().TurretBuild, 0.6f) && B == 0.f, FString::Printf(TEXT("built in %.1f s, %.0f shots at a Skirl, a Shrike down after %.1f s and %d missiles"), A, B, T - C, X.Shots)); }
		return EResult::Running;
	}, 36.f);

	Check(TEXT("More turrets bring more wings"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); A = G.AirGroup(); for (ARFETurret* X : G.GetTurrets()) { X->Raise(); } }
		if (T < 0.2f) { return EResult::Running; }
		B = G.AirGroup();
		return Expect(G.GetTurrets().Num() == 4 && B >= A + 4.f, FString::Printf(TEXT("a group of %.0f without turrets, %.0f with four"), A, B));
	}, 1.f);

	Check(TEXT("The dropship lands, unloads and leaves, or is lost if nobody protects it"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFEDropship& X = *G.GetDropship();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(-60, 0, 0), 0); X.Call(); }
		if (Phase == 0 && X.GetStage() == ARFEDropship::EStage::Down) { A = T; Phase = 1; C = T; }
		if (Phase == 1 && X.GetStage() == ARFEDropship::EStage::Going) { B = T - C; Phase = 2; }
		if (Phase == 2 && X.GetStage() == ARFEDropship::EStage::Away) { X.Call(); Phase = 3; }
		if (Phase == 3 && X.GetStage() == ARFEDropship::EStage::Down) { X.Hit(1000.f, X.GetActorLocation()); return Expect(FMath::IsNearlyEqual(B, URFETuning::Get().DropshipTime, 0.6f) && X.GetStage() == ARFEDropship::EStage::Lost, FString::Printf(TEXT("down after %.1f s, away %.1f s later. The second one was lost at 0"), A, B)); }
		return EResult::Running;
	}, 110.f);

	Check(TEXT("The wind takes an untended mast before the storm ends, a Patcher keeps it up"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFEMast& X = *G.GetMast();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(-60, 0, 0), 0); X.Begin(URFETuning::Get().MastTime); }
		if (Phase == 0 && T > 20.f) { A = X.GetHealth(); Me->Kit->Equip(ERFEKit::Patcher); Place(X.GetActorLocation() + FVector(-260, 0, 0), 0); Phase = 1; C = T; }
		if (Phase == 1 && T > C + 0.4f) { Look(0, -12); Press(EKeys::LeftMouseButton); Phase = 2; C = T; }
		if (Phase == 2 && T > C + 3.f) { B = X.GetHealth(); Release(EKeys::LeftMouseButton); X.Begin(2.f); Phase = 3; C = T; }
		if (Phase == 3 && !X.IsOn())
		{
			const float Alone = 20.f * 100.f / FMath::Max(1.f, 100.f - A);
			return Expect(Alone < URFETuning::Get().MastTime && B > A + 15.f && X.HasHeld(), FString::Printf(TEXT("%.0f after 20 s alone, which is %.0f s to nothing in a storm of %.0f. %.0f after 3 s of welding"), A, Alone, URFETuning::Get().MastTime, B));
		}
		return EResult::Running;
	}, 34.f);

	Check(TEXT("The second nest keeps making more, never past its limit, and stops when it dies"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Bell() + FVector(-60, 0, 0), 0); Foe = G.SpawnAt(ERFEFoe::Nest, -1, Map->Reed() + FVector(2600, 0, 0)); }
		int32 Own = 0;
		for (const ARFEFoe* F : G.GetFoes()) { Own += F->IsUp() && F->GetKind() != ERFEFoe::Nest; }
		A = FMath::Max(A, static_cast<float>(Own));
		if (Phase == 0 && T > 26.f) { Foe->ApplyHit(99999.f, false); for (ARFEFoe* F : G.GetFoes()) { if (F->IsUp()) { F->SetDormant(true); } } Phase = 1; C = T; }
		if (Phase == 1 && T > C + 8.f) { return Expect(A >= 2.f && A <= ARFENest::Most && Own == 0, FString::Printf(TEXT("at most %.0f of its own at once in 26 s, none in the 8 s after it died"), A)); }
		return EResult::Running;
	}, 38.f);

	Check(TEXT("A Sliver in the dark is unseen until a flare hangs over it"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		const FVector At = Map->Reed() + FVector(2600, 0, 0);
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(205, -90, 0), 0); G.GetWeather()->ClearFlares(); G.GetWeather()->Jump(0.5f, 1.f, 0.7f, 1.f); Foe = G.SpawnAt(ERFEFoe::Sliver, -1, At); }
		if (Phase == 0 && Foe->IsActive()) { Foe->SetActorTickEnabled(false); A = Foe->IsUnseen(Me->GetPawnViewLocation()); G.GetWeather()->Flare(Map->Reed() + FVector(0, 0, 420), At); Phase = 1; C = T; }
		if (Phase == 1 && T > C + 0.5f && !Foe->IsUnseen(Me->GetPawnViewLocation())) { Foe->SetActorTickEnabled(true); B = T - C; G.GetWeather()->ClearFlares(); return Expect(A == 1.f && B < 4.f, FString::Printf(TEXT("lit %.1f s after the shot, 26 m out"), B)); }
		return EResult::Running;
	}, 14.f);

	Check(TEXT("The player calls a flare over the radio, then has to wait for the next"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); G.GetWeather()->ClearFlares(); Place(Map->Reed() + FVector(205, -90, 0), 0); G.Recruit(ERFEKit::Rattler)->Station(-1); }
		if (Phase == 0 && T > 1.f) { A = G.CallFlare(true); B = G.CallFlare(true); Phase = 1; }
		if (Phase == 1 && T > 2.f) { return Expect(A == 1.f && B == 0.f && G.GetWeather()->FlareCount() == 1, TEXT("one went up, the second call was refused")); }
		return EResult::Running;
	}, 3.f);

	Check(TEXT("Upgrades train the whole squad: armor, welding, aim"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(-60, 0, 0), 0); A = G.ArmorScale(); B = G.WeldBoost(); C = G.AimBoost(); G.Award(3, TEXT("test")); }
		if (T < 0.2f) { return EResult::Running; }
		const bool bDid = G.Train(ARFESiege::ETrain::Armor) && G.Train(ARFESiege::ETrain::Weld) && G.Train(ARFESiege::ETrain::Aim);
		const bool bBroke = !G.Train(ARFESiege::ETrain::Aim);
		return Expect(bDid && bBroke && G.ArmorScale() < A && G.WeldBoost() > B && G.AimBoost() > C, FString::Printf(TEXT("damage taken x%.2f, welding x%.2f, aim x%.2f, and a fourth without an upgrade was refused"), G.ArmorScale(), G.WeldBoost(), G.AimBoost()));
	}, 1.f);

	Check(TEXT("Rain wets the visor outside and it clears under a roof"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); G.GetWeather()->Jump(1.f, 0.2f, 0.f, 1.f); Place(Map->Reed() + FVector(700, 900, 0), 0); }
		if (Phase == 0 && T > 5.f) { A = Me->GetVisorWater(); Place(Map->Reed() + FVector(-60, 0, 0), 0); Phase = 1; C = T; }
		if (Phase == 1 && T > C + 7.f) { return Expect(A > 0.4f && Me->GetVisorWater() < 0.05f, FString::Printf(TEXT("%.2f after 5 s of rain, %.2f after 7 s inside"), A, Me->GetVisorWater())); }
		return EResult::Running;
	}, 14.f);
}
