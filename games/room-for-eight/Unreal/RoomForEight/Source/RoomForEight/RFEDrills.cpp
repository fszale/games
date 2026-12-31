#include "RFEDrills.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFELane.h"
#include "RFESiege.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFETrooper.h"
#include "RFETuning.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	ARFEGameMode* GameOf(const AActor* A) { return A->GetWorld()->GetAuthGameMode<ARFEGameMode>(); }
	ARFESoldier* PlayerOf(const AActor* A) { return Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(A, 0)); }
}

ARFEDrills::ARFEDrills() { PrimaryActorTick.bCanEverTick = true; }

void ARFEDrills::Begin()
{
	Step = -1;
	Praised = 100.f;
	GameOf(this)->GetSiege()->BeginEmpty();
	Next();
}

void ARFEDrills::End() { Step = -1; Man = nullptr; }

void ARFEDrills::Skip() { if (IsOn()) { Next(); } }

void ARFEDrills::Next()
{
	ARFESiege& G = *GameOf(this)->GetSiege();
	for (ARFEFoe* F : G.GetFoes()) { if (F->IsUp()) { F->SetDormant(true); } }
	++Step;
	Age = 0.f;
	if (Step < Count) { Prepare(); }
	else { URFEProfile::Get().bTrained = true; if (!FParse::Param(FCommandLine::Get(), TEXT("RFETest"))) { URFEProfile::Get().SaveConfig(); } }
}

void ARFEDrills::Prepare()
{
	ARFEGameMode& Game = *GameOf(this);
	ARFESiege& G = *Game.GetSiege();
	const FVector R = Game.GetMap()->Reed();
	auto Pack = [&](int32 N, float Far, float Wide)
	{
		Wanted = N;
		for (int32 i = 0; i < N; ++i) { G.SpawnAt(ERFEFoe::Skirl, -1, R + FVector(Far + (i % 2) * 110.f, (i - (N - 1) * 0.5f) * Wide, 0)); }
	};
	auto Helper = [&]()
	{
		if (Man && Man->IsAlive()) { return; }
		Man = G.Recruit(ERFEKit::Rattler);
		Man->Appear(R + FVector(-620, 60, 0), ERFEOrder::Hold);
		Man->Give(ERFEOrder::Hold, R + FVector(-620, 60, 0));
	};
	if (Step == Shoot) { Pack(3, 2800, 240); }
	if (Step == Throw) { Pouch = PlayerOf(this)->Kit->GetGrenades(); Pack(6, 3200, 110); }
	if (Step == Weld) { Worked = 0.f; Game.GetMap()->Site(-1)->Hit(35.f, R + FVector(280, 60, 120)); }
	if (Step == Mend) { Helper(); Man->Hurt(70.f, R); }
	if (Step == Burn) { Pack(4, 2600, 200); }
	if (Step == Send || Step == Radio) { Helper(); Man->Patch(100.f); Man->Give(ERFEOrder::Hold, R + FVector(-620, 60, 0)); G.SelectThis(nullptr); }
}

int32 ARFEDrills::Left() const { return GameOf(this)->GetSiege()->CountUp(); }

bool ARFEDrills::Passed() const
{
	const ARFEGameMode& Game = *GameOf(this);
	const ARFESiege& G = *Game.GetSiege();
	const ARFESoldier* Me = PlayerOf(this);
	if (!Me || Age < 0.5f) { return false; }
	switch (Step)
	{
	case Move: return Me->Feet().X > Game.GetMap()->Reed().X + 150.f && Me->GetShelter() == -1;
	case Peek: return Me->GetPeekAlpha() > 0.95f;
	case Shoot: return Left() == 0;
	case Throw: return Me->Kit->GetGrenades() < Pouch && Age > 3.f && Left() <= 3;
	case Swap: return Me->Kit->GetKind() == ERFEKit::Patcher;
	case Weld: return Worked > 4.f || Game.GetMap()->Site(-1)->StructureAlpha() > 0.95f;
	case Mend: return Man && Man->GetHealth() >= 100.f;
	case Burn: return Me->Kit->GetKind() == ERFEKit::Scorcher && Left() == 0;
	case Send: return Man && Man->GetOrder() == ERFEOrder::Bell;
	case Radio: return Man && Man->GetOrder() == ERFEOrder::Reed && G.RadioOrders > 0;
	default: return false;
	}
}

float ARFEDrills::Alpha() const
{
	const ARFESoldier* Me = PlayerOf(this);
	if (!Me) { return -1.f; }
	if (Step == Shoot || (Step == Burn && Me->Kit->GetKind() == ERFEKit::Scorcher)) { return 1.f - static_cast<float>(Left()) / FMath::Max(1, Wanted); }
	if (Step == Weld) { return FMath::Clamp(Worked / 4.f, 0.f, 1.f); }
	if (Step == Mend && Man) { return Man->GetHealth() / 100.f; }
	return -1.f;
}

