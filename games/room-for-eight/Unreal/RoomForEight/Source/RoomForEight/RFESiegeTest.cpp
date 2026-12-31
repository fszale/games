// The siege half of the self test: bunkers, repair, squad, enemies, waves. Same class, its own file.

#include "RFESelfTest.h"
#include "RoomForEight.h"
#include "RFEGame.h"
#include "RFEKit.h"
#include "RFELane.h"
#include "RFELethari.h"
#include "RFEDrills.h"
#include "RFEOutwork.h"
#include "RFESiege.h"
#include "RFEMonsters.h"
#include "RFEWeather.h"
#include "RFEWorks.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "InputKeyEventArgs.h"
#include "GameFramework/HUD.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	bool Near(float A, float B, float By) { return FMath::Abs(A - B) <= By; }
}

/** Bunker health, shield, repair, collapse and rebuild. */
void ARFESelfTest::AddSites()
{
	Check(TEXT("Shield takes damage first and the rest reaches the structure"), [this](float T)
	{
		if (T == 0.f) { Game->GetSiege()->BeginEmpty(); Place(Map->Center(1), 0); return EResult::Running; }
		ARFESite& S = *Map->Site(-1);
		S.Install();
		S.Hit(38.f, S.GetActorLocation() + FVector(300, 0, 100));
		const float Left = S.GetShield();
		S.Hit(20.f, S.GetActorLocation() + FVector(300, 0, 100));
		float Sum = 0.f;
		for (const ARFEPatch* P : S.GetPatches()) { Sum += P->Damage; }
		return Expect(Left == 12.f && S.GetShield() == 0.f && S.GetStructure() == 122.f && Near(Sum, 8.f, 0.01f), FString::Printf(TEXT("12 shield and a 20 hit leave %.0f and %.0f, %.0f marked on the walls"), S.GetShield(), S.GetStructure(), Sum));
	});

	Check(TEXT("The Patcher mends a wall at 5 a second inside and 10 outside"), [this](float T)
	{
		ARFESite& S = *Map->Site(-1);
		const ARFEPatch& P = *S.GetPatches()[3];
		if (T == 0.f)
		{
			Game->GetSiege()->BeginEmpty();
			S.Hit(48.f, P.GetActorLocation());
			Me->Kit->Equip(ERFEKit::Patcher);
			Place(P.GetActorLocation() - P.GetActorForwardVector() * 130.f - FVector(0, 0, 100), P.GetActorRotation().Yaw);
		}
		if (Phase == 0 || Phase == 2) { LookAt(P.GetActorLocation()); }
		if (Phase == 0 && T > 0.6f) { Press(EKeys::LeftMouseButton); A = S.GetStructure(); B = T; Phase = 1; }
		if (Phase == 1 && T > B + 2.f) { A = (S.GetStructure() - A) / (T - B); Release(EKeys::LeftMouseButton); Place(P.GetActorLocation() + P.GetActorForwardVector() * 130.f - FVector(0, 0, 100), P.GetActorRotation().Yaw + 180); C = T; Phase = 2; }
		if (Phase == 2 && T > C + 0.6f) { Press(EKeys::LeftMouseButton); Mark.X = S.GetStructure(); C = T; Phase = 3; }
		if (Phase == 3 && T > C + 2.f)
		{
			Mark.X = (S.GetStructure() - Mark.X) / (T - C);
			Me->Kit->Equip(ERFEKit::Rattler);
			return Expect(Near(A, 5.f, 0.4f) && Near(Mark.X, 10.f, 0.8f), FString::Printf(TEXT("%.1f a second inside, %.1f outside"), A, Mark.X));
		}
		return EResult::Running;
	});

	Check(TEXT("Every damage spot can be reached from inside and outside"), [this](float T)
	{
		if (T == 0.f) { Game->GetSiege()->BeginEmpty(); Me->Kit->Equip(ERFEKit::Patcher); for (ARFESite* S : Map->Sites) { for (ARFEPatch* P : S->GetPatches()) { P->Damage = 1.f; } S->Hit(30.f, S->GetActorLocation()); } Waypoint = 0; }
		const int32 Per = Map->Site(-1)->GetPatches().Num(), All = Per * 4;
		const int32 Step = FMath::FloorToInt32(T / 0.25f);
		if (Step >= All) { Me->Kit->Equip(ERFEKit::Rattler); return Expect(Phase >= All, FString::Printf(TEXT("%d of %d places. Missing: %s"), Phase, All, *Detail)); }
		if (T == 0.f) { Detail = TEXT("none"); }
		const ARFEPatch& P = *Map->Sites[Step / (Per * 2)]->GetPatches()[(Step / 2) % Per];
		const float Out = Step % 2 ? 1.f : -1.f;
		if (Step >= Waypoint) { Waypoint = Step + 1; B = 0.f; Place(P.GetActorLocation() + P.GetActorForwardVector() * 135.f * Out - FVector(0, 0, P.GetActorLocation().Z), P.GetActorRotation().Yaw); }
		LookAt(P.GetActorLocation());
		if (B == 0.f && Me->Kit->GetWork() == &P) { B = 1.f; ++Phase; }
		if (B == 0.f && FMath::Fmod(T, 0.25f) > 0.22f) { Detail = FString::Printf(TEXT("spot %d %s, looking at %s"), Step / 2, Out > 0 ? TEXT("outside") : TEXT("inside"), Me->Kit->GetWork() ? *Me->Kit->GetWork()->GetName() : TEXT("nothing")); }
		return EResult::Running;
	}, 14.f);

	Check(TEXT("The yellow box installs two levels, refuses a third and recharges"), [this](float T)
	{
		ARFESite& S = *Map->Site(1);
		if (T == 0.f)
		{
			Game->GetSiege()->BeginEmpty();
			Game->Upgrades = 3;
			Me->Kit->Equip(ERFEKit::Patcher);
			Place(S.GetJunction()->GetActorLocation() + FVector(-140, 0, -118), 0);
		}
		LookAt(S.GetJunction()->GetActorLocation());
		if (Phase == 0 && T > 0.5f) { Press(EKeys::E); Phase = 1; }
		if (Phase == 1 && T > 2.f) { Me->TakeSpike(1.f, FVector::ZeroVector); Phase = 2; }
		if (Phase == 2 && T > 5.5f) { A = S.GetLevel() == 0 && Game->Upgrades == 3 ? 1.f : 0.f; Release(EKeys::E); Phase = 3; }
		if (Phase == 3 && T > 5.8f) { Press(EKeys::E); Phase = 4; }
		if (Phase == 4 && S.GetLevel() == 1) { B = S.GetShield(); Release(EKeys::E); S.Hit(30.f, S.GetActorLocation() + FVector(300, 0, 100)); C = T; Phase = 5; }
		if (Phase == 5 && T > C + 0.2f) { Press(EKeys::E); Phase = 6; }
		if (Phase == 6 && S.GetLevel() == 2) { Mark.X = S.GetShield(); Release(EKeys::E); C = T; Phase = 7; }
		if (Phase == 7 && T > C + 0.2f) { Press(EKeys::E); Phase = 8; }
		if (Phase == 8 && T > C + 5.f) { Mark.Y = S.GetLevel() == 2 && Game->Upgrades == 1 ? 1.f : 0.f; Release(EKeys::E); Press(EKeys::LeftMouseButton); C = T; Phase = 9; }
		if (Phase == 9 && T > C + 4.f)
		{
			Game->Upgrades = 0;
			Me->Kit->Equip(ERFEKit::Rattler);
			return Expect(A == 1.f && B == 50.f && Mark.X == 70.f && Mark.Y == 1.f && S.GetShield() == 100.f, FString::Printf(TEXT("a hit wastes no award %d, level one charges %.0f, level two adds to %.0f, third refused %d, recharged to %.0f"), A == 1.f, B, Mark.X, Mark.Y == 1.0, S.GetShield()));
		}
		return EResult::Running;
	}, 30.f);

	Check(TEXT("A falling bunker throws everyone out alive to separate, open spots"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFESite& S = *Map->Site(-1);
		if (T == 0.f)
		{
			G.BeginEmpty();
			Place(Map->Reed(), 0);
			for (int32 i = 0; i < 7; ++i) { if (ARFETrooper* M = G.Recruit(ERFEKit::Rattler)) { M->Station(-1); } }
			return EResult::Running;
		}
		if (Phase == 0 && T > 2.2f)
		{
			Me->TakeSpike(40.f, FVector::ZeroVector);
			A = Me->GetHealth();
			S.Hit(200.f, S.GetActorLocation() + FVector(300, 0, 100));
			TArray<FVector> At = { Me->Feet() };
			for (const ARFETrooper* M : G.GetSquad()) { if (M->IsAlive()) { At.Add(M->Feet()); } }
			float Closest = 1.e9f;
			int32 Shut = 0;
			for (int32 i = 0; i < At.Num(); ++i) { Shut += Map->Ways().IsOpen(At[i]) ? 0 : 1; for (int32 k = 0; k < i; ++k) { Closest = FMath::Min(Closest, static_cast<float>(FVector::Dist2D(At[i], At[k]))); } }
			B = Closest;
			C = At.Num() * 100 + Shut;
			Phase = 1;
		}
		if (Phase == 1 && T > 5.5f)
		{
			return Expect(!S.IsStanding() && C == 800.f && B > 60.f && Me->GetHealth() == A && Me->GetShelter() == 0 && !Me->IsSupplied() && Me->IsDown() == false && G.IsOn(),
				FString::Printf(TEXT("%.0f people out, %.0f cm apart at least, player still at %.0f with no healing or supply"), FMath::FloorToFloat(C / 100.f), B, Me->GetHealth()));
		}
		return EResult::Running;
	});

	Check(TEXT("Rebuilding waits for clear ground, freezes when contested, and returns at 40"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		ARFESite& S = *Map->Site(-1);
		if (T == 0.f)
		{
			G.BeginEmpty();
			S.Install();
			S.Hit(400.f, S.GetActorLocation());
			// Damage beyond the shield spills over in one hit.
			Me->Kit->Equip(ERFEKit::Patcher);
			Place(S.GetJunction()->GetActorLocation() + FVector(-140, 0, -118), 0);
			A = B = -1.f;
		}
		LookAt(S.GetJunction()->GetActorLocation());
		Press(EKeys::LeftMouseButton);
		if (A < 0.f && S.BuildAlpha() > 0.f) { A = T; }
		if (Phase == 0 && T > 8.f) { ARFEFoe* F = G.SpawnAt(ERFEFoe::Spitter, -1, S.GetActorLocation() + FVector(480, 0, 0)); F->ApplyHit(0.f, false); Phase = 1; }
		if (Phase == 1 && T > 10.f) { Mark.X = S.BuildAlpha(); Mark.Z = S.IsContested() ? 1.f : 0.f; Phase = 2; }
		if (Phase == 2 && T > 11.f) { Mark.Y = S.BuildAlpha(); for (ARFEFoe* F : G.GetFoes()) { F->ApplyHit(10000.f, false); } C = T; Phase = 3; }
		if (Phase == 3 && Me->IsDown()) { return Expect(false, TEXT("the player went down")); }
		if (Phase == 3 && S.IsStanding())
		{
			Me->Kit->Equip(ERFEKit::Rattler);
			return Expect(Near(A, 3.f, 0.35f) && Mark.X > 0.2 && Mark.X == Mark.Y && Mark.Z == 1.0 && S.GetStructure() == URFETuning::Get().RebuildStructure && S.GetLevel() == 1 && S.GetShield() == 0.f,
				FString::Printf(TEXT("welding counted from %.1f s, frozen at %.0f%% with an enemy there, back %.1f s after it left at %.0f structure, shield level %d, empty"), A, Mark.X * 100.0, T - C, S.GetStructure(), S.GetLevel()));
		}
		return EResult::Running;
	}, 40.f);

	Check(TEXT("Both down for 30 seconds loses, and one rebuilt in time does not"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(FVector(-2000, 0, 0), 0); for (ARFESite* S : Map->Sites) { S->Hit(200.f, S->GetActorLocation()); } return EResult::Running; }
		if (Phase == 0 && T > 5.f) { Map->Site(1)->Build(100.f); if (Map->Site(1)->IsStanding()) { Phase = 1; A = T; } }
		if (Phase == 1 && T > A + 0.5f) { B = G.GetFallen(); Map->Site(1)->Hit(200.f, Map->Center(1)); C = T; Phase = 2; }
		if (Phase == 2 && G.GetState() == ARFESiege::EState::Lost)
		{
			Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())->Open(ARFEPlayerController::EScreen::None);
			return Expect(B == 0.f && Near(T - C, 30.f, 0.5f), FString::Printf(TEXT("the count went back to %.0f, then lost after %.1f s"), B, T - C));
		}
		return EResult::Running;
	}, 45.f);
}

/** Barracks, posts, orders. */
void ARFESelfTest::AddSquad()
{
	Check(TEXT("Four to a bunker at the start, the player among them"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.Begin(ERFEDifficulty::Medium); G.bWaves = false; Place(Map->Reed() + FVector(60, -90, 0), 0); return EResult::Running; }
		if (T < 1.f) { return EResult::Running; }
		int32 Posted = 0;
		for (const ARFETrooper* M : G.GetSquad()) { Posted += M->IsAlive() && M->IsSheltered() && FVector::Dist2D(M->Feet(), G.PostAt(M->Belongs(), M->GetPost()).GetLocation()) < 30.f; }
		return Expect(G.CountAt(-1) == 4 && G.CountAt(1) == 4 && Posted == 7, FString::Printf(TEXT("Reed %d, Bell %d, %d at their slits"), G.CountAt(-1), G.CountAt(1), Posted));
	});

	Check(TEXT("The barracks send one every 30 seconds to the bunker with room"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.Begin(ERFEDifficulty::Medium); G.bWaves = false; Place(Map->Reed() + FVector(60, -90, 0), 0); A = 0.f; return EResult::Running; }
		if (Phase == 0 && G.Alive() == 8) { A = T; Phase = 1; }
		if (Phase == 1 && G.GetSquad().Num() > 7 && G.GetSquad()[7]->IsSheltered() && G.GetSquad()[7]->GetPost() != INDEX_NONE && FVector::Dist2D(G.GetSquad()[7]->Feet(), G.PostAt(G.GetSquad()[7]->Belongs(), G.GetSquad()[7]->GetPost()).GetLocation()) < 30.f) { return Expect(Near(A, 30.f, 0.3f), FString::Printf(TEXT("%s left at %.1f s and stood at a slit in %s at %.1f s"), *G.GetSquad()[7]->Called(), A, G.GetSquad()[7]->Belongs() < 0 ? TEXT("Reed") : TEXT("Bell"), T)); }
		return EResult::Running;
	}, 55.f);

	Check(TEXT("Never more than 22, eight inside each bunker, the rest on guard"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(60, -90, 0), 0); return EResult::Running; }
		if (T < 9.f) { if (FMath::FloorToInt32(T / 0.25f) > Phase) { ++Phase; G.Reinforce(); } return EResult::Running; }
		if (T < 26.f) { return EResult::Running; }
		int32 In[2] = {}, Out = 0;
		for (const ARFETrooper* M : G.GetSquad()) { if (M->IsAlive()) { if (M->IsInside(-1)) { ++In[0]; } else if (M->IsInside(1)) { ++In[1]; } else { ++Out; } } }
		return Expect(G.Alive() == 21 && In[0] == 7 && In[1] == 8 && Out == 6, FString::Printf(TEXT("%d soldiers and the player. %d and the player in Reed, %d in Bell, %d outside"), G.Alive(), In[0], In[1], Out));
	}, 30.f);

	Check(TEXT("Point, pick and send: Bell, follow, hold, and back to Reed"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f)
		{
			G.BeginEmpty();
			Place(Map->Reed() + FVector(-60, 0, 0), 0);
			G.Recruit(ERFEKit::Rattler)->Station(-1);
			return EResult::Running;
		}
		ARFETrooper* M = nullptr;
		for (ARFETrooper* X : G.GetSquad()) { if (X->IsAlive()) { M = X; } }
		if (!M) { return Expect(false, TEXT("nobody there")); }
		auto Tap = [this](const FKey& K) { Press(K); Release(K); };
		if (Phase == 0 && T > 0.5f) { LookAt(M->Chest()); Phase = 1; return EResult::Running; }
		if (Phase == 1) { Tap(EKeys::T); Phase = 2; A = T; return EResult::Running; }
		if (Phase == 2 && T > A + 0.1f) { if (G.GetSelected() != M) { return Expect(false, TEXT("not picked")); } Tap(EKeys::Two); Phase = 3; B = T; }
		if (Phase == 3 && M->IsInside(1) && FVector::Dist2D(M->Feet(), G.PostAt(1, M->GetPost()).GetLocation()) < 30.f) { Mark.X = T - B; Place(Map->Bell() + FVector(-60, 0, 0), 0); Phase = 4; A = T; return EResult::Running; }
		if (Phase == 4 && T > A + 0.3f) { LookAt(M->Chest()); Phase = 5; return EResult::Running; }
		if (Phase == 5) { Tap(EKeys::T); Phase = 6; A = T; return EResult::Running; }
		if (Phase == 6 && T > A + 0.1f) { Tap(EKeys::Three); Place(Map->Bell() + FVector(-1400, -600, 0), 0); Phase = 7; B = T; }
		if (Phase == 7 && FVector::Dist2D(M->Feet(), Me->Feet()) < 330.f) { Mark.Y = T - B; Phase = 8; A = T; }
		if (Phase == 8 && T > A + 1.f) { LookAt(M->Chest()); Phase = 9; return EResult::Running; }
		if (Phase == 9) { Tap(EKeys::T); Phase = 10; A = T; return EResult::Running; }
		if (Phase == 10 && T > A + 0.1f) { if (!G.GetSelected()) { return Expect(false, TEXT("not picked the third time")); } LookAt(Me->Feet() + FVector(900, -300, 0)); Phase = 11; return EResult::Running; }
		if (Phase == 11) { Tap(EKeys::Four); Phase = 12; B = T; }
		if (Phase == 12 && T > B + 0.2f && FVector::Dist2D(M->Feet(), M->HoldingAt()) < 25.f) { Mark.Z = FVector::Dist2D(M->HoldingAt(), Me->Feet() + FVector(900, -300, 0)); M->Give(ERFEOrder::Reed); Phase = 13; B = T; }
		if (Phase == 13 && M->IsInside(-1)) { return Expect(Mark.Z < 60.f, FString::Printf(TEXT("Bell in %.1f s, caught up in %.1f s, held %.0f cm from the mark, Reed again in %.1f s"), Mark.X, Mark.Y, Mark.Z, T - B)); }
		return EResult::Running;
	}, 60.f);

	Check(TEXT("A Patcher soldier repairs unasked, and soldiers heal like the player"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Bell(), 0); G.Recruit(ERFEKit::Patcher)->Station(-1); Map->Site(-1)->Hit(20.f, Map->Reed() + FVector(0, 380, 100)); G.GetSquad()[0]->Hurt(50.f, FVector::ZeroVector); return EResult::Running; }
		ARFETrooper* M = nullptr;
		for (ARFETrooper* X : G.GetSquad()) { if (X->IsAlive()) { M = X; } }
		if (Phase == 0 && M && T > 1.8f) { A = M->GetHealth(); Phase = 1; }
		if (Phase == 1 && Map->Site(-1)->GetStructure() == Map->Site(-1)->StructureMax() && M && M->GetHealth() == 100.f) { return Expect(A == 50.f, FString::Printf(TEXT("still %.0f health at 1.8 s, wall and soldier whole at %.1f s"), A, T)); }
		return EResult::Running;
	}, 25.f);
}