FString ARFEDrills::Title() const
{
	static const TCHAR* const Names[] = { TEXT("GET TO THE WALL"), TEXT("LOOK OUT"), TEXT("RATTLER"), TEXT("GRENADE"), TEXT("SWAP KIT"), TEXT("REPAIR"), TEXT("PATCH A SOLDIER"), TEXT("SCORCHER"), TEXT("GIVE AN ORDER"), TEXT("THE RADIO") };
	return IsDone() ? FString(TEXT("TRAINING DONE")) : FString::Printf(TEXT("%d OF %d   %s"), Step + 1, static_cast<int32>(Count), Names[Step]);
}

FString ARFEDrills::Words() const
{
	const URFEProfile& P = URFEProfile::Get();
	auto K = [&P](ERFEAction A) { return P.KeyName(A); };
	const ARFESoldier* Me = PlayerOf(this);
	const ERFEKit Has = Me ? Me->Kit->GetKind() : ERFEKit::Rattler;
	switch (Step)
	{
	case Move: return FString::Printf(TEXT("Walk up to a firing slit in the front wall with %s %s %s %s"), *K(ERFEAction::Forward), *K(ERFEAction::Left), *K(ERFEAction::Back), *K(ERFEAction::Right));
	case Peek: return FString::Printf(TEXT("%s %s to lean up and look out. Behind the wall nothing can hit you"), P.bPeekToggle ? TEXT("Press") : TEXT("Hold"), *K(ERFEAction::Peek));
	case Shoot: return FString::Printf(TEXT("Three Skirls. Lean up and break them. %s fires, %s aims, %s reloads"), *K(ERFEAction::Fire), *K(ERFEAction::Alternate), *K(ERFEAction::Reload));
	case Throw: return FString::Printf(TEXT("A pack. Lean up, aim a little over them and press %s"), *K(ERFEAction::Grenade));
	case Swap: return FString::Printf(TEXT("Behind you is a rack marked PATCHER. Hold %s there for three seconds. Nothing can hurt you while you swap"), *K(ERFEAction::Interact));
	case Weld: return FString::Printf(TEXT("The wall is cracked. Follow the amber marks, point at one and hold %s. From outside it goes twice as fast"), *K(ERFEAction::Fire));
	case Mend: return FString::Printf(TEXT("%s is hurt, just outside the back door. Walk up close and hold %s. Work like this also earns the siege cannon"), Man ? *Man->Called() : TEXT("Someone"), *K(ERFEAction::Fire));
	case Burn: return Has == ERFEKit::Scorcher ? FString::Printf(TEXT("Go out and meet them. Hold %s in short bursts, up to 8 metres. It cools by itself, faster with %s"), *K(ERFEAction::Fire), *K(ERFEAction::Reload)) : FString(TEXT("Now swap to the SCORCHER from its rack. Skirls are on the way"));
	case Send: return FString::Printf(TEXT("Point at %s behind the bunker and press %s, then %s to send them to Bell"), Man ? *Man->Called() : TEXT("a soldier"), *K(ERFEAction::Order), *K(ERFEAction::OrderBell));
	case Radio: return FString::Printf(TEXT("Anyone can be reached by radio. Press %s, pick a name with the mouse wheel, then %s to call them back to Reed"), *K(ERFEAction::Radio), *K(ERFEAction::OrderReed));
	default: return TEXT("That is all of it. Press Enter to defend the crossing, or stay and try things");
	}
}

void ARFEDrills::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Praised += DeltaSeconds;
	if (!IsOn() || IsDone()) { return; }
	Age += DeltaSeconds;
	ARFEGameMode& Game = *GameOf(this);
	const ARFESoldier* Me = PlayerOf(this);
	if (Me && Me->Kit->IsWelding() && !Me->Kit->IsMending()) { Worked += DeltaSeconds; }
	// Missed grenades and lost helpers come back, so no lesson can get stuck.
	if (Step == Throw && Me && Age > 6.f && Left() > 3 && Me->Kit->GetGrenades() == 0) { Me->Kit->Equip(ERFEKit::Rattler); Pouch = Me->Kit->GetGrenades(); }
	if (Step == Throw && Me && Age > 3.f && Left() == 0 && Me->Kit->GetGrenades() >= Pouch) { Prepare(); Age = 0.f; }
	if (Step >= Mend && Step != Burn && (!Man || !Man->IsAlive())) { Prepare(); }
	if (Passed())
	{
		Praised = 0.f;
		ARFEFx::Play2D(this, TEXT("S_Ready"), 0.6f);
		Next();
	}
}