/** Each enemy on its own, against a wall and against a person. */
void ARFESelfTest::AddHunters()
{
	struct FWall { ERFEFoe Kind; FVector From; float Seconds, Low, High; };
	static const FWall Walls[] = {
		{ ERFEFoe::Skirl, FVector(1500, 300, 0), 12.f, 3.f, 6.f }, { ERFEFoe::Weeper, FVector(1500, 300, 0), 14.f, 6.f, 15.f }, { ERFEFoe::Spitter, FVector(2600, 300, 0), 16.f, 5.f, 12.f },
		{ ERFEFoe::Borer, FVector(900, 300, 0), 16.f, 16.f, 32.f }, { ERFEFoe::Husher, FVector(1400, 0, 900), 14.f, 4.f, 16.f }, { ERFEFoe::Strider, FVector(1900, 300, 0), 12.f, 12.f, 40.f },
		{ ERFEFoe::Anchor, FVector(4300, 0, 0), 22.f, 10.f, 30.f }, { ERFEFoe::Skiff, FVector(1900, 300, 600), 14.f, 4.f, 10.f } };
	for (const FWall& W : Walls)
	{
		Check(FString::Printf(TEXT("%s: goes for the bunker and hurts it"), ARFEFoe::Name(W.Kind)), [this, W](float T)
		{
			ARFESiege& G = *Game->GetSiege();
			// The player sits in the other bunker, so there is nobody to chase.
			if (T == 0.f) { G.BeginEmpty(); Place(Map->Bell() + FVector(-150, 0, 0), 180); G.SpawnAt(W.Kind, -1, Map->Reed() + W.From); return EResult::Running; }
			if (T < W.Seconds) { return EResult::Running; }
			const float Done = URFETuning::Get().BunkerStructure - Map->Site(-1)->GetStructure();
			return Expect(Done >= W.Low && Done <= W.High, FString::Printf(TEXT("%.0f off Reed in %.0f s"), Done, W.Seconds));
		}, 30.f);
	}

	struct FMan { ERFEFoe Kind; FVector From; };
	static const FMan Men[] = { { ERFEFoe::Skirl, FVector(1600, 0, 0) }, { ERFEFoe::Weeper, FVector(1600, 0, 0) }, { ERFEFoe::Spitter, FVector(2600, 0, 0) }, { ERFEFoe::Husher, FVector(1800, 600, 900) }, { ERFEFoe::Strider, FVector(2200, 0, 0) }, { ERFEFoe::Skiff, FVector(1900, 300, 600) } };
	for (const FMan& W : Men)
	{
		Check(FString::Printf(TEXT("%s: sees you outside, warns, then hits you standing still"), ARFEFoe::Name(W.Kind)), [this, W](float T)
		{
			// A: first wind-up. B: first hit.
			ARFESiege& G = *Game->GetSiege();
			const FVector Stand = Map->Reed() + FVector(900, -900, 0);
			if (T == 0.f) { G.BeginEmpty(); Place(Stand, 0); Mark.X = 0.f; Waypoint = G.GetFoes().IndexOfByKey(G.SpawnAt(W.Kind, -1, Stand + W.From)); return EResult::Running; }
			const ARFEFoe* F = G.GetFoes()[Waypoint];
			if (A == 0.f && F->IsWinding()) { A = T; }
			if (Me->GetHealth() < 100.f) { return Expect(A > 0.f && T - A > 0.3f, FString::Printf(TEXT("warned at %.1f s, first hit at %.1f s for %.0f"), A, T, 100.f - Me->GetHealth())); }
			return EResult::Running;
		}, 16.f);
	}

	Check(TEXT("A Skirl follows you over the high road, and along the trench"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		auto Send = [&](const FVector& At, const FVector& From) { G.BeginEmpty(); Place(At, 0); Waypoint = G.GetFoes().IndexOfByKey(G.SpawnAt(ERFEFoe::Skirl, -1, From)); C = T; };
		// Seen from the salt at the foot of the ramp, then up onto the deck.
		if (T == 0.f) { Send(FVector(-180, -1720, 30), FVector(2300, -1200, 0)); return EResult::Running; }
		const ARFEFoe* F = G.GetFoes()[Waypoint];
		Detail = FString::Printf(TEXT("part %d, it is at %s"), Phase, *F->GetActorLocation().ToCompactString());
		if (Phase == 0 && F->GetPrey() == Me) { Me->SetActorLocation(FVector(-180, -700, 240 + 95)); Phase = 1; }
		if (Phase == 1 && Me->GetHealth() < 100.f) { A = T - C; B = F->GetActorLocation().Z; Send(FVector(-1770, -1100, -240), FVector(-1770, 300, -240)); Phase = 2; return EResult::Running; }
		if (Phase == 2 && Me->GetHealth() < 100.f) { return Expect(B > 200.f && FMath::Abs(F->GetActorLocation().Z + 240.f) < 90.f, FString::Printf(TEXT("caught on the deck in %.1f s, in the trench in %.1f s"), A, T - C)); }
		return EResult::Running;
	}, 45.f);

	Check(TEXT("Six chase at most, and all of them go back when you are inside"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(1300, -900, 0), 0); for (int32 i = 0; i < 12; ++i) { G.SpawnAt(ERFEFoe::Skirl, -1, Map->Reed() + FVector(4300 + (i % 3) * 150, -900 + (i / 3) * 170, 0)); } return EResult::Running; }
		const int32 N = G.Chasing(Me);
		A = FMath::Max(A, static_cast<float>(N));
		if (Phase == 0 && T > 2.6f) { Place(Map->Reed() + FVector(-100, 0, 0), 0); Phase = 1; B = T; }
		if (Phase == 1 && T > B + 1.f) { C = N; Phase = 2; }
		if (Phase == 2 && T > B + 12.f)
		{
			int32 Inside = 0;
			for (const ARFEFoe* F : G.GetFoes()) { Inside += F->IsActive() && Map->WallAt(F->GetActorLocation(), 0.f) != 0; }
			return Expect(A == 6.f && C == 0.f && Inside == 0 && Map->Site(-1)->GetStructure() < 120.f && Me->GetHealth() == 100.f, FString::Printf(TEXT("%.0f chased, %.0f after stepping in, %d inside the walls, Reed down to %.0f"), A, C, Inside, Map->Site(-1)->GetStructure()));
		}
		return EResult::Running;
	}, 25.f);

	Check(TEXT("Out of sight for three seconds and it loses you"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(900, -900, 0), 0); G.SpawnAt(ERFEFoe::Skirl, -1, Map->Reed() + FVector(3900, -900, 0)); return EResult::Running; }
		if (Phase == 0 && G.Chasing(Me) == 1) { Phase = 1; A = T; Me->SetActorLocation(FVector(-1770, 300, -145)); return EResult::Running; }
		if (Phase == 1 && G.Chasing(Me) == 0) { return Expect(Near(T - A, 3.f, 0.5f), FString::Printf(TEXT("noticed after %.1f s, gave up %.1f s after losing sight"), A, T - A)); }
		return EResult::Running;
	});

	Check(TEXT("Plates soak shots, the open pilot does not, and plates mend after six seconds"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Bell(), 0); Waypoint = G.GetFoes().IndexOfByKey(G.SpawnAt(ERFEFoe::Strider, -1, Map->Reed() + FVector(2100, 300, 0))); return EResult::Running; }
		ARFEMachine* F = Cast<ARFEMachine>(G.GetFoes()[Waypoint]);
		if (Phase == 0 && F->IsActive() && !F->IsOpen()) { A = F->GetHealth(); B = F->GetPlate(); F->ApplyHit(100.f, false); Mark.X = F->GetHealth() == A && F->GetPlate() == B - 100.f ? 1.f : 0.f; Phase = 1; }
		if (Phase == 1 && F->IsOpen()) { F->ApplyHit(30.f, true); Mark.Y = A - F->GetHealth(); C = T; Mark.Z = F->GetPlate(); Phase = 2; }
		if (Phase == 2 && T > C + 5.8f) { Phase = Mark.Z == F->GetPlate() ? 3 : 9; }
		if (Phase == 3 && T > C + 11.f) { return Expect(Mark.X == 1.0 && Near(Mark.Y, 48.f, 0.1f) && F->GetPlate() == B, FString::Printf(TEXT("100 into closed plates cost no health, 30 into the open pilot cost %.0f, plates full again at %.0f"), Mark.Y, F->GetPlate())); }
		if (Phase == 9) { return Expect(false, TEXT("mended too early")); }
		return EResult::Running;
	}, 25.f);

	Check(TEXT("Flyers fall when broken"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Bell(), 0); G.SpawnAt(ERFEFoe::Husher, -1, Map->Reed() + FVector(1500, 0, 900)); G.SpawnAt(ERFEFoe::Skiff, -1, Map->Reed() + FVector(2100, 900, 700)); return EResult::Running; }
		if (Phase == 0 && T > 1.f) { for (ARFEFoe* F : G.GetFoes()) { if (F->IsUp()) { A += F->GetActorLocation().Z > 400.f; F->ApplyHit(5000.f, true); } } Phase = 1; }
		if (T < 2.6f) { return EResult::Running; }
		int32 Low = 0;
		for (const ARFEFoe* F : G.GetFoes()) { Low += F->GetPhase() == ARFETarget::EPhase::Broken && (F->GetEnd() == ARFETarget::EEnd::Burst || F->GetActorLocation().Z < 160.f); }
		return Expect(A == 2.f && Low == 2, FString::Printf(TEXT("%d of 2 on the salt or in pieces 1.6 s later"), Low));
	});

	Check(TEXT("Acid pools burn whoever stands in them and dry up in four seconds"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.BeginEmpty(); Place(Map->Reed() + FVector(900, -900, 0), 0); return EResult::Running; }
		if (Phase == 0 && T > 0.4f) { G.Pool(Me->Feet()); Phase = 1; B = T; }
		if (Phase == 1 && G.PoolCount() == 0) { return Expect(Near(T - B, 4.f, 0.2f) && Near(100.f - Me->GetHealth(), 28.f, 4.f), FString::Printf(TEXT("%.0f damage over %.1f s"), 100.f - Me->GetHealth(), T - B)); }
		return EResult::Running;
	});
}

/** Whole nights with nobody at the keyboard, or with a steady scripted player. For balance and for stuck enemies. */
void ARFESelfTest::AddNight()
{
	int32 Hard = 1;
	FParse::Value(FCommandLine::Get(), TEXT("RFEHard="), Hard);
	const bool bHelp = FParse::Param(FCommandLine::Get(), TEXT("RFEHelp"));
	Check(FString::Printf(TEXT("A whole siege, %s, %s"), ARFESiege::DifficultyName(static_cast<ERFEDifficulty>(Hard)), bHelp ? TEXT("with a steady hand at Reed's slit") : TEXT("nobody at the keyboard")), [this, Hard, bHelp](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { const int32 Kept0 = URFEProfile::Get().Difficulty; URFEProfile::Get().Difficulty = Hard; Game->StartSiege(); URFEProfile::Get().Difficulty = Kept0; Phase = 0; A = 0.f; LastAt.Reset(); Times.Reset(); B = 0.f; return EResult::Running; }
		if (G.IsOn() && FMath::FloorToInt32(G.GetClock() / 15.f) > Phase)
		{
			++Phase;
			int32 By[static_cast<int32>(ERFEFoe::Count)] = {};
			for (const ARFEFoe* F : G.GetFoes()) { By[static_cast<int32>(F->GetKind())] += F->IsActive(); }
			UE_LOG(LogRFE, Display, TEXT("RFETEST NIGHT | %3.0f s, Reed %.0f, Bell %.0f, squad %d, lost %d, broken %d (%d mine), me %.0f, up: S%d W%d L%d B%d H%d | St%d A%d Sk%d"), G.GetClock(), Map->Site(-1)->GetStructure(), Map->Site(1)->GetStructure(), G.Alive(), G.Lost, G.Kills, G.MyKills, Me->GetHealth(), By[0], By[1], By[2], By[3], By[4], By[5], By[6], By[7]);
		}
		// As if somebody had earned them: the cannon at the start of wave three, the outpost after the first wave.
		if (FParse::Param(FCommandLine::Get(), TEXT("RFEGun")) && G.GetClock() > 162.f && Mark.X == 0.f) { Mark.X = 1.f; G.CallCannon(); }
		if (FParse::Param(FCommandLine::Get(), TEXT("RFEPost")) && G.GetClock() > 72.f && !G.GetOutpost() && Mark.Y == 0.f) { Mark.Y = 1.f; G.GetPlots()[0]->Raise(); }
		// -RFETurrets=2 builds that many and builds them again, as somebody would who wanted them.
		int32 Want = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("RFETurrets="), Want) && G.GetPart() >= ERFEPart::Swarm && G.TurretCount() < Want && FMath::Fmod(G.GetClock(), 60.f) < 0.05f) { for (ARFETurret* X : G.GetTurrets()) { if (X->IsFree()) { X->Raise(); break; } } }
		if (FParse::Param(FCommandLine::Get(), TEXT("RFEPost")) && G.GetPart() >= ERFEPart::Dropship && G.OutpostsUp() == 1 && Mark.Y == 1.f) { Mark.Y = 2.f; for (ARFEOutpost* X : G.GetPlots()) { if (X->IsFree()) { X->Raise(); break; } } }
		// Whoever plays spends what they earn: a shield on both, then the squad.
		if (bHelp && Game->Upgrades > 0 && G.IsOn())
		{
			ARFESite *R = Map->Site(-1), *L = Map->Site(1);
			ARFESite* Next = R->GetLevel() <= L->GetLevel() ? R : L;
			if (Next->IsStanding() && Next->GetLevel() < 2 && Next->GetLevel() <= G.GetTraining(ARFESiege::ETrain::Armor)) { --Game->Upgrades; Next->Install(); }
			else if (!G.Train(ARFESiege::ETrain::Armor) && !G.Train(ARFESiege::ETrain::Weld)) { G.Train(ARFESiege::ETrain::Aim); }
		}
		if (G.GetCannon()) { C = G.GetCannon()->Reached; }
		// Enemies that walk but get nowhere for 12 seconds, away from any wall.
		LastAt.SetNum(G.GetFoes().Num());
		Times.SetNumZeroed(G.GetFoes().Num());
		for (int32 i = 0; i < G.GetFoes().Num(); ++i)
		{
			const ARFEFoe* F = G.GetFoes()[i];
			const FVector At = F->GetActorLocation();
			const bool bBusy = !F->IsActive() || F->Flies() || F->GetKind() == ERFEFoe::Spitter || F->GetKind() == ERFEFoe::Anchor || F->GetKind() == ERFEFoe::Nest || F->GetKind() == ERFEFoe::Glut || F->GetPrey() || F->GetRaid() || Map->WallAt(At, 900.f) != 0;
			if (bBusy || FVector::Dist2D(At, LastAt[i]) > 160.f) { LastAt[i] = At; Times[i] = T; }
			else if (T - Times[i] > 12.f) { ++Waypoint; Times[i] = T; UE_LOG(LogRFE, Display, TEXT("RFETEST STUCK | %s at %s"), ARFEFoe::Name(F->GetKind()), *At.ToCompactString()); }
			if (F->IsActive() && !F->Flies() && Map->WallAt(At, -15.f) != 0 && Map->IsWorking(Map->WallAt(At, -15.f))) { Mark.Z += 1.f; }
		}
		if (bHelp && G.IsOn() && !Me->IsDown())
		{
			Press(EKeys::V);
			if (T > B + 0.3f)
			{
				B = T;
				ARFEFoe* Best = nullptr;
				float Nearest = 7000.f;
				for (ARFEFoe* F : G.GetFoes()) { const float D = FVector::Dist(F->Center(), Me->Eyes->GetComponentLocation()); if (F->IsActive() && D < Nearest && Clear(Me->Eyes->GetComponentLocation(), F->Center())) { Best = F; Nearest = D; } }
				if (Best) { LookAt(Best->Center() + FMath::VRand() * Nearest * 0.012f); Press(EKeys::RightMouseButton); if (FMath::Fmod(T, 1.2f) < 0.6f) { Press(EKeys::LeftMouseButton); } else { Release(EKeys::LeftMouseButton); } } else { Release(EKeys::LeftMouseButton); }
			}
		}
		if (G.IsOn()) { return EResult::Running; }
		Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController())->Open(ARFEPlayerController::EScreen::None);
		return Expect(Waypoint == 0 && Mark.Z == 0.f, FString::Printf(TEXT("%s at %.0f s. Reed %.0f, Bell %.0f, %d broken (%d by the player), %d soldiers lost. %d stuck, %.0f frames of anyone inside a wall, %.0f broken or hurt by the cannon"),
			G.GetState() == ARFESiege::EState::Won ? TEXT("held") : TEXT("lost"), G.GetClock(), Map->Site(-1)->GetStructure(), Map->Site(1)->GetStructure(), G.Kills, G.MyKills, G.Lost, Waypoint, Mark.Z, C));
	}, 1100.f);

	Check(TEXT("Awards: one for the first wave, one for the high road, one for the swarm"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { G.Surprises = 0; Game->StartSiege(); G.Surprises = -1; G.SetClock(G.PartStart(ERFEPart::Lethari) - 1.f); return EResult::Running; }
		for (ARFEFoe* F : G.GetFoes()) { if (F->IsUp()) { F->SetDormant(true); } }
		if (Phase == 0 && T > 2.f) { A = Game->Upgrades; Place(FVector(-180, 0, 240), 0); Phase = 1; }
		if (Phase == 1 && G.IsRoadDone()) { B = T; Phase = 2; C = Game->Upgrades; G.SetClock(G.PartStart(ERFEPart::Swarm) - 0.5f); }
		if (Phase == 2 && G.GetPart() == ERFEPart::Swarm && T > B + 1.5f) { Mark.X = Game->Upgrades; G.SetClock(G.PartStart(ERFEPart::Dropship) - 0.5f); Phase = 3; Mark.Y = T; }
		if (Phase == 3 && T > Mark.Y + 1.5f) { return Expect(A == 1.f && C == 1.f && Mark.X == 2.0 && Game->Upgrades == 3 && Near(B, 22.f, 0.6f), FString::Printf(TEXT("%.0f after wave one, road held at %.1f s, %d once wave two ended"), A, B, Game->Upgrades)); }
		return EResult::Running;
	}, 40.f);

	Check(TEXT("The level ends when the boss falls, with a bunker standing"), [this](float T)
	{
		ARFESiege& G = *Game->GetSiege();
		if (T == 0.f) { Game->StartSiege(); G.ToPart(ERFEPart::Boss, -0.5f); return EResult::Running; }
		if (Phase == 0 && G.GetBoss() && G.GetBoss()->IsActive()) { A = T; G.GetBoss()->ApplyHit(1.e6f, false); Phase = 1; }
		if (G.IsOn()) { return EResult::Running; }
		ARFEPlayerController* PC = Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController());
		const bool bOk = G.GetState() == ARFESiege::EState::Won && PC->GetScreen() == ARFEPlayerController::EScreen::End && PC->IsPaused();
		PC->Open(ARFEPlayerController::EScreen::None);
		Game->StartPractice();
		return Expect(bOk && G.GetState() == ARFESiege::EState::Idle && Map->Skirls[0]->IsUp(), TEXT("won, end screen shown, practice lane back afterwards"));
	});

	Check(TEXT("Start screen, controls page, a swap and new action keys"), [this](float T)
	{
		ARFEPlayerController* PC = Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController());
		URFEProfile& P = URFEProfile::Get();
		using EScreen = ARFEPlayerController::EScreen;
		auto Tap = [PC](const FKey& Key) { PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f)); PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f)); };
		if (T < 0.3f) { return EResult::Running; }
		const TArray<FString> Kept0 = P.Bindings;
		PC->Open(EScreen::Start);
		for (int32 i = 0; i < 4; ++i) { Tap(EKeys::Down); }
		Tap(EKeys::Enter);
		const bool bPage = PC->GetScreen() == EScreen::Controls;
		PC->Row = ARFEPlayerController::FirstBinding + static_cast<int32>(ERFEAction::Order);
		Tap(EKeys::Enter);
		Tap(EKeys::R);
		const bool bAsked = PC->Ask == ARFEPlayerController::EAsk::Conflict;
		Tap(EKeys::S);
		const bool bSwapped = P.KeyFor(ERFEAction::Order) == EKeys::R && P.KeyFor(ERFEAction::Reload) == EKeys::T;
		PC->Row = ARFEPlayerController::Restore;
		Tap(EKeys::Enter);
		Tap(EKeys::Enter);
		const bool bBack = P.KeyFor(ERFEAction::Order) == EKeys::T && P.KeyFor(ERFEAction::Reload) == EKeys::R;
		Tap(EKeys::Escape);
		const bool bStart = PC->GetScreen() == EScreen::Start;
		PC->Item = 0;
		Tap(EKeys::Enter);
		const bool bOn = Game->GetSiege()->IsOn() && !PC->IsPaused();
		Game->StartPractice();
		P.Bindings = Kept0;
		P.SaveConfig();
		return Expect(bPage && bAsked && bSwapped && bBack && bStart && bOn, FString::Printf(TEXT("page %d, conflict asked %d, swapped %d, restored %d, back to start %d, siege began %d"), bPage, bAsked, bSwapped, bBack, bStart, bOn));
	});
}

/** Frame times in the last wave with a full squad. Needs a rendered run without a fixed frame rate. */
void ARFESelfTest::AddSiegeFrames()
{
	struct FView { const TCHAR* Name; FVector At; float Yaw, Pitch; bool bPeek; };
	static const FView Views[] = {
		{ TEXT("Last wave from Reed's slit"), FVector(205, -2340, 0), 0, 0, true },
		{ TEXT("Last wave from the high road"), FVector(-180, -600, 240), -35, -4, false },
		{ TEXT("Last wave, out by Bell"), FVector(-300, 1500, 0), 40, 2, false } };
	for (const FView& V : Views)
	{
		Check(V.Name, [this, V](float T)
		{
			ARFESiege& G = *Game->GetSiege();
			if (T == 0.f)
			{
				G.Begin(ERFEDifficulty::Hard);
				while (G.Alive() < 21 && G.Reinforce()) {}
				G.ToPart(ERFEPart::Both, -1.f);
				// Everything the player can earn is up and working.
				G.AllowOutpost();
				G.GetPlots()[1]->Raise();
				G.GetPlots()[2]->Raise();
				for (ARFETurret* X : G.GetTurrets()) { X->Raise(); }
				G.CallCannon();
				Place(V.At, V.Yaw);
				if (V.bPeek) { Press(EKeys::V); }
				Times.Reset();
				B = 0.f;
			}
			// The view matters here, not who wins.
			for (ARFESite* S : Map->Sites) { S->Recharge(100.f); for (ARFEPatch* P : S->GetPatches()) { S->WorkOn(*P, 100.f); } }
			if (Me->GetHealth() < 60.f) { Place(V.At, V.Yaw); }
			if (G.GetCannon()->IsTarget()) { G.GetCannon()->WeldFor(0.05f, true, 1.f); }
			if (FMath::Fmod(T, 9.f) > 8.9f && Me->Kit->GetGrenades() > 0) { Press(EKeys::G); } else { Release(EKeys::G); }
			Look(V.Yaw, V.Pitch);
			if (FMath::Fmod(T, 2.f) < 1.f) { Press(EKeys::LeftMouseButton); } else { Release(EKeys::LeftMouseButton); }
			const double Now = FPlatformTime::Seconds();
			if (T > 5.f) { Times.Add(static_cast<float>((Now - LastTick) * 1000.0)); }
			LastTick = Now;
			A = FMath::Max(A, static_cast<float>(G.CountUp()));
			if (T < 50.f) { return EResult::Running; }
			Times.Sort();
			float Sum = 0.f;
			for (const float F : Times) { Sum += F; }
			return Expect(Times.Num() > 100, FString::Printf(TEXT("mean %.2f ms, 95th percentile %.2f, 99th %.2f, worst %.1f, %d frames, up to %.0f enemies and %d people"), Sum / Times.Num(), Times[Times.Num() * 95 / 100], Times[Times.Num() * 99 / 100], Times.Last(), Times.Num(), A, G.Alive() + 1));
		}, 60.f);
	}
}

void ARFESelfTest::AddSiegeShots()
{
	auto PC = [this]() { return Cast<ARFEPlayerController>(GetWorld()->GetFirstPlayerController()); };
	auto Observer = [this, PC](const FVector& At, const FVector& Target, float Fov)
	{
		ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(At, (Target - At).Rotation());
		Cam->GetCameraComponent()->SetFieldOfView(Fov);
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		PC()->SetViewTarget(Cam);
		PC()->MyHUD->bShowHUD = false;
	};
	auto Own = [this, PC]() { ReleaseAll(); Game->GetDrills()->End(); PC()->SetViewTarget(Me); PC()->MyHUD->bShowHUD = true; PC()->bShowHelp = false; };
	// A line-up on open salt, one of each.
	const FVector Row(2600, 0, 0);
	Shot(TEXT("s01_chorus"), [this, Observer, Row]()
	{
		ARFESiege& G = *Game->GetSiege();
		G.BeginEmpty();
		Place(Map->Bell() + FVector(-150, 0, 0), 180);
		const ERFEFoe Kinds[] = { ERFEFoe::Skirl, ERFEFoe::Weeper, ERFEFoe::Borer, ERFEFoe::Spitter };
		for (int32 i = 0; i < 4; ++i) { G.SpawnAt(Kinds[i], -1, Row + FVector(1500, -500 + i * 330, 0)); }
		Observer(Row + FVector(300, -100, 170), Row + FVector(1300, 0, 90), 62);
	}, 2.4f);
	auto Close = [this, Observer, Row](ERFEFoe Kind, float Settle, float Back, float High)
	{
		Shot(FString::Printf(TEXT("s02_%s"), ARFEFoe::Name(Kind)), [this, Observer, Row, Kind, Back, High]()
		{
			ARFESiege& G = *Game->GetSiege();
			G.BeginEmpty();
			Place(Map->Bell() + FVector(-150, 0, 0), 180);
			const bool bAir = Kind == ERFEFoe::Husher || Kind == ERFEFoe::Skiff;
			const FVector At = bAir ? Map->Reed() + FVector(1500, 0, 850) : Kind == ERFEFoe::Skirl || Kind == ERFEFoe::Borer ? Map->Reed() + FVector(3200, 60, 0) : Map->Reed() + FVector(Kind == ERFEFoe::Anchor ? 4300 : 1500, 60, 0);
			const ARFEFoe* F = G.SpawnAt(Kind, -1, At);
			// Follows the enemy around by looking where it will roughly be.
			Follow0 = F;
			Boom = FVector(Back * 0.8f, Back * 0.62f, High);
			Observer(At + Boom, At + FVector(0, 0, High * 0.6f), 55);
		}, Settle);
	};
	Close(ERFEFoe::Skirl, 3.f, 330.f, 150.f);
	Close(ERFEFoe::Weeper, 4.6f, 400.f, 160.f);
	Close(ERFEFoe::Borer, 5.f, 440.f, 230.f);
	Close(ERFEFoe::Husher, 5.f, 520.f, -60.f);
	Close(ERFEFoe::Strider, 4.f, 560.f, 230.f);
	Close(ERFEFoe::Anchor, 9.f, 820.f, 330.f);
	Close(ERFEFoe::Skiff, 5.f, 560.f, 0.f);
	Shot(TEXT("s03_squad_inside"), [this, Observer]()
	{
		Follow0 = nullptr;
		ARFESiege& G = *Game->GetSiege();
		G.Begin(ERFEDifficulty::Medium);
		G.SetClock(3.f);
		Place(Map->Bell() + FVector(-150, 0, 0), 180);
		G.Recruit(ERFEKit::Patcher)->Station(-1);
		G.Recruit(ERFEKit::Scorcher)->Station(-1);
		Map->Site(-1)->Hit(12.f, Map->Reed() + FVector(0, -380, 100));
		Observer(Map->Reed() + FVector(-245, 230, 205), Map->Reed() + FVector(180, -120, 120), 82);
	}, 11.f);
	Shot(TEXT("s04_soldier"), [this, Observer]()
	{
		// One of each kit, out on the salt in front of Reed.
		ARFESiege& G = *Game->GetSiege();
		G.BeginEmpty();
		const ERFEKit Kits[] = { ERFEKit::Scorcher, ERFEKit::Rattler, ERFEKit::Patcher };
		for (int32 i = 0; i < 3; ++i)
		{
			const FVector At = Map->Reed() + FVector(800.f + 60.f * (i == 1), -130.f + 130.f * i, 0);
			ARFETrooper* M = G.Recruit(Kits[i]);
			M->Station(-1);
			M->Eject(At);
			M->SetActorRotation(FRotator(0, 14.f - 14.f * i, 0));
			M->Give(ERFEOrder::Hold, At);
		}
		Observer(Map->Reed() + FVector(1210, 60, 150), Map->Reed() + FVector(820, 0, 108), 58);
	}, 1.4f);
	Shot(TEXT("s04b_soldier_backs"), [this, Observer]() { Observer(Map->Reed() + FVector(470, -60, 185), Map->Reed() + FVector(820, 0, 108), 62); }, 0.6f);
	Shot(TEXT("s05_barracks"), [this, Observer]() { ARFESiege& G = *Game->GetSiege(); G.BeginEmpty(); G.Reinforce(); G.Reinforce(); G.Reinforce(); Observer(FVector(-1250, 700, 300), FVector(-2700, 0, 170), 62); }, 1.6f);
	Shot(TEXT("s06_view_slit"), [this, Own]()
	{
		Own();
		Game->GetSiege()->Begin(ERFEDifficulty::Medium);
		Game->GetSiege()->SetClock(3.f);
		Place(Map->Reed() + FVector(205, -90, 0), 0);
		Press(EKeys::V);
	}, 9.f);
	Shot(TEXT("s07_view_outside"), [this, Own]()
	{
		Own();
		Game->GetSiege()->Begin(ERFEDifficulty::Medium);
		Game->GetSiege()->ToPart(ERFEPart::Both);
		Map->Site(-1)->Install();
		Map->Site(-1)->Hit(75.f, Map->Reed() + FVector(300, 100, 100));
		Place(Map->Reed() + FVector(500, -900, 0), 12);
	}, 6.5f);
	Shot(TEXT("s08_orders"), [this, Own]()
	{
		Own();
		ARFESiege& G = *Game->GetSiege();
		G.BeginEmpty();
		Game->Upgrades = 1;
		for (int32 i = 0; i < 3; ++i) { G.Recruit(i == 2 ? ERFEKit::Scorcher : ERFEKit::Rattler)->Station(-1); }
		Place(Map->Reed() + FVector(-120, 60, 0), -20);
		for (const ARFETrooper* M : G.GetSquad()) { if (M->IsAlive()) { LookAt(M->Chest()); } }
		Press(EKeys::T);
	}, 0.7f);
	Shot(TEXT("s09_patcher_marks"), [this, Own]()
	{
		Own();
		ARFESiege& G = *Game->GetSiege();
		G.BeginEmpty();
		Me->Kit->Equip(ERFEKit::Patcher);
		Map->Site(-1)->Install();
		Map->Site(-1)->Hit(120.f, Map->Reed() + FVector(300, -100, 100));
		const ARFEPatch& P = *Map->Site(-1)->WorstPatch();
		Place(P.GetActorLocation() + P.GetActorForwardVector() * 210.f + FVector(0, 60, -P.GetActorLocation().Z), 180);
		LookAt(P.GetActorLocation());
		Press(EKeys::LeftMouseButton);
	}, 1.2f);
	Shot(TEXT("s10_wreck"), [this, Own]()
	{
		Own();
		ARFESiege& G = *Game->GetSiege();
		G.BeginEmpty();
		Map->Site(-1)->Hit(300.f, Map->Reed());
		Place(Map->Reed() + FVector(-1150, 500, 0), -22);
	}, 3.f);
	Shot(TEXT("s11_overview"), [this, Observer]()
	{
		Me->Kit->Equip(ERFEKit::Rattler);
		Game->GetSiege()->Begin(ERFEDifficulty::Medium);
		Game->GetSiege()->ToPart(ERFEPart::Both);
		Observer(Map->Reed() + FVector(1500, -1500, 520), Map->Reed() + FVector(200, 200, 100), 65);
	}, 27.f);
	auto Gun = [this, Observer](const TCHAR* Name, const FVector& Eye, const FVector& Mid, float Fov, float Settle)
	{
		Shot(Name, [this, Observer, Eye, Mid, Fov]()
		{
			ARFESiege& G = *Game->GetSiege();
			G.Begin(ERFEDifficulty::Medium);
			G.ToPart(ERFEPart::Both, 7.f);
			G.CallCannon();
			const FVector At = G.GetCannon()->GetActorLocation();
			Observer(At + Eye, At + Mid, Fov);
		}, Settle);
	};
	Gun(TEXT("c01_airship"), FVector(1500, 1500, 260), FVector(0, 0, 1500), 80, 6.6f);
	Gun(TEXT("c02_unfold"), FVector(620, 560, 190), FVector(0, 0, 150), 60, 10.2f);
	Gun(TEXT("c03_cannon"), FVector(560, 520, 210), FVector(0, 0, 150), 58, 13.5f);
	Gun(TEXT("c04_behind"), FVector(-900, 420, 330), FVector(1200, 0, 90), 72, 17.f);
	Shot(TEXT("c05_plot"), [this, Own]() { Own(); ARFESiege& G = *Game->GetSiege(); G.BeginEmpty(); G.AllowOutpost(); Me->Kit->Equip(ERFEKit::Patcher); Place(G.GetPlots()[0]->GetActorLocation() + FVector(-520, -160, 0), 16); Look(16, -9); }, 1.2f);
	Shot(TEXT("c06_outpost"), [this, Observer]() { ARFESiege& G = *Game->GetSiege(); G.BeginEmpty(); G.AllowOutpost(); G.GetPlots()[0]->Raise(); for (int32 i = 0; i < 4; ++i) { ARFETrooper* M = G.Recruit(i == 1 ? ERFEKit::Scorcher : ERFEKit::Rattler); M->Appear(G.GetPlots()[0]->Rear() + FVector(0, i * 40, 0), ERFEOrder::Outpost); M->Give(ERFEOrder::Outpost); } const FVector At = G.GetPlots()[0]->GetActorLocation(); Observer(At + FVector(760, -620, 280), At + FVector(0, 0, 110), 60); }, 4.f);
	Shot(TEXT("c07_outpost_in"), [this, Own]() { Own(); Me->Kit->Equip(ERFEKit::Rattler); Game->GetSiege()->SetClock(80.f); Place(Game->GetSiege()->GetPlots()[0]->GetActorLocation() + FVector(-330, 60, 0), -4); Look(-4, -3); }, 1.2f);
	Shot(TEXT("d01_radio"), [this, Own]() { Own(); ARFESiege& G = *Game->GetSiege(); G.Begin(ERFEDifficulty::Medium); G.SetClock(80.f); for (int32 i = 0; i < 6; ++i) { G.Reinforce(); } Place(Map->Reed() + FVector(-900, 60, 0), 0); G.SetRadio(true); G.RadioStep(1); G.RadioStep(5); }, 1.f);
	Shot(TEXT("d02_training"), [this, Own]() { Own(); Game->StartTraining(); for (int32 i = 0; i < 6; ++i) { Game->GetDrills()->Skip(); } Me->Kit->Equip(ERFEKit::Patcher); Place(Map->Reed() + FVector(-400, -60, 0), 158); }, 1.5f);
	Shot(TEXT("d03_low"), [this, Own]() { Own(); Me->Kit->Equip(ERFEKit::Rattler); ARFESiege& G = *Game->GetSiege(); G.Begin(ERFEDifficulty::Medium); G.ToPart(ERFEPart::Both, 7.f); Place(Map->Reed() + FVector(500, -900, 0), 10); Me->TakeSpike(82.f, FVector(4000, -4000, 100)); Me->Splash(RFEColor::Coral(), 1.f); }, 1.f);
	Shot(TEXT("d04_countdown"), [this, Own]() { Own(); Me->Kit->Equip(ERFEKit::Rattler); ARFESiege& G = *Game->GetSiege(); G.Begin(ERFEDifficulty::Medium); G.SetClock(G.PartStart(ERFEPart::Lethari) - 3.f); Place(Map->Reed() + FVector(205, -90, 0), 0); Press(EKeys::V); }, 3.f);
	// The same cameras before and after every change to the look.
	Shot(TEXT("g01_bunker"), [this, Observer]() { ARFESiege& G = *Game->GetSiege(); G.BeginEmpty(); for (int32 i = 0; i < 4; ++i) { G.Recruit(i == 3 ? ERFEKit::Scorcher : ERFEKit::Rattler)->Station(-1); } Observer(Map->Reed() + FVector(980, 760, 190), Map->Reed() + FVector(120, 20, 170), 62); }, 1.5f);
	Shot(TEXT("g05_flank_crack"), [this, Own]() { Own(); ARFESiege& G = *Game->GetSiege(); G.BeginEmpty(); Me->Kit->Equip(ERFEKit::Patcher); Map->Site(-1)->Hit(30.f, Map->Reed() + FVector(110, -380, 105)); Place(Map->Reed() + FVector(110, -610, 0), 90); Look(90, -8); }, 1.f);
	Shot(TEXT("g02_bunker_back"), [this, Observer]() { Observer(Map->Reed() + FVector(-1050, -620, 230), Map->Reed() + FVector(-100, 0, 170), 62); }, 0.6f);
	Shot(TEXT("g03_pack"), [this, Observer]() { ARFESiege& G = *Game->GetSiege(); G.BeginEmpty(); for (int32 i = 0; i < 16; ++i) { G.SpawnAt(i % 7 == 6 ? ERFEFoe::Weeper : ERFEFoe::Skirl, -1, Map->Reed() + FVector(1500 + (i % 4) * 330, -1750 + (i / 4) * 330 + (i % 3) * 70, 0)); } Observer(Map->Reed() + FVector(760, -1150, 140), Map->Reed() + FVector(2000, -1250, 100), 64); }, 1.4f);
	Shot(TEXT("g04_lethari"), [this, Observer]() { ARFESiege& G = *Game->GetSiege(); G.BeginEmpty(); const ERFEFoe Kinds[] = { ERFEFoe::Strider, ERFEFoe::Anchor, ERFEFoe::Strider }; for (int32 i = 0; i < 3; ++i) { G.SpawnAt(Kinds[i], -1, Map->Reed() + FVector(2100, -420 + i * 420, 0)); } Observer(Map->Reed() + FVector(1300, 60, 150), Map->Reed() + FVector(2100, 0, 170), 60); }, 1.0f);
	// The last wave through the player's own eyes.
	auto Fray = [this, Own](const TCHAR* Name, const FVector& At, float Yaw, float Pitch, ERFEPart Part, float Settle, bool bPeek)
	{
		Shot(Name, [this, Own, At, Yaw, Pitch, Part, bPeek]()
		{
			Own();
			ARFESiege& G = *Game->GetSiege();
			G.Begin(ERFEDifficulty::Medium);
			while (G.Alive() < 15 && G.Reinforce()) {}
			G.ToPart(Part);
			Place(At, Yaw);
			Look(Yaw, Pitch);
			if (bPeek) { Press(EKeys::V); }
			Press(EKeys::LeftMouseButton);
		}, Settle);
	};
	Fray(TEXT("s15_slit_fight"), FVector(205, -2340, 0), -4, -4, ERFEPart::Both, 15.f, true);
	Fray(TEXT("s16_road_fight"), FVector(-180, -900, 240), -52, -12, ERFEPart::Both, 18.f, false);
	Fray(TEXT("s17_lethari_fight"), FVector(205, -2340, 0), 0, -1, ERFEPart::Lethari, 14.f, true);
	Shot(TEXT("d05_start"), [this, Own, PC]() { Own(); Game->StartPractice(); PC()->Open(ARFEPlayerController::EScreen::Start); }, 0.6f);
	Shot(TEXT("d06_controls"), [PC]() { PC()->Open(ARFEPlayerController::EScreen::Pause); PC()->Open(ARFEPlayerController::EScreen::Controls); }, 0.6f);
	Shot(TEXT("s14_end"), [this, PC]() { PC()->Open(ARFEPlayerController::EScreen::None); Game->StartSiege(); Game->GetSiege()->ToPart(ERFEPart::Boss, -0.3f); }, 0.5f);
	Shot(TEXT("s14b_end"), [this]() { if (ARFEGlut* B0 = Game->GetSiege()->GetBoss()) { B0->ApplyHit(1.e6f, false); } }, 9.f);
	// Iteration five.
	auto Closer = [this, Observer](ERFEFoe Kind, const FVector& From, const FVector& Eye, float Settle, float Rain, float Fog)
	{
		Shot(FString::Printf(TEXT("m01_%s"), ARFEFoe::Name(Kind)), [this, Observer, Kind, From, Eye, Rain, Fog]()
		{
			ARFESiege& G = *Game->GetSiege();
			G.BeginEmpty();
			G.GetWeather()->Jump(Rain, Fog, 0.f, 1.f);
			Place(Map->Bell() + FVector(-150, 0, 0), 180);
			const FVector At = Map->Reed() + From;
			Follow0 = G.SpawnAt(Kind, -1, At);
			Boom = Eye;
			Observer(At + Eye, At + FVector(0, 0, Eye.Z * 0.5f), 58);
		}, Settle);
	};
	Closer(ERFEFoe::Shrike, FVector(1500, 0, 900), FVector(-420, 330, -120), 4.f, 0.4f, 0.f);
	Closer(ERFEFoe::Sliver, FVector(2600, 60, 0), FVector(-330, 260, 190), 4.f, 0.8f, 0.3f);
	Closer(ERFEFoe::Nest, FVector(2700, 0, 0), FVector(-820, 420, 330), 9.f, 0.5f, 0.2f);
	Closer(ERFEFoe::Glut, FVector(3300, 0, 0), FVector(-1250, 520, 330), 9.f, 0.9f, 0.3f);
	auto Scene = [this, Own](const TCHAR* Name, const FVector& At, float Yaw, float Pitch, ERFEPart Part, float Into, float Settle, int32 Surprise, bool bPeek, TFunction<void()> Also)
	{
		Shot(Name, [this, Own, At, Yaw, Pitch, Part, Into, Surprise, bPeek, Also]()
		{
			Own();
			Follow0 = nullptr;
			ARFESiege& G = *Game->GetSiege();
			G.Surprises = Surprise;
			G.Begin(ERFEDifficulty::Medium);
			G.Surprises = -1;
			while (G.Alive() < 13 && G.Reinforce()) {}
			G.ToPart(Part, Into);
			Me->Kit->Equip(ERFEKit::Rattler);
			Place(At, Yaw);
			Look(Yaw, Pitch);
			if (bPeek) { Press(EKeys::V); }
			if (Also) { Also(); }
		}, Settle);
	};
	const FVector Slit(205, -2340, 0);
	Scene(TEXT("m02_storm"), Slit, 24, 0, ERFEPart::Storm, 2.f, 13.f, 1, true, nullptr);
	Scene(TEXT("m03_dropship"), FVector(-250, -900, 240), 32, -6, ERFEPart::Dropship, -9.f, 17.f, 0, false, nullptr);
	Scene(TEXT("m04_air"), FVector(-420, -2900, 0), 34, 17, ERFEPart::Air, 0.f, 9.f, 0, false, [this]() { for (ARFETurret* X : Game->GetSiege()->GetTurrets()) { X->Raise(); } });
	Scene(TEXT("m05_nest"), Slit, 0, 0, ERFEPart::Nest, 0.f, 14.f, 2, true, nullptr);
	Scene(TEXT("m06_dark"), Slit, 0, 0, ERFEPart::Dark, 1.f, 9.f, 0, true, nullptr);
	Scene(TEXT("m07_flare"), Slit, 0, 6, ERFEPart::Dark, 14.f, 5.f, 0, true, [this]() { ARFEWeather* X = Game->GetSiege()->GetWeather(); X->Flare(Map->Reed() + FVector(0, 0, 420), Map->Reed() + FVector(2100, 500, 0)); });
	Scene(TEXT("m08_boss"), Slit, 0, 2, ERFEPart::Boss, 0.f, 20.f, 0, true, nullptr);
	Scene(TEXT("m09_gun"), FVector(0, 0, 0), 0, 0, ERFEPart::Swarm, 14.f, 7.f, 0, false, [this]() { ARFEOutpost* P = Game->GetSiege()->GetPlots()[0]; P->Raise(); Me->Mount(P->GetGun()); Look(6, -2); Press(EKeys::LeftMouseButton); });
	Scene(TEXT("m10_puddles"), FVector(-60, -1100, 0), 20, -12, ERFEPart::Both, -8.f, 4.f, 0, false, nullptr);
	Shot(TEXT("m11_bolt"), [this]() { Look(0, 3); Game->GetSiege()->GetWeather()->Strike(); }, 0.17f);
	Shot(TEXT("m12_turret"), [this, Observer]() { ARFESiege& G = *Game->GetSiege(); G.BeginEmpty(); G.AllowOutpost(); G.GetTurrets()[1]->Raise(); G.GetTurrets()[0]->Raise(); G.SpawnAt(ERFEFoe::Shrike, -1, Map->Reed() + FVector(3500, 300, 1200)); const FVector At = G.GetTurrets()[1]->GetActorLocation(); Observer(At + FVector(560, 420, 210), At + FVector(0, 0, 180), 58); }, 1.6f);
	Shot(TEXT("m13_ship"), [this, Observer]() { ARFESiege& G = *Game->GetSiege(); G.BeginEmpty(); G.GetDropship()->Call(); const FVector At = G.GetDropship()->GetActorLocation(); Observer(At + FVector(900, 760, 330), At + FVector(0, 0, 170), 62); }, 11.f);
	Shot(TEXT("m14_mast"), [this, Observer]() { ARFESiege& G = *Game->GetSiege(); G.BeginEmpty(); G.GetWeather()->Jump(1.f, 0.5f, 1.f, 1.f); G.GetMast()->Begin(70.f); const FVector At = G.GetMast()->GetActorLocation(); Observer(At + FVector(620, 520, 190), At + FVector(0, 0, 290), 66); }, 2.f);
}
