#include "RFESiege.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFELane.h"
#include "RFELethari.h"
#include "RFEMonsters.h"
#include "RFEWeather.h"
#include "RFEWorks.h"
#include "RFEOutwork.h"
#include "RFEVoices.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFETuning.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* const Names[] = { TEXT("Ansa"), TEXT("Brook"), TEXT("Cade"), TEXT("Dunya"), TEXT("Emre"), TEXT("Fenn"), TEXT("Gita"), TEXT("Holt"), TEXT("Iven"), TEXT("Joss"), TEXT("Kemi"), TEXT("Lark"),
		TEXT("Moss"), TEXT("Nadi"), TEXT("Orrin"), TEXT("Pell"), TEXT("Quill"), TEXT("Rune"), TEXT("Sable"), TEXT("Tarn"), TEXT("Umber"), TEXT("Vesna"), TEXT("Wick"), TEXT("Yarrow"), TEXT("Zuri"), TEXT("Ash"), TEXT("Birk"), TEXT("Corin"), TEXT("Dell"), TEXT("Esk") };
	ARFEGameMode* GameOf(const AActor* A) { return A->GetWorld()->GetAuthGameMode<ARFEGameMode>(); }
	void Say(const AActor* A, const FString& Line, const FLinearColor& Color) { if (ARFEGameMode* G = GameOf(A)) { G->Say(Line, Color); } }
}

ARFESiege::ARFESiege()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARFESiege::Setup(ARFESingingCut* InMap)
{
	Map = InMap;
	const FRFENav& Ways = Map->Ways();
	for (const int32 Side : { -1, 1 })
	{
		const FVector C = Map->Center(Side);
		TArray<int32> Ring;
		// Everything just outside the walls, apart from the back, so attackers come round to the front and sides.
		for (float X = -250.f; X <= 460.f; X += 100.f) { for (const float Y : { -470.f, 470.f }) { if (Ways.IsOpen(C + FVector(X, Y, 0))) { Ring.AddUnique(Ways.NodeAt(C + FVector(X, Y, 0))); } } }
		for (float Y = -400.f; Y <= 400.f; Y += 100.f) { if (Ways.IsOpen(C + FVector(430, Y, 0))) { Ring.AddUnique(Ways.NodeAt(C + FVector(430, Y, 0))); } }
		Rings[Side > 0 ? 1 : 0] = Ring;
		auto Slot = [&](const FVector& At) { if (Ways.IsOpen(C + At)) { Slots.Add({ C + At, Side, nullptr }); } };
		for (float Y = -330.f; Y <= 340.f; Y += 132.f) { Slot(FVector(440, Y, 0)); }
		for (float X = -230.f; X <= 240.f; X += 150.f) { for (const float Y : { -485.f, 485.f }) { Slot(FVector(X, Y, 0)); } }
		for (int32 i = 0; i < 8; ++i)
		{
			UStaticMeshComponent* Step = RFEParts::Asset(this, RootComponent, TEXT("SM_Step"), PostAt(Side, i).GetLocation() - FVector(0, 0, 45), PostAt(Side, i).Rotator(), FVector(1, 1, 1.5f));
			Steps.Add(Step);
		}
	}
	Remap();
	Cannon = GetWorld()->SpawnActor<ARFECannon>(FVector(0, 0, 0), FRotator::ZeroRotator);
	Cannon->Setup(this);
	// Three marked plots for one outpost: before each bunker, and by the foot of the high road.
	const TPair<FVector, const TCHAR*> Wanted[] = { { Map->Reed() + FVector(1800, 350, 0), TEXT("in front of Reed") }, { Map->Bell() + FVector(1500, -250, 0), TEXT("in front of Bell") }, { FVector(700, 0, 0), TEXT("by the high road") } };
	for (const auto& W : Wanted)
	{
		FVector Best = W.Key;
		float BestGap = 1.e9f;
		for (float X = -500.f; X <= 500.f; X += 100.f)
		{
			for (float Y = -500.f; Y <= 500.f; Y += 100.f)
			{
				const FVector Try = W.Key + FVector(X, Y, 0);
				bool bClear = true;
				for (float A = -400.f; A <= 330.f && bClear; A += 90.f) { for (float B = -340.f; B <= 340.f && bClear; B += 85.f) { bClear = Ways.IsOpen(Try + FVector(A, B, 0)); } }
				for (const ARFEBurrow* H : Map->Holes) { bClear &= FVector::Dist2D(H->GetActorLocation(), Try) > 520.f; }
				if (const float Gap = FVector::Dist2D(Try, W.Key); bClear && Gap < BestGap) { Best = Try; BestGap = Gap; }
			}
		}
		ARFEOutpost* P = GetWorld()->SpawnActor<ARFEOutpost>(Best, FRotator::ZeroRotator);
		P->Setup(this, W.Value);
		Plots.Add(P);
		UE_LOG(LogRFE, Display, TEXT("Outpost plot %s at %.0f %.0f%s"), W.Value, Best.X, Best.Y, BestGap > 1.e8f ? TEXT(", NOT CLEAR") : TEXT(""));
	}
	// Two turret plots beside each bunker, one at each front corner.
	for (const int32 Side : { -1, 1 })
	{
		for (const float Y : { -760.f, 760.f })
		{
			ARFETurret* T = GetWorld()->SpawnActor<ARFETurret>(FindClear(Map->Center(Side) + FVector(120, Y, 0), 190.f, 600.f, 380.f), FRotator::ZeroRotator);
			T->Setup(this, Side);
			Turrets.Add(T);
			UE_LOG(LogRFE, Display, TEXT("Turret plot at %.0f %.0f"), T->GetActorLocation().X, T->GetActorLocation().Y);
		}
	}
	Drop = GetWorld()->SpawnActor<ARFEDropship>(FindClear(FVector(900, 0, 0), 430.f, 1500.f, 720.f), FRotator::ZeroRotator);
	Drop->Setup(this);
	Mast = GetWorld()->SpawnActor<ARFEMast>(FindClear(FVector(500, 500, 0), 220.f, 1300.f, 600.f), FRotator::ZeroRotator);
	Mast->Setup(this);
	UE_LOG(LogRFE, Display, TEXT("Dropship at %.0f %.0f, mast at %.0f %.0f"), Drop->GetActorLocation().X, Drop->GetActorLocation().Y, Mast->GetActorLocation().X, Mast->GetActorLocation().Y);
	Weather = GetWorld()->SpawnActor<ARFEWeather>();
	Weather->Setup(Map);
	Weather->Jump(0.15f, 0.12f, 0.f, 0.55f);
	for (int32 i = 0; i < 26; ++i)
	{
		UStaticMeshComponent* Look = RFEParts::Add(this, RootComponent, ERFEShape::Cylinder, FVector::ZeroVector, FVector(240, 240, 4), FRotator::ZeroRotator, RFEParts::Skin(TEXT("M_Acid")));
		Look->SetCastShadow(false);
		Look->SetVisibility(false);
		PoolLooks.Add(Look);
		Pools.AddDefaulted();
	}
	Marker = RFEParts::Add(this, RootComponent, ERFEShape::Cylinder, FVector::ZeroVector, FVector(90, 90, 3), FRotator::ZeroRotator, RFEParts::Material(this, RFEColor::Mint(), 3.f));
	Marker->SetVisibility(false);
	// Everyone the night can need is built now, so nothing hitches mid-fight.
	const int32 Want[] = { 46, 8, 5, 5, 3, 14, 8, 1, 1, 7, 3, 4 };
	for (int32 k = 0; k < static_cast<int32>(ERFEFoe::Count); ++k) { for (int32 i = 0; i < Want[k]; ++i) { Grab(static_cast<ERFEFoe>(k)); } }
	UE_LOG(LogRFE, Display, TEXT("Siege: %d enemies waiting, %d places at the walls"), Foes.Num(), Slots.Num());
}

FVector ARFESiege::FindClear(const FVector& Near, float Room, float Reach, float Apart) const
{
	const FRFENav& Ways = Map->Ways();
	FVector Best = Near;
	float Least = 1.e9f;
	for (float X = -Reach; X <= Reach; X += 100.f)
	{
		for (float Y = -Reach; Y <= Reach; Y += 100.f)
		{
			const FVector Try = Near + FVector(X, Y, 0);
			const float Gap = FVector::Dist2D(Try, Near);
			if (Gap >= Least) { continue; }
			bool bClear = Ways.IsOpen(Try);
			for (float R = 90.f; R <= Room && bClear; R += 90.f) { for (int32 i = 0; i < 12 && bClear; ++i) { bClear = Ways.IsOpen(Try + FRotator(0, i * 30.f, 0).Vector() * R); } }
			for (const ARFEBurrow* H : Map->Holes) { bClear &= FVector::Dist2D(H->GetActorLocation(), Try) > Room + 160.f; }
			if (Apart > 0.f)
			{
				for (const ARFEOutpost* P : Plots) { bClear &= FVector::Dist2D(P->GetActorLocation(), Try) > Apart; }
				for (const ARFETurret* T : Turrets) { bClear &= FVector::Dist2D(T->GetActorLocation(), Try) > Apart; }
				if (Drop) { bClear &= FVector::Dist2D(Drop->GetActorLocation(), Try) > Apart; }
			}
			if (bClear) { Best = Try; Least = Gap; }
		}
	}
	return Best;
}

void ARFESiege::Remap()
{
	const FRFENav& Ways = Map->Ways();
	for (const int32 Side : { -1, 1 })
	{
		const int32 S = Side > 0 ? 1 : 0;
		Ways.Solve(Rings[S], Walls[S]);
		Ways.Solve({ Ways.NodeAt(Map->Center(Side) + FVector(-470, 0, 0)) }, Doors[S]);
	}
	FieldNode = INDEX_NONE;
}

// The cannon and the outpost

void ARFESiege::Credit(float Seconds)
{
	if (!IsOn()) { return; }
	const float Need = URFETuning::Get().CannonNeed;
	if (bCannonCalled || Work >= Need) { return; }
	Work = FMath::Min(Need, Work + Seconds);
	CreditAge = 0.f;
	if (Work >= Need && Clock < URFETuning::Get().CannonFrom) { ARFEFx::Play2D(this, TEXT("S_Ready"), 0.8f); ARFEVoices::Cue(this, TEXT("CannonEarned")); Say(this, TEXT("Siege cannon earned. The airship comes with the third wave"), RFEColor::Saffron()); }
}

FVector ARFESiege::CannonSpot() const
{
	// Beside the bunker the player is nearest to, on the side away from the trench, so its wall is cover from the gun's own enemies.
	const ARFESoldier* Me = Player();
	const int32 Near = Me && Me->GetActorLocation().Y > 0.f ? 1 : -1;
	const int32 Side = Map->Site(Near)->IsStanding() ? Near : Map->Site(-Near)->IsStanding() ? -Near : Near;
	const FVector C = Map->Center(Side);
	FVector Best = C + FVector(100, Side * 900, 0);
	float Least = 1.e9f;
	for (float X = -300.f; X <= 600.f; X += 100.f)
	{
		for (float Y = 860.f; Y <= 1300.f; Y += 100.f)
		{
			const FVector Try = C + FVector(X, Side * Y, 0);
			bool bClear = true;
			for (int32 i = 0; i < 8 && bClear; ++i) { bClear = Map->Ways().IsOpen(Try + FRotator(0, i * 45.f, 0).Vector() * 230.f); }
			for (const ARFETurret* T : Turrets) { bClear &= FVector::Dist2D(T->GetActorLocation(), Try) > 400.f; }
			if (const float Off = FMath::Abs(X - 100.f) + Y; bClear && Off < Least) { Best = Try; Least = Off; }
		}
	}
	return Best;
}

void ARFESiege::CallCannon()
{
	bCannonCalled = true;
	Work = URFETuning::Get().CannonNeed;
	Cannon->Call(CannonSpot());
}

ARFEOutpost* ARFESiege::GetOutpost() const { for (ARFEOutpost* P : Plots) { if (P->IsStanding()) { return P; } } return nullptr; }

void ARFESiege::OnOutpost(ARFEOutpost* Which, bool bUp)
{
	const FVector C = Which->GetActorLocation();
	if (bUp) { Map->Outposts.AddUnique(Which); } else { Map->Outposts.Remove(Which); }
	Map->Ways().Shut(C + FVector(-240, -285, 0), C + FVector(265, 285, 0), bUp);
	Remap();
	ARFEVoices::Cue(this, bUp ? TEXT("OutpostUp") : TEXT("OutpostDown"));
	if (bUp) { Say(this, FString::Printf(TEXT("Outpost is up %s. It heals, supplies and holds four"), Which->GetPlace()), RFEColor::Mint()); }
	else if (IsOn()) { Say(this, FString::Printf(TEXT("The outpost %s is gone"), Which->GetPlace()), RFEColor::Coral()); }
}

int32 ARFESiege::OutpostsUp() const { int32 N = 0; for (const ARFEOutpost* P : Plots) { N += P->IsStanding(); } return N; }

int32 ARFESiege::OutpostCount(const ARFEOutpost* Which) const
{
	const ARFESoldier* Me = Player();
	int32 N = Me && Which && Which->Holds(Me->Feet()) ? 1 : 0;
	for (const ARFETrooper* T : Squad) { N += T->IsAlive() && T->GetOrder() == ERFEOrder::Outpost && T->GetCamp() == Which; }
	return N;
}

int32 ARFESiege::OutpostIndex(const ARFETrooper& Who) const
{
	int32 N = 0;
	for (const ARFETrooper* T : Squad) { if (T == &Who) { break; } N += T->IsAlive() && T->GetOrder() == ERFEOrder::Outpost && T->GetCamp() == Who.GetCamp(); }
	return N;
}

ARFEOutpost* ARFESiege::PickCamp(const ARFETrooper* Who) const
{
	// Near the player first, since that is usually the one they mean.
	const FVector From = Player() ? Player()->GetActorLocation() : Map->Barracks();
	ARFEOutpost* Best = nullptr;
	float Least = 1.e9f;
	for (ARFEOutpost* P : Plots)
	{
		const bool bOwn = Who && Who->GetOrder() == ERFEOrder::Outpost && Who->GetCamp() == P;
		if (!P->IsStanding() || OutpostCount(P) - (bOwn ? 1 : 0) >= URFETuning::Get().OutpostRoom) { continue; }
		const float Gap = FVector::Dist2D(P->GetActorLocation(), From);
		if (Gap < Least) { Least = Gap; Best = P; }
	}
	return Best;
}

// Turrets

int32 ARFESiege::TurretCount() const { int32 N = 0; for (const ARFETurret* T : Turrets) { N += T->IsStanding(); } return N; }
int32 ARFESiege::AirGroup() const { return 1 + FMath::RoundToInt32(TurretCount() * URFETuning::Get().AirPerTurret); }

ARFETurret* ARFESiege::TurretNear(const FVector& At, float Range) const
{
	ARFETurret* Best = nullptr;
	for (ARFETurret* T : Turrets) { const float Gap = FVector::Dist2D(T->GetActorLocation(), At); if (T->IsStanding() && Gap < Range) { Range = Gap; Best = T; } }
	return Best;
}

void ARFESiege::OnTurret(ARFETurret* Which, bool bUp)
{
	const FVector C = Which->GetActorLocation();
	Map->Ways().Shut(C + FVector(-130, -130, 0), C + FVector(130, 130, 0), bUp);
	Remap();
	ARFEVoices::Cue(this, bUp ? TEXT("TurretUp") : TEXT("TurretDown"));
	const TCHAR* Where = Which->GetSide() < 0 ? TEXT("Reed") : TEXT("Bell");
	if (bUp) { Say(this, FString::Printf(TEXT("Missile turret up by %s, %d of %d. More flyers will come for it"), Where, TurretCount(), Turrets.Num()), RFEColor::Mint()); }
	else if (IsOn()) { Say(this, FString::Printf(TEXT("The missile turret by %s is gone"), Where), RFEColor::Coral()); }
}

// The dropship and the mast

void ARFESiege::OnDropshipDown()
{
	const FVector C = Drop->GetActorLocation();
	Map->Ways().Shut(C + FVector(-320, -230, 0), C + FVector(320, 230, 0), true);
	Remap();
	ARFEVoices::Cue(this, TEXT("DropDown"));
	Say(this, FString::Printf(TEXT("The dropship is down. Keep it whole for %.0f seconds"), URFETuning::Get().DropshipTime), RFEColor::Saffron());
}

void ARFESiege::OnDropship(bool bSafe)
{
	const FVector C = Drop->GetActorLocation();
	Map->Ways().Shut(C + FVector(-320, -230, 0), C + FVector(320, 230, 0), false);
	Remap();
	ARFEVoices::Cue(this, bSafe ? TEXT("DropAway") : TEXT("DropLost"));
	if (!bSafe) { Say(this, TEXT("The dropship is lost, and everything on it"), RFEColor::Coral()); return; }
	for (int32 i = 0; i < 2; ++i) { Reinforce(); }
	if (ARFESoldier* Me = Player()) { for (int32 i = 0; i < 6; ++i) { Me->Kit->Resupply(); } }
	Award(2, TEXT("The dropship is away. Two upgrades and two soldiers"));
}

void ARFESiege::OnMast(bool bHeld)
{
	ARFEVoices::Cue(this, bHeld ? TEXT("MastHeld") : TEXT("MastLost"));
	if (bHeld) { Award(1, TEXT("The mast held through the storm. An upgrade is ready")); }
	else { Say(this, TEXT("The signal mast is down. The dropship has to find us by itself"), RFEColor::Coral()); }
}

void ARFESiege::Award(int32 Count, const FString& Why)
{
	if (ARFEGameMode* Game = GameOf(this)) { Game->Upgrades += Count; }
	ARFEFx::Play2D(this, TEXT("S_Ready"), 0.9f);
	Say(this, Why, RFEColor::Mint());
}

// Training and flares

float ARFESiege::ArmorScale() const { return 1.f - Trained[0] * URFETuning::Get().ArmorPerLevel; }
float ARFESiege::WeldBoost() const { return 1.f + Trained[1] * URFETuning::Get().WeldPerLevel; }
float ARFESiege::AimBoost() const { return 1.f + Trained[2] * URFETuning::Get().AimPerLevel; }

bool ARFESiege::Train(ETrain What)
{
	ARFEGameMode* Game = GameOf(this);
	int32& Level = Trained[static_cast<int32>(What)];
	if (!Game || Game->Upgrades <= 0 || Level >= 2) { ARFEFx::Play2D(this, TEXT("S_Deny"), 0.6f); return false; }
	--Game->Upgrades;
	++Level;
	static const TCHAR* const Said[] = { TEXT("Thicker armor for everyone"), TEXT("Every weld is faster now"), TEXT("Steadier aim for the squad") };
	ARFEFx::Play2D(this, TEXT("S_Rebuilt"), 0.7f, 1.35f);
	Say(this, FString::Printf(TEXT("%s, level %d"), Said[static_cast<int32>(What)], Level), RFEColor::Mint());
	return true;
}

bool ARFESiege::CallFlare(bool bPlayer)
{
	if (!Weather || (bPlayer ? FlareWait : FlareRest) > 0.f) { return false; }
	// Over the closest thing nobody can see, or where the player looks.
	const ARFESoldier* Me = Player();
	const FVector Eye = Me ? Me->GetPawnViewLocation() : Map->Center(-1);
	FVector Over = Eye + (Me ? Me->GetControlRotation().Vector().GetSafeNormal2D() : FVector::ForwardVector) * 2600.f;
	if (!bPlayer)
	{
		float Least = 7000.f;
		bool bAny = false;
		for (const int32 Side : { -1, 1 })
		{
			const FVector C = Map->Center(Side) + FVector(0, 0, 250);
			for (const ARFEFoe* F : Foes)
			{
				const float Gap = FVector::Dist2D(F->GetActorLocation(), C);
				if (F->IsActive() && Gap < Least && F->IsUnseen(C)) { Least = Gap; Over = F->GetActorLocation(); bAny = true; }
			}
		}
		if (!bAny) { return false; }
	}
	const ARFETrooper* By = nullptr;
	float Near = 1.e9f;
	for (const ARFETrooper* Man : Squad) { const float Gap = FVector::Dist2D(Man->GetActorLocation(), Over); if (Man->IsAlive() && Gap < Near) { Near = Gap; By = Man; } }
	if (!By && !bPlayer) { return false; }
	Weather->Flare(By && !bPlayer ? By->Head() + FVector(0, 0, 60) : Eye + FVector(0, 0, 60), Over);
	if (bPlayer) { FlareWait = URFETuning::Get().FlareCall; }
	FlareRest = bPlayer ? URFETuning::Get().FlareRestMin : FMath::FRandRange(URFETuning::Get().FlareRestMin, URFETuning::Get().FlareRestMax);
	ARFEVoices::Cue(this, TEXT("Flare"), By);
	return true;
}

ARFEOutwork* ARFESiege::RaidNear(const FVector& At, float Range) const
{
	ARFEOutwork* Best = nullptr;
	auto Try = [&](ARFEOutwork* W) { if (W && W->IsTarget()) { const float Gap = FVector::Dist2D(At, W->GetActorLocation()); if (Gap < Range) { Range = Gap; Best = W; } } };
	Try(Cannon);
	Try(Drop);
	Try(Mast);
	for (ARFEOutpost* P : Plots) { Try(P); }
	for (ARFETurret* T : Turrets) { Try(T); }
	return Best;
}

int32 ARFESiege::Raiding(const ARFEOutwork* What) const { int32 N = 0; for (const ARFEFoe* F : Foes) { N += F->IsActive() && F->GetRaid() == What; } return N; }

void ARFESiege::HitOutworks(const FVector& At, float Amount)
{
	auto Try = [&](ARFEOutwork* W) { if (W && W->IsTarget() && FVector::Dist2D(At, W->GetActorLocation()) < W->Reach + 70.f && At.Z < W->GetActorLocation().Z + 420.f) { W->Hit(Amount, At); } };
	Try(Cannon);
	Try(Drop);
	Try(Mast);
	for (ARFEOutpost* P : Plots) { Try(P); }
	for (ARFETurret* T : Turrets) { Try(T); }
}

ARFESoldier* ARFESiege::Player() const { return Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0)); }

const TCHAR* ARFESiege::DifficultyName(ERFEDifficulty D) { return D == ERFEDifficulty::Easy ? TEXT("Easy") : D == ERFEDifficulty::Medium ? TEXT("Medium") : TEXT("Hard"); }
const TCHAR* ARFESiege::PartName(ERFEPart Part)
{
	static const TCHAR* const Names2[] = { TEXT("THE CHORUS"), TEXT("LETHARI"), TEXT("THE SWARM"), TEXT("THE STORM"), TEXT("THE DROPSHIP"), TEXT("AIR ASSAULT"), TEXT("THE SECOND NEST"), TEXT("BOTH AT ONCE"), TEXT("THE DARK"), TEXT("THE GLUT") };
	return Names2[static_cast<int32>(Part)];
}

int32 ARFESiege::PartAt(float At) const { for (int32 i = Parts.Num() - 1; i > 0; --i) { if (At >= Parts[i].At) { return i; } } return 0; }
int32 ARFESiege::GetWave() const { return PartAt(Clock); }
int32 ARFESiege::WaveNumber() const { int32 N = 0; for (int32 i = 0; i <= GetWave() && i < Parts.Num(); ++i) { N += !IsSurprise(Parts[i].Kind) && Parts[i].Kind != ERFEPart::Boss; } return N; }
int32 ARFESiege::WaveTotal() const { int32 N = 0; for (const FPart& P : Parts) { N += !IsSurprise(P.Kind) && P.Kind != ERFEPart::Boss; } return N; }
float ARFESiege::PartStart(ERFEPart Part) const { for (const FPart& P : Parts) { if (P.Kind == Part) { return P.At; } } return -1.f; }
float ARFESiege::PartFight(ERFEPart Part) const { for (const FPart& P : Parts) { if (P.Kind == Part) { return P.Fight; } } return -1.f; }

void ARFESiege::ScanBreaks(TArray<float>& Out) const
{
	for (int32 i = 1; i < Arrivals.Num(); ++i) { if (PartAt(Arrivals[i].At) > PartAt(Arrivals[i - 1].At)) { Out.Add(Arrivals[i].At - Arrivals[i - 1].At); } }
}

float ARFESiege::GetBreak() const
{
	if (!bWaves || !Arrivals.IsValidIndex(NextArrival) || (Nest && Nest->IsUp())) { return 0.f; }
	const int32 Coming = PartAt(Arrivals[NextArrival].At);
	return NextArrival > 0 && PartAt(Arrivals[NextArrival - 1].At) < Coming ? FMath::Max(0.f, Arrivals[NextArrival].At - Clock) : 0.f;
}

void ARFESiege::Hurry(float By)
{
	if (By <= 0.f) { return; }
	for (int32 i = NextArrival; i < Arrivals.Num(); ++i) { Arrivals[i].At -= By; }
	for (FPart& P : Parts) { if (P.At > Clock) { P.At = FMath::Max(Clock + 0.1f, P.At - By); } if (P.Fight > Clock) { P.Fight -= By; } }
}

// Beginning and ending

void ARFESiege::Clear()
{
	for (ARFEFoe* F : Foes) { F->SetDormant(true); }
	for (FSlot& S : Slots) { S.Who = nullptr; }
	for (ARFETrooper* T : Squad) { T->Retire(); }
	for (int32 i = 0; i < Pools.Num(); ++i) { Pools[i].Left = 0.f; PoolLooks[i]->SetVisibility(false); }
	TArray<AActor*> Shots;
	UGameplayStatics::GetAllActorsOfClass(this, ARFEShot::StaticClass(), Shots);
	for (AActor* S : Shots) { S->Destroy(); }
	for (ARFESite* S : Map->Sites) { S->Restore(); }
	Cannon->Remove();
	const bool bShut = OutpostsUp() + TurretCount() > 0 || Drop->GetStage() == ARFEDropship::EStage::Down;
	for (ARFEOutpost* P : Plots) { P->Remove(); }
	for (ARFETurret* T : Turrets) { T->Remove(); }
	Map->Outposts.Reset();
	Drop->Remove();
	Mast->Remove();
	if (bShut) { Map->Ways().Shut(FVector(-1.e6f), FVector(1.e6f), false); Remap(); }
	Weather->ClearFlares();
	Weather->Jump(0.15f, 0.12f, 0.f, 0.55f);
	Boss = nullptr;
	Nest = nullptr;
	Parts.Reset();
	for (int32& T : Trained) { T = 0; }
	FlareRest = FlareWait = FlareLook = BossRest = BossDown = 0.f;
	BossWave = 0;
	bNestPaid = bDropCalled = bMastOn = false;
	Work = 0.f;
	CreditAge = 100.f;
	bCannonCalled = bOutpostTime = bRadio = false;
	RadioRow = RadioOrders = 0;
	Arrivals.Reset();
	HoleFree.Reset();
	Selected = nullptr;
	Marker->SetVisibility(false);
	for (ARFEBurrow* H : Map->GetHoles()) { H->Creep(0.f, true); }
	Clock = Fallen = RoadHeld = SelectedFor = 0.f;
	Kills = MyKills = Lost = NextArrival = NextName = 0;
	WaveSeen = QuietSeen = -1;
	LastTick = 0;
	bRoadDone = bRoadPaid = false;
	Recruiting = URFETuning::Get().BarracksTime;
	FieldAge = 10.f;
	if (ARFEGameMode* G = GameOf(this)) { G->Upgrades = 0; }
}

void ARFESiege::Stop()
{
	Clear();
	State = EState::Idle;
	for (UStaticMeshComponent* S : Steps) { S->SetVisibility(false); }
}

void ARFESiege::BeginEmpty()
{
	Begin(ERFEDifficulty::Medium);
	for (ARFETrooper* T : Squad) { T->Retire(); }
	Arrivals.Reset();
	bWaves = bReinforce = false;
}

void ARFESiege::Begin(ERFEDifficulty InDifficulty)
{
	Clear();
	Map->SetPractice(false);
	Difficulty = InDifficulty;
	State = EState::Fighting;
	bWaves = bReinforce = true;
	for (UStaticMeshComponent* S : Steps) { S->SetVisibility(true); }
	const int32 Each = URFETuning::Get().StartPerBunker;
	for (const int32 Side : { -1, 1 })
	{
		// The player is one of the four at Reed.
		for (int32 i = Side < 0 ? 1 : 0; i < Each; ++i)
		{
			if (ARFETrooper* T = Recruit(i == 3 ? ERFEKit::Patcher : i == 2 && Side > 0 ? ERFEKit::Scorcher : ERFEKit::Rattler)) { T->Station(Side); }
		}
	}
	Plan();
}

/** The whole night, written down before it starts. */
void ARFESiege::Plan()
{
	const float Share = Difficulty == ERFEDifficulty::Easy ? 0.75f : Difficulty == ERFEDifficulty::Hard ? 1.25f : 1.f;
	const float Quiet = Difficulty == ERFEDifficulty::Easy ? 20.f : Difficulty == ERFEDifficulty::Hard ? 5.f : 12.f;
	float Cursor = 0.f, Last = 0.f, T0 = 0.f;
	int32 Bits = Surprises;
	if (Bits < 0 && !FParse::Value(FCommandLine::Get(), TEXT("RFESurprise="), Bits))
	{
		// One in three games has none, two in five have one, the rest have both.
		const float Luck = FMath::FRand();
		Bits = Luck < 0.33f ? 0 : Luck < 0.73f ? (FMath::RandBool() ? 1 : 2) : 3;
	}
	auto Pack = [&](float At, ERFEFoe Kind, int32 Side, int32 Count, float Gap)
	{
		const int32 N = Kind == ERFEFoe::Skirl ? FMath::Max(1, FMath::CeilToInt32(Count * Share)) : Count;
		for (int32 i = 0; i < N; ++i) { Arrivals.Add({ T0 + At + i * Gap, Kind, Side }); Last = FMath::Max(Last, T0 + At + i * Gap); }
	};
	// How many flyers an air group has is decided when it comes, by the turrets that stand then.
	auto Air = [&](float At, int32 Side) { Arrivals.Add({ T0 + At, ERFEFoe::Shrike, Side, true }); Last = FMath::Max(Last, T0 + At); };
	auto Open = [&](ERFEPart Kind, float More = 0.f)
	{
		Cursor = Parts.IsEmpty() ? 0.f : Last + 10.f;
		T0 = Parts.IsEmpty() ? 0.f : Cursor + Quiet + More;
		Parts.Add({ Kind, Cursor, T0 });
	};
	using K = ERFEFoe;
	constexpr int32 R = -1, B = 1;

	Open(ERFEPart::Chorus);
	Pack(4, K::Skirl, R, 10, 0.9f);
	Pack(22, K::Weeper, R, 2, 3.f);
	Pack(34, K::Skirl, B, 11, 0.9f);
	Pack(46, K::Weeper, B, 2, 3.f);
	Pack(54, K::Skirl, R, 6, 0.8f);

	Open(ERFEPart::Lethari);
	Pack(0, K::Strider, R, 3, 4.f);
	Pack(14, K::Skiff, B, 1, 0.f);
	Pack(24, K::Strider, B, 3, 4.f);
	Air(30, R);
	Pack(34, K::Anchor, R, 1, 0.f);
	Pack(48, K::Skiff, R, 1, 0.f);
	Air(52, B);

	Open(ERFEPart::Swarm);
	Pack(0, K::Skirl, B, 10, 0.8f);
	Pack(4, K::Borer, R, 1, 0.f);
	Pack(8, K::Borer, B, 1, 0.f);
	Pack(12, K::Spitter, R, 2, 5.f);
	Pack(18, K::Husher, R, 1, 0.f);
	Pack(24, K::Weeper, B, 3, 3.f);
	Pack(32, K::Skirl, R, 12, 0.7f);
	Pack(40, K::Spitter, B, 2, 5.f);
	Pack(46, K::Skirl, B, 10, 0.8f);
	Pack(52, K::Husher, B, 1, 0.f);

	if (Bits & 1)
	{
		// The first surprise: rain so thick that the dropship waits, and a mast to keep standing.
		Open(ERFEPart::Storm);
		Pack(0, K::Skirl, R, 7, 1.f);
		Pack(12, K::Sliver, B, 2, 5.f);
		Pack(22, K::Skirl, B, 7, 1.f);
		Pack(34, K::Weeper, R, 3, 3.f);
		Pack(46, K::Sliver, R, 2, 5.f);
		Pack(54, K::Skirl, R, 8, 0.9f);
	}

	Open(ERFEPart::Dropship, 8.f);
	Pack(0, K::Skirl, R, 8, 0.8f);
	Pack(5, K::Strider, B, 2, 5.f);
	Pack(12, K::Skirl, B, 9, 0.8f);
	Air(16, R);
	Pack(20, K::Borer, R, 1, 0.f);
	Pack(24, K::Weeper, B, 3, 3.f);
	Pack(32, K::Skirl, R, 10, 0.7f);
	Air(38, B);

	Open(ERFEPart::Air);
	Air(0, R);
	Pack(3, K::Skirl, B, 6, 1.f);
	Air(10, B);
	Pack(16, K::Skiff, R, 1, 0.f);
	Air(20, R);
	Pack(24, K::Husher, B, 1, 0.f);
	Air(30, B);
	Pack(34, K::Skirl, R, 7, 1.f);
	Air(40, R);
	Pack(44, K::Skiff, B, 1, 0.f);
	Air(50, B);

	if (Bits & 2)
	{
		// The second surprise. It keeps making more until it is dead, and the level waits for nobody.
		Open(ERFEPart::Nest);
		Pack(0, K::Nest, FMath::RandBool() ? R : B, 1, 0.f);
		Pack(30, K::Weeper, R, 2, 4.f);
		Pack(46, K::Weeper, B, 2, 4.f);
		Last = T0 + 78.f;
	}

	Open(ERFEPart::Both);
	Pack(0, K::Skirl, R, 13, 0.7f);
	Pack(6, K::Strider, B, 3, 4.f);
	Pack(16, K::Borer, R, 1, 0.f);
	Pack(20, K::Skirl, B, 13, 0.7f);
	Air(24, B);
	Pack(28, K::Anchor, B, 1, 0.f);
	Pack(34, K::Borer, B, 1, 0.f);
	Pack(40, K::Weeper, R, 3, 3.f);
	Pack(46, K::Skiff, R, 2, 5.f);
	Pack(52, K::Skirl, R, 13, 0.7f);
	Air(56, R);
	Pack(60, K::Strider, R, 2, 4.f);

	Open(ERFEPart::Dark);
	Pack(0, K::Sliver, R, 3, 4.f);
	Pack(10, K::Sliver, B, 3, 4.f);
	Pack(18, K::Skirl, B, 13, 0.7f);
	Pack(24, K::Husher, R, 1, 0.f);
	Pack(30, K::Spitter, R, 2, 4.f);
	Pack(34, K::Skirl, R, 13, 0.7f);
	Pack(40, K::Sliver, B, 3, 3.f);
	Air(44, R);
	Pack(48, K::Borer, B, 2, 5.f);
	Pack(54, K::Sliver, R, 3, 3.f);
	Pack(60, K::Skirl, B, 12, 0.7f);

	Open(ERFEPart::Boss, 6.f);
	Pack(0, K::Glut, FMath::RandBool() ? R : B, 1, 0.f);

	Arrivals.StableSort([](const FArrival& X, const FArrival& Y) { return X.At < Y.At; });
	NextArrival = 0;
	FString Said;
	for (const FPart& P : Parts) { Said += FString::Printf(TEXT(" %s %d:%02d"), PartName(P.Kind), FMath::FloorToInt32(P.Fight) / 60, FMath::FloorToInt32(P.Fight) % 60); }
	UE_LOG(LogRFE, Display, TEXT("Level plan:%s"), *Said);
}

void ARFESiege::SetClock(float Now)
{
	Clock = Now;
	NextArrival = 0;
	while (Arrivals.IsValidIndex(NextArrival) && Arrivals[NextArrival].At < Clock) { ++NextArrival; }
	WaveSeen = GetWave() - 1;
	bSnap = true;
}

void ARFESiege::TickWaves(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	ARFEGameMode* Game = GameOf(this);
	const int32 Wave = GetWave();
	if (bWaves && Wave != WaveSeen)
	{
		const int32 Was = WaveSeen;
		WaveSeen = Wave;
		if (Parts.IsValidIndex(Was) && Was == Wave - 1 && !bSnap) { ClosePart(Parts[Was].Kind); }
		if (Parts.IsValidIndex(Wave)) { OpenPart(Parts[Wave].Kind); }
	}
	// The ship sets off early, so it touches down as the first of them arrive.
	const float Lands = PartFight(ERFEPart::Dropship);
	if (bWaves && !bDropCalled && Lands > 0.f && Clock >= Lands - 9.f && Clock < Lands + 20.f) { bDropCalled = true; Drop->Call(); }
	const float Blows = PartFight(ERFEPart::Storm);
	if (bWaves && !bMastOn && Blows > 0.f && Clock >= Blows && Clock < Blows + 20.f) { bMastOn = true; Mast->Begin(T.MastTime); }
	if (Nest && !Nest->IsUp() && !bNestPaid)
	{
		bNestPaid = true;
		ARFEVoices::Cue(this, TEXT("NestDead"));
		Award(1, TEXT("The second nest is dead. An upgrade is ready"));
		// What was saved is not spent waiting.
		const float Next = PartFight(ERFEPart::Both);
		if (Next > Clock) { Hurry(Next - Clock - 26.f); }
	}
	FlareRest = FMath::Max(0.f, FlareRest - DeltaSeconds);
	FlareWait = FMath::Max(0.f, FlareWait - DeltaSeconds);
	if ((FlareLook -= DeltaSeconds) <= 0.f) { FlareLook = 0.7f; if (Weather->GetGloom() > 0.35f && Weather->FlareCount() == 0) { CallFlare(false); } }
	if (const float Left = GetBreak(); Left > 0.f)
	{
		bOutpostTime = true;
		const int32 Next = Arrivals.IsValidIndex(NextArrival) ? NextArrival : 0;
		if (Left > 5.f && QuietSeen != Next && CountUp() == 0)
		{
			QuietSeen = Next;
			ARFEFx::Play2D(this, TEXT("S_Resupply"), 0.7f, 0.8f);
			ARFEVoices::Cue(this, TEXT("Clear"));
			Say(this, FString::Printf(TEXT("All clear. %d seconds to repair, restock and patch people up"), FMath::FloorToInt32(Left)), RFEColor::Mint());
		}
		const int32 Tick = FMath::CeilToInt32(Left);
		if (Tick != LastTick && Tick <= 5) { ARFEFx::Play2D(this, TEXT("S_Tick"), 0.8f, Tick == 1 ? 1.5f : 1.f); }
		LastTick = Tick;
	}
	if (!bCannonCalled && Work >= T.CannonNeed && Clock >= T.CannonFrom && GetPart() != ERFEPart::Boss) { CallCannon(); }
	while (bWaves && Arrivals.IsValidIndex(NextArrival) && Arrivals[NextArrival].At <= Clock)
	{
		const FArrival& A = Arrivals[NextArrival++];
		if (!A.bAir) { Spawn(A.Kind, A.Side); continue; }
		const int32 Turned = TurretCount();
		for (int32 i = 0; i < AirGroup(); ++i) { Spawn(ERFEFoe::Shrike, A.Side, i * 0.5f); }
		if (Turned >= 3 && NextArrival % 2 == 0) { Spawn(ERFEFoe::Skiff, A.Side, 1.f); }
	}
	TickBoss(DeltaSeconds);

	// The high road, for the second award: 20 seconds in a row on it, with nothing hostile there.
	if (IsRoadTask())
	{
		const ARFESoldier* Me = Player();
		auto OnRoad = [](const FVector& At) { return At.X > -330.f && At.X < -30.f && FMath::Abs(At.Y) < 1800.f && At.Z > 40.f && At.Z < 420.f; };
		bool bHeld = Me && !Me->IsDown() && OnRoad(Me->Feet());
		for (const ARFETrooper* Man : Squad) { bHeld |= Man->IsAlive() && OnRoad(Man->Feet()); }
		for (const ARFEFoe* F : Foes) { if (F->IsActive() && OnRoad(F->GetActorLocation() + FVector(0, 0, 20))) { bHeld = false; } }
		RoadHeld = bHeld ? RoadHeld + DeltaSeconds : 0.f;
		if (RoadHeld >= T.HoldRoadTime)
		{
			bRoadDone = true;
			ARFEFx::Play2D(this, TEXT("S_Order"), 0.9f);
			Say(this, TEXT("The high road is ours. The upgrade comes when this wave ends"), RFEColor::Mint());
		}
	}

	if (bReinforce)
	{
		Recruiting -= DeltaSeconds;
		if (Recruiting <= 0.f) { Recruiting = T.BarracksTime; Reinforce(); }
	}

	const bool bAny = Map->Site(-1)->IsStanding() || Map->Site(1)->IsStanding();
	if (!bAny && Fallen <= 0.f) { ARFEVoices::Cue(this, TEXT("BothDown")); }
	Fallen = bAny ? 0.f : Fallen + DeltaSeconds;
	if (Fallen >= T.LoseTime) { State = EState::Lost; }
	// The level is over when the boss is. A few seconds are left to watch it fall.
	else if (bWaves && Boss && BossDown > 5.f) { State = bAny ? EState::Won : EState::Lost; }
	if (State != EState::Fighting)
	{
		UE_LOG(LogRFE, Display, TEXT("Siege: %s at %.0f s, %d broken, %d by the player, %d lost"), State == EState::Won ? TEXT("held") : TEXT("lost"), Clock, Kills, MyKills, Lost);
		if (State == EState::Won) { for (ARFEFoe* F : Foes) { if (F->IsUp()) { F->SetDormant(true); } } }
		ARFEVoices::Cue(this, State == EState::Won ? TEXT("Won") : TEXT("Lost"));
		ARFEFx::Play2D(this, State == EState::Won ? TEXT("S_Rebuilt") : TEXT("S_Collapse"), 1.f, 0.8f);
		Game->OnSiegeOver();
	}
}

void ARFESiege::OpenPart(ERFEPart Part)
{
	struct FWords { const TCHAR* Line; const TCHAR* Cue; const TCHAR* Horn; float Rain, Fog, Storm; bool bViolet; };
	static const FWords All[] = {
		{ TEXT("The Chorus is coming up through the mud"), TEXT("WaveChorus"), TEXT("S_HornSwarm"), 0.f, 0.10f, 0.f, false },
		{ TEXT("Lethari machines. Hold the high road clear for 20 seconds"), TEXT("WaveLethari"), TEXT("S_HornLethari"), 0.12f, 0.05f, 0.f, true },
		{ TEXT("The Chorus again, all of it. Watch the walls"), TEXT("WaveAgain"), TEXT("S_HornSwarm"), 0.75f, 0.18f, 0.15f, false },
		{ TEXT("A storm. The dropship has to wait. Keep the signal mast welded"), TEXT("Storm"), TEXT("S_Alarm"), 1.f, 0.55f, 1.f, true },
		{ TEXT("The dropship is coming down between the bunkers. Keep them off it"), TEXT("WaveDrop"), TEXT("S_HornSwarm"), 0.35f, 0.10f, 0.f, false },
		{ TEXT("They are coming from the air"), TEXT("WaveAir"), TEXT("S_HornLethari"), 0.f, 0.f, 0.f, true },
		{ TEXT("Something is breaking through. A second nest. Kill it before it fills the field"), TEXT("Nest"), TEXT("S_HornSwarm"), 0.5f, 0.25f, 0.2f, false },
		{ TEXT("Both of them at once"), TEXT("WaveBoth"), TEXT("S_HornLethari"), 0.85f, 0.15f, 0.55f, false },
		{ TEXT("Fog. They move where nobody looks. Use your flares"), TEXT("WaveDark"), TEXT("S_HornSwarm"), 0.55f, 1.f, 0.7f, false },
		{ TEXT("The ground is moving. Something big"), TEXT("WaveBoss"), TEXT("S_HornSwarm"), 0.9f, 0.4f, 0.9f, false } };
	const FWords& W = All[static_cast<int32>(Part)];
	ARFEFx::Play2D(this, W.Horn, 0.9f);
	if (Part == ERFEPart::Both) { ARFEFx::Play2D(this, TEXT("S_HornSwarm"), 0.8f); }
	ARFEVoices::Cue(this, W.Cue);
	Say(this, W.Line, W.bViolet ? RFEColor::Violet() : RFEColor::Coral());
	Weather->Ask(W.Rain, W.Fog, W.Storm);
	for (ARFEBurrow* H : Map->GetHoles()) { H->Creep(FMath::Clamp(Clock / 560.f, 0.f, 1.f), bSnap); }
	if (bSnap && Clock > 1.f) { Weather->Jump(W.Rain, W.Fog, W.Storm, FMath::Clamp(0.55f + Clock / 900.f, 0.f, 1.f)); }
	bSnap = false;
	// They move without being seen at the start of a dark part, so the first flare is ready.
	if (W.Fog > 0.4f) { FlareRest = FMath::Min(FlareRest, 4.f); }
}

void ARFESiege::ClosePart(ERFEPart Part)
{
	switch (Part)
	{
	case ERFEPart::Chorus: Award(1, TEXT("You held the first wave. An upgrade is ready")); break;
	case ERFEPart::Lethari: if (bRoadDone && !bRoadPaid) { bRoadPaid = true; Award(1, TEXT("The high road held. Another upgrade is ready")); } break;
	case ERFEPart::Swarm: Award(1, TEXT("The swarm broke. An upgrade is ready")); break;
	case ERFEPart::Air: Award(1, TEXT("The sky is clear. An upgrade is ready")); break;
	case ERFEPart::Both: Award(1, TEXT("Both of them, and you are still here. An upgrade is ready")); break;
	default: break;
	}
}

/** While the boss stands, small groups keep coming, so nobody can only shoot at one thing. */
void ARFESiege::TickBoss(float DeltaSeconds)
{
	if (!Boss || !bWaves) { return; }
	if (!Boss->IsUp())
	{
		if (BossDown <= 0.f)
		{
			ARFEVoices::Cue(this, TEXT("BossDead"));
			Say(this, TEXT("It is down. The rest are running"), RFEColor::Mint());
			// Without it they have no will left.
			for (ARFEFoe* F : Foes) { if (F->IsActive() && F != Boss && !ARFEFoe::IsMachine(F->GetKind())) { F->Blow = FMath::VRand() * 200.f; F->bByPlayer = false; F->ApplyHit(1.e5f, false); } }
		}
		BossDown += DeltaSeconds;
		return;
	}
	BossRest -= DeltaSeconds;
	if (BossRest > 0.f || !Boss->IsActive()) { return; }
	BossRest = Difficulty == ERFEDifficulty::Easy ? 26.f : Difficulty == ERFEDifficulty::Hard ? 16.f : 23.f;
	const int32 Side = ++BossWave % 2 ? -1 : 1;
	for (int32 i = 0; i < 6; ++i) { Spawn(ERFEFoe::Skirl, Side, i * 0.8f); }
	if (BossWave % 3 == 0) { for (int32 i = 0; i < AirGroup(); ++i) { Spawn(ERFEFoe::Shrike, -Side, i * 0.5f); } }
	else if (BossWave % 3 == 1) { for (int32 i = 0; i < 2; ++i) { Spawn(ERFEFoe::Sliver, Side, 3.f + i * 2.f); } }
	else { Spawn(ERFEFoe::Weeper, Side, 2.f); }
}

void ARFESiege::CallMore(int32 Side, int32 Time)
{
	if (!bWaves) { return; }
	ARFEVoices::Cue(this, Time <= 1 ? TEXT("SeeBoss") : TEXT("BossHurt"));
	const float Share = Difficulty == ERFEDifficulty::Easy ? 0.7f : Difficulty == ERFEDifficulty::Hard ? 1.f : 0.75f;
	for (int32 i = 0; i < FMath::CeilToInt32((6 + 2 * Time) * Share); ++i) { Spawn(ERFEFoe::Skirl, i % 3 ? Side : -Side, i * 0.6f); }
	if (Time == 3) { for (int32 i = 0; i < 3; ++i) { Spawn(ERFEFoe::Sliver, Side, i * 1.5f); } }
	if (Time >= 4) { Spawn(ERFEFoe::Spitter, Side); Spawn(ERFEFoe::Borer, -Side); }
}

void ARFESiege::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Map || State == EState::Idle) { return; }
	TickPools(DeltaSeconds);
	FieldAge += DeltaSeconds;
	if (const ARFESoldier* Me = Player())
	{
		if (const int32 In = Map->ShelterAt(Me->Feet())) { if (In != 2) { LastShelter = In; } }
		// The ways to the player are worked out again when they have moved a cell, three times a second at most.
		const FRFENav& Ways = Map->Ways();
		const int32 Node = Ways.NodeAt(Me->Feet());
		if (FieldAge > 0.34f && Node != FieldNode && Node != INDEX_NONE && !Me->IsAirborne()) { FieldAge = 0.f; FieldNode = Node; Ways.Solve({ Node }, PlayerField, 85.f); }
	}
	// Running feet throw up salt, theirs and ours.
	if (ARFEFx* Fx = ARFEFx::Get(this))
	{
		for (const ARFEFoe* F : Foes)
		{
			if (!F->IsActive() || F->Flies() || F->GetPace() < 150.f || FMath::FRand() > DeltaSeconds * 7.f) { continue; }
			Fx->Dust(F->GetActorLocation() + FMath::VRand() * FVector(70, 70, 0), F->GetActorForwardVector() * F->GetPace() * 0.25f + FVector(0, 0, 45), 130.f);
		}
		for (const ARFETrooper* Man : Squad)
		{
			if (!Man->IsAlive() || Man->GetVelocity().SizeSquared2D() < FMath::Square(250.f) || Man->Feet().Z > 40.f || FMath::FRand() > DeltaSeconds * 5.f) { continue; }
			Fx->Dust(Man->Feet(), Man->GetVelocity() * 0.2f + FVector(0, 0, 30), 70.f);
		}
	}
	CreditAge += DeltaSeconds;
	RadioAge += DeltaSeconds;
	if (bRadio && (RadioAge > 9.f || !Player() || Player()->IsDown())) { bRadio = false; }
	if (bRadio) { RadioRow = FMath::Clamp(RadioRow, 0, FMath::Max(0, RadioRows().Num() - 1)); }
	SelectedFor = FMath::Max(0.f, SelectedFor - DeltaSeconds);
	if (SelectedFor <= 0.f || (Selected && !Selected->IsAlive())) { Selected = nullptr; }
	MarkerFor = FMath::Max(0.f, MarkerFor - DeltaSeconds);
	Marker->SetVisibility(MarkerFor > 0.f);
	if (State != EState::Fighting) { return; }
	Clock += DeltaSeconds;
	TickWaves(DeltaSeconds);
}

// Enemies

ARFEFoe* ARFESiege::Grab(ERFEFoe Kind)
{
	static UClass* const Classes[] = { ARFEHuntSkirl::StaticClass(), ARFEWeeper::StaticClass(), ARFELobber::StaticClass(), ARFEBorer::StaticClass(), ARFEHusher::StaticClass(), ARFEShrike::StaticClass(), ARFESliver::StaticClass(), ARFENest::StaticClass(), ARFEGlut::StaticClass(), ARFEStrider::StaticClass(), ARFEAnchor::StaticClass(), ARFESkiff::StaticClass() };
	if (State != EState::Idle) { for (ARFEFoe* F : Foes) { if (F->GetKind() == Kind && F->IsDormant()) { return F; } } }
	ARFEFoe* F = GetWorld()->SpawnActor<ARFEFoe>(Classes[static_cast<int32>(Kind)], FVector(0, 0, -3000), FRotator::ZeroRotator);
	Foes.Add(F);
	return F;
}

ARFEFoe* ARFESiege::SpawnAt(ERFEFoe Kind, int32 Side, const FVector& At)
{
	ARFEFoe* F = Grab(Kind);
	F->Deploy(this, Side, nullptr, At, 0.f);
	return F;
}

ARFEFoe* ARFESiege::Spawn(ERFEFoe Kind, int32 Side, float Delay)
{
	const FRFENav& Ways = Map->Ways();
	ARFEFoe* F = Grab(Kind);
	if (F->Flies())
	{
		const FVector C = Map->Center(Side);
		F->Deploy(this, Side, nullptr, C + FVector(8200, FMath::FRandRange(-1800.f, 1800.f), 2300), Delay);
		return F;
	}
	if (Kind == ERFEFoe::Glut || Kind == ERFEFoe::Nest)
	{
		// Both break out of open ground, nowhere near a burrow.
		const bool bBoss = Kind == ERFEFoe::Glut;
		const FVector At = FindClear(Map->Center(Side) + FVector(bBoss ? 4000.f : 2900.f, FMath::FRandRange(-500.f, 500.f), 0), bBoss ? 270.f : 330.f, 1100.f, bBoss ? 0.f : 800.f);
		if (ARFEGlut* G = Cast<ARFEGlut>(F)) { G->FullNow = ARFEGlut::FullHealth(static_cast<int32>(Difficulty)); Boss = G; BossRest = 22.f; }
		else { Nest = F; bNestPaid = false; }
		F->Deploy(this, Side, nullptr, At, Delay);
		return F;
	}
	if (ARFEFoe::IsMachine(Kind))
	{
		// Anywhere open in front of its bunker with a way to the walls.
		const FVector C = Map->Center(Side);
		const float Near = Kind == ERFEFoe::Anchor ? 4300.f : 3600.f;
		FVector At = C + FVector(Near, 0, 0);
		for (int32 i = 0; i < 40; ++i)
		{
			const FVector Try = C + FVector(FMath::FRandRange(Near, Near + 1100.f), FMath::FRandRange(-1500.f, 1500.f), 0);
			const float Way = Ways.CostFrom(WallField(Side), Try);
			bool bClear = Ways.IsOpen(Try) && Way < 90.f;
			for (const FVector& D : { FVector(150, 0, 0), FVector(-150, 0, 0), FVector(0, 150, 0), FVector(0, -150, 0) }) { bClear &= Ways.IsOpen(Try + D); }
			if (bClear) { At = Try; break; }
		}
		At.Z = 0.f;
		F->Deploy(this, Side, nullptr, At, Delay);
		return F;
	}
	// Burrows take turns. Rooted Spitters have their own.
	static const int32 Runs[2][4] = { { 4, 5, 3, 2 }, { 6, 7, 6, 7 } };
	static const int32 Rooted[2][2] = { { 8, 9 }, { 10, 9 } };
	const int32 S = Side > 0 ? 1 : 0;
	int32 Hole = Runs[S][NextHole % 4];
	if (Kind == ERFEFoe::Spitter)
	{
		Hole = Rooted[S][0];
		for (const ARFEFoe* O : Foes) { if (O != F && O->IsUp() && O->GetBurrow() == Map->Holes[Hole]) { Hole = Rooted[S][1]; break; } }
	}
	++NextHole;
	float& Free = HoleFree.FindOrAdd(Hole);
	const float At = FMath::Max(Clock + Delay, Free);
	Free = At + 1.f;
	F->Deploy(this, Side, Map->Holes[Hole], Map->Holes[Hole]->GetActorLocation(), At - Clock);
	return F;
}

int32 ARFESiege::CountUp(int32 Machines) const
{
	int32 N = 0;
	for (const ARFEFoe* F : Foes) { if (F->IsUp() && (Machines < 0 || (Machines > 0) == ARFEFoe::IsMachine(F->GetKind()))) { ++N; } }
	return N;
}

void ARFESiege::NoteBroken(ARFEFoe& Foe)
{
	++Kills;
	if (Foe.bByPlayer) { ++MyKills; }
}

int32 ARFESiege::Chasing(const AActor* Person) const
{
	int32 N = 0;
	for (const ARFEFoe* F : Foes) { if (F->IsActive() && !F->Flies() && F->GetPrey() == Person) { ++N; } }
	return N;
}

FVector ARFESiege::Crowding(const ARFEFoe& Foe) const
{
	FVector Push = FVector::ZeroVector;
	const FVector At = Foe.GetActorLocation();
	for (const ARFEFoe* F : Foes)
	{
		if (F == &Foe || !F->IsActive() || F->Flies()) { continue; }
		const FVector D = (At - F->GetActorLocation()) * FVector(1, 1, 0);
		const float Want = Foe.Radius + F->Radius, Gap = D.Size();
		if (Gap < Want && FMath::Abs(At.Z - F->GetActorLocation().Z) < 150.f) { Push += (Gap > 1.f ? D / Gap : FVector(FMath::Cos(Foe.GetUniqueID() * 1.f), FMath::Sin(Foe.GetUniqueID() * 1.f), 0)) * (1.f - Gap / Want) * 1.4f; }
	}
	auto Around = [&](const ARFEOutwork* W)
	{
		if (!W || !W->IsTarget()) { return; }
		const FVector D = (At - W->GetActorLocation()) * FVector(1, 1, 0);
		const float Want = W->Reach + Foe.Radius * 0.5f, Gap = D.Size();
		if (Gap < Want && Gap > 1.f) { Push += D / Gap * (1.f - Gap / Want) * 2.5f; }
	};
	Around(Cannon);
	Around(Drop);
	Around(Mast);
	for (ARFEOutpost* P : Plots) { Around(P); }
	for (ARFETurret* T : Turrets) { Around(T); }
	return Push;
}

int32 ARFESiege::TakeSlot(int32 Side, const FVector& From, ARFEFoe* Foe)
{
	int32 Best = INDEX_NONE;
	float BestGap = 1.e9f;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (Slots[i].Side != Side || Slots[i].Who.IsValid()) { continue; }
		// A broad enemy needs its neighbours' room too.
		bool bRoom = true;
		for (const FSlot& O : Slots) { if (O.Who.IsValid() && FVector::Dist2D(O.At, Slots[i].At) < Foe->Radius + O.Who->Radius - 8.f) { bRoom = false; break; } }
		const float Gap = FVector::Dist2D(Slots[i].At, From) + FMath::FRandRange(0.f, 260.f);
		if (bRoom && Gap < BestGap) { Best = i; BestGap = Gap; }
	}
	if (Best != INDEX_NONE) { Slots[Best].Who = Foe; }
	return Best;
}

void ARFESiege::FreeSlot(int32 Slot, ARFEFoe* Foe) { if (Slots.IsValidIndex(Slot) && Slots[Slot].Who == Foe) { Slots[Slot].Who = nullptr; } }

FVector ARFESiege::RingSpot(int32 Side, const FVector& From, float Radius) const
{
	const FVector C = Map->Center(Side);
	const float Yaw = (From - C).Rotation().Yaw;
	for (int32 i = 0; i < 8; ++i)
	{
		const FVector At = C + FRotator(0, Yaw + FMath::FRandRange(-70.f, 70.f), 0).Vector() * (Radius + FMath::FRandRange(0.f, 200.f));
		if (Map->Ways().IsOpen(At)) { return At; }
	}
	return From;
}

// People

bool ARFESiege::InOpen(const AActor* Person) const
{
	if (const ARFETrooper* Man = Cast<ARFETrooper>(Person)) { return Man->IsAlive() && !Man->IsSheltered(); }
	const ARFESoldier* Me = Cast<ARFESoldier>(Person);
	return Me && !Me->IsDown() && Map->ShelterAt(Me->Feet()) == 0;
}

FVector ARFESiege::ChestOf(const AActor* P) const { const ARFESoldier* Me = Cast<ARFESoldier>(P); return Me ? Me->ChestPoint() : CastChecked<ARFETrooper>(P)->Chest(); }
FVector ARFESiege::HeadOf(const AActor* P) const { const ARFESoldier* Me = Cast<ARFESoldier>(P); return Me ? Me->HeadPoint() : CastChecked<ARFETrooper>(P)->Head(); }
FVector ARFESiege::FeetOf(const AActor* P) const { const ARFESoldier* Me = Cast<ARFESoldier>(P); return Me ? Me->Feet() : CastChecked<ARFETrooper>(P)->Feet(); }

void ARFESiege::Hurt(AActor* Person, float Damage, const FVector& From)
{
	Damage *= ArmorScale();
	if (ARFESoldier* Me = Cast<ARFESoldier>(Person)) { Me->TakeSpike(Damage, From); }
	else if (ARFETrooper* Man = Cast<ARFETrooper>(Person)) { Man->Hurt(Damage, From); }
}

AActor* ARFESiege::PersonAlong(const FVector& From, const FVector& To, float Reach, bool bPlayerToo) const
{
	AActor* Best = nullptr;
	float BestGap = 1.e9f;
	auto Test = [&](AActor* Who, const FVector& Low, const FVector& High)
	{
		FVector A, B;
		FMath::SegmentDistToSegmentSafe(From, To + (To - From).GetSafeNormal() * 0.1f, Low, High, A, B);
		if (FVector::Dist(A, B) < Reach && FVector::Dist(From, A) < BestGap) { Best = Who; BestGap = FVector::Dist(From, A); }
	};
	for (ARFETrooper* Man : Squad) { if (Man->IsAlive()) { Test(Man, Man->GetActorLocation() + FVector(0, 0, 40), Man->Head()); } }
	if (ARFESoldier* Me = bPlayerToo ? Player() : nullptr; Me && !Me->IsDown()) { Test(Me, Me->Feet() + FVector(0, 0, 40), Me->HeadPoint()); }
	return Best;
}

AActor* ARFESiege::NearestInOpen(const FVector& At, float Range) const
{
	AActor* Best = nullptr;
	float BestGap = Range;
	for (ARFETrooper* Man : Squad)
	{
		const float Gap = FVector::Dist2D(Man->GetActorLocation(), At);
		if (InOpen(Man) && Gap < BestGap) { Best = Man; BestGap = Gap; }
	}
	return Best;
}

void ARFESiege::Blast(const FVector& At, float Radius, float Damage, const FVector& From)
{
	auto Try = [&](AActor* Who)
	{
		const FVector Chest = ChestOf(Who);
		const float Gap = FVector::Dist(At, Chest);
		FHitResult Hit;
		if (Gap > Radius || GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 45), Chest, FCollisionObjectQueryParams(ECC_WorldStatic))) { return; }
		Hurt(Who, Damage * FMath::Clamp(1.25f - Gap / Radius, 0.25f, 1.f), From);
	};
	if (ARFESoldier* Me = Player(); Me && !Me->IsDown()) { Try(Me); }
	for (ARFETrooper* Man : Squad) { if (Man->IsAlive()) { Try(Man); } }
}

void ARFESiege::Pool(const FVector& At)
{
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 40), At - FVector(0, 0, 260), FCollisionObjectQueryParams(ECC_WorldStatic)) || Hit.ImpactNormal.Z < 0.7f) { return; }
	int32 Best = 0;
	for (int32 i = 0; i < Pools.Num(); ++i)
	{
		// Topping up a pool that is already there, instead of stacking a second one.
		if (Pools[i].Left > 0.f && FVector::Dist(Pools[i].At, Hit.ImpactPoint) < 90.f) { Pools[i].Left = URFETuning::Get().AcidTime; return; }
		if (Pools[i].Left < Pools[Best].Left) { Best = i; }
	}
	Pools[Best] = { Hit.ImpactPoint, URFETuning::Get().AcidTime };
	PoolLooks[Best]->SetWorldLocationAndRotation(Hit.ImpactPoint + FVector(0, 0, 1), FRotationMatrix::MakeFromZ(Hit.ImpactNormal).Rotator());
	PoolLooks[Best]->SetVisibility(true);
}

int32 ARFESiege::PoolCount() const { int32 N = 0; for (const FPool& P : Pools) { N += P.Left > 0.f; } return N; }

void ARFESiege::TickPools(float DeltaSeconds)
{
	PoolTick += DeltaSeconds;
	const bool bBurn = PoolTick >= 0.5f;
	if (bBurn) { PoolTick = 0.f; }
	ARFEFx* Fx = ARFEFx::Get(this);
	TArray<AActor*, TInlineAllocator<24>> Burnt;
	for (int32 i = 0; i < Pools.Num(); ++i)
	{
		FPool& P = Pools[i];
		if (P.Left <= 0.f) { continue; }
		P.Left -= DeltaSeconds;
		const float Size = FMath::Clamp(P.Left / 0.6f, 0.f, 1.f) * FMath::Clamp((URFETuning::Get().AcidTime - P.Left) / 0.15f, 0.3f, 1.f);
		PoolLooks[i]->SetWorldScale3D(FVector(2.3f * Size, 2.1f * Size, 0.03f));
		if (P.Left <= 0.f) { PoolLooks[i]->SetVisibility(false); continue; }
		if (Fx && FMath::FRand() < DeltaSeconds * 9.f) { Fx->Smoke(P.At + FMath::VRand() * 70.f * FVector(1, 1, 0), FVector(0, 0, 90), 20.f, 90.f, 0.9f, FLinearColor(0.5f, 0.55f, 0.25f), 0.25f); Fx->Spark(P.At + FMath::VRand() * 80.f * FVector(1, 1, 0), FVector(0, 0, 120), 1.6f, 0.5f, RFEColor::Acid(), 3.f, 300.f); }
		if (!bBurn) { continue; }
		auto Try = [&](AActor* Who) { const FVector D = FeetOf(Who) - P.At; if (D.Size2D() < 125.f && FMath::Abs(D.Z) < 70.f) { Burnt.AddUnique(Who); } };
		if (ARFESoldier* Me = Player(); Me && !Me->IsDown()) { Try(Me); }
		for (ARFETrooper* Man : Squad) { if (Man->IsAlive()) { Try(Man); } }
	}
	for (AActor* Who : Burnt) { Hurt(Who, URFETuning::Get().AcidPerSecond * 0.5f, FeetOf(Who)); }
}

bool ARFESiege::WeldingLight(FVector& Out) const
{
	const ARFESoldier* Me = Player();
	if (Me && Me->Kit->IsWelding()) { Out = Me->Kit->WeldPoint(); return true; }
	for (const ARFETrooper* Man : Squad) { if (Man->IsAlive() && Man->IsWelding()) { Out = Man->WeldSpot(); return true; } }
	return false;
}

const FRFEField& ARFESiege::FieldTo(const AActor* Person) const { return Person && Person == Player() ? PlayerField : Nowhere; }

// Squad

ARFETrooper* ARFESiege::Recruit(ERFEKit Kit)
{
	if (Alive() + (Player() ? 1 : 0) >= URFETuning::Get().SquadLimit) { return nullptr; }
	ARFETrooper* Man = nullptr;
	for (ARFETrooper* T : Squad) { if (T->IsIdle()) { Man = T; break; } }
	if (!Man) { Man = GetWorld()->SpawnActor<ARFETrooper>(); Squad.Add(Man); }
	Man->SetVoice(1 + NextName % 6);
	Man->Setup(this, Names[NextName++ % UE_ARRAY_COUNT(Names)], Kit);
	return Man;
}

ARFETrooper* ARFESiege::Reinforce()
{
	// Mostly rifles. A Patcher whenever a standing squad has fewer than two, and a flamethrower now and then.
	int32 Welders = 0;
	for (const ARFETrooper* T : Squad) { Welders += T->IsAlive() && T->GetKit() == ERFEKit::Patcher; }
	const ERFEKit Kit = Welders < 2 ? ERFEKit::Patcher : NextName % 4 == 3 ? ERFEKit::Scorcher : ERFEKit::Rattler;
	ARFETrooper* Man = Recruit(Kit);
	if (!Man) { return nullptr; }
	// The barracks are midway, so the nearest bunker with room is a tie. It goes to the one with fewer people.
	const int32 Room = URFETuning::Get().PerBunker, AtReed = CountAt(-1), AtBell = CountAt(1);
	const bool bReed = Map->Site(-1)->IsStanding(), bBell = Map->Site(1)->IsStanding();
	int32 To = AtReed <= AtBell ? -1 : 1;
	if (bReed != bBell) { const int32 Up = bReed ? -1 : 1; if ((bReed ? AtReed : AtBell) < Room) { To = Up; } }
	if (PickCamp(nullptr) && Kit != ERFEKit::Patcher && FMath::Min(AtReed, AtBell) >= 5)
	{
		Man->Appear(Map->Barracks(), ERFEOrder::Outpost);
		Say(this, FString::Printf(TEXT("%s is on the way to the outpost"), *Man->Called()), RFEColor::Bone());
		return Man;
	}
	ARFEVoices::Cue(this, TEXT("Arrive"), Man);
	Man->Appear(Map->Barracks() + FVector(0, FMath::FRandRange(-40.f, 40.f), 0), To < 0 ? ERFEOrder::Reed : ERFEOrder::Bell);
	Say(this, FString::Printf(TEXT("%s is on the way to %s"), *Man->Called(), To < 0 ? TEXT("Reed") : TEXT("Bell")), RFEColor::Bone());
	return Man;
}

int32 ARFESiege::Alive() const { int32 N = 0; for (const ARFETrooper* T : Squad) { N += T->IsAlive(); } return N; }

int32 ARFESiege::CountAt(int32 Side) const
{
	const ARFESoldier* Me = Player();
	int32 N = Me && Map->ShelterAt(Me->Feet()) == Side ? 1 : 0;
	for (const ARFETrooper* T : Squad) { N += T->IsAlive() && T->Belongs() == Side; }
	return N;
}

FTransform ARFESiege::PostAt(int32 Side, int32 Post) const
{
	static const FVector At[] = { { 212, -165, 45 }, { 212, 130, 45 }, { 212, -275, 45 }, { 212, 30, 45 }, { 40, -292, 45 }, { 40, 292, 45 }, { 155, -292, 45 }, { 155, 292, 45 } };
	const FVector P = At[FMath::Clamp(Post, 0, 7)];
	return FTransform(FRotator(0, Post < 4 ? 0 : P.Y < 0 ? -90 : 90, 0), Map->Center(Side) + P);
}

int32 ARFESiege::TakePost(int32 Side, const ARFETrooper* Who, int32 Not) const
{
	// Eight to a bunker, and the player always counts as one of them there.
	const ARFESoldier* Me = Player();
	const bool bMe = Me && Map->ShelterAt(Me->Feet()) == Side;
	int32 Held = 0;
	bool bTaken[8] = {};
	for (const ARFETrooper* T : Squad) { if (T != Who && T->IsAlive() && T->Belongs() == Side && T->GetPost() != INDEX_NONE) { bTaken[T->GetPost()] = true; ++Held; } }
	if (Held + (bMe ? 1 : 0) >= URFETuning::Get().PerBunker) { return INDEX_NONE; }
	for (int32 i = 0; i < 8; ++i)
	{
		if (bTaken[i] || i == Not) { continue; }
		if (bMe && FVector::Dist2D(PostAt(Side, i).GetLocation(), Me->Feet()) < 62.f) { continue; }
		return i;
	}
	return INDEX_NONE;
}

int32 ARFESiege::GuardIndex(const ARFETrooper& Who) const
{
	int32 N = 0;
	for (const ARFETrooper* T : Squad) { if (T == &Who) { break; } N += T->IsAlive() && T->Belongs() == Who.Belongs() && T->GetPost() == INDEX_NONE; }
	return N;
}

int32 ARFESiege::FollowIndex(const ARFETrooper& Who) const
{
	int32 N = 0;
	for (const ARFETrooper* T : Squad) { if (T == &Who) { break; } N += T->IsAlive() && T->GetOrder() == ERFEOrder::Follow; }
	return N;
}

bool ARFESiege::AtSides(int32 Side) const
{
	const FVector C = Map->Center(Side);
	for (const ARFEFoe* F : Foes)
	{
		if (!F->IsActive() || F->Flies()) { continue; }
		const FVector D = F->GetActorLocation() - C;
		if (D.X > -420.f && D.X < 380.f && FMath::Abs(D.Y) > 400.f && FMath::Abs(D.Y) < 620.f) { return true; }
	}
	return false;
}

int32 ARFESiege::CountSorties(int32 Side) const
{
	int32 N = 0;
	for (const ARFETrooper* T : Squad) { N += T->IsAlive() && T->Belongs() == Side && T->IsOnSortie(); }
	return N;
}

ARFETarget* ARFESiege::PickMark(const ARFETrooper& Who, const FVector& Eye, float Range) const
{
	// The nearest four are worth a look. Traces cost more than distances.
	TArray<TPair<float, ARFEFoe*>, TInlineAllocator<48>> Near;
	for (ARFEFoe* F : Foes)
	{
		if (!F->IsActive()) { continue; }
		const float Gap = FVector::Dist(F->Center(), Eye);
		if (F->IsUnseen(Eye)) { continue; }
		if (Gap < Range * (Weather->IsLit(F->GetActorLocation()) ? 1.f : 1.f - 0.4f * Weather->GetFog())) { Near.Add({ Gap * (F->GetPrey() ? 0.7f : 1.f) * FMath::FRandRange(0.85f, 1.15f), F }); }
	}
	Near.Sort([](const TPair<float, ARFEFoe*>& A, const TPair<float, ARFEFoe*>& B) { return A.Key < B.Key; });
	for (int32 i = 0; i < FMath::Min(4, Near.Num()); ++i)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, Eye, Near[i].Value->Center(), FCollisionObjectQueryParams(ECC_WorldStatic))) { return Near[i].Value; }
	}
	return nullptr;
}

void ARFESiege::NoteLost(ARFETrooper& Who)
{
	++Lost;
	Say(this, FString::Printf(TEXT("%s is down"), *Who.Called()), RFEColor::Coral());
	ARFEVoices::Cue(this, TEXT("ManDown"));
}

// Orders

ARFETrooper* ARFESiege::Pointed() const
{
	const ARFESoldier* Me = Player();
	if (!Me || !IsOn()) { return nullptr; }
	const FVector Eye = Me->GetPawnViewLocation(), Dir = Me->GetControlRotation().Vector();
	ARFETrooper* Best = nullptr;
	float BestAngle = 1.e9f;
	for (ARFETrooper* Man : Squad)
	{
		if (!Man->IsAlive()) { continue; }
		for (const FVector& Point : { Man->Chest(), Man->Head(), Man->GetActorLocation() + FVector(0, 0, 60) })
		{
			const FVector To = Point - Eye;
			const float Gap = To.Size(), Off = FMath::Acos(FMath::Clamp(FVector::DotProduct(To / FMath::Max(1.f, Gap), Dir), -1.0, 1.0));
			// Half a metre at the target, and never less than two and a half degrees far away.
			if (Gap > 7000.f || Off > FMath::Max(FMath::Atan2(45.f, Gap), 0.044f) || Off >= BestAngle) { continue; }
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, Eye, Point, FCollisionObjectQueryParams(ECC_WorldStatic))) { continue; }
			Best = Man;
			BestAngle = Off;
		}
	}
	return Best;
}

void ARFESiege::Select()
{
	Selected = Pointed();
	SelectedFor = Selected ? 7.f : 0.f;
	ARFEFx::Play2D(this, Selected ? TEXT("S_Pick") : TEXT("S_Deny"), 0.6f);
	if (!Selected) { Say(this, TEXT("Point at a soldier first"), RFEColor::Bone()); }
}

bool ARFESiege::OrderOne(ARFETrooper* Man, ERFEOrder What, FString& Line)
{
	if (What == ERFEOrder::Hold)
	{
		// The ground under the crosshair, or where they stand when it points at nothing walkable.
		const ARFESoldier* Me = Player();
		const FVector Eye = Me->GetPawnViewLocation();
		FVector Spot = Man->Feet();
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Eye, Eye + Me->GetControlRotation().Vector() * 4000.f, FCollisionObjectQueryParams(ECC_WorldStatic)) && Hit.ImpactNormal.Z > 0.7f)
		{
			const int32 In = Map->ShelterAt(Hit.ImpactPoint + FVector(0, 0, 10));
			const int32 Node = Map->Ways().NodeAt(Hit.ImpactPoint);
			if (In == 2) { Man->Give(ERFEOrder::Hold, Hit.ImpactPoint); }
			if (In == -1 || In == 1 || (Node != INDEX_NONE && FVector::Dist(Map->Ways().PointOf(Node), Hit.ImpactPoint) < 130.f && Map->WallAt(Hit.ImpactPoint, 40.f) == 0)) { Spot = Hit.ImpactPoint; }
		}
		Man->Give(What, Spot);
		Marker->SetWorldLocation(Spot + FVector(0, 0, 3));
		MarkerFor = 4.f;
		Line = FString::Printf(TEXT("%s holds that spot"), *Man->Called());
	}
	else if (What == ERFEOrder::Outpost)
	{
		const bool bCan = PickCamp(Man) != nullptr;
		if (!bCan)
		{
			Line = GetOutpost() ? TEXT("The outposts are full") : TEXT("There is no outpost. Build one with a Patcher");
			return false;
		}
		Man->Give(What);
		Line = FString::Printf(TEXT("%s goes to the outpost"), *Man->Called());
	}
	else if (What == ERFEOrder::Follow)
	{
		Man->Give(What);
		Line = FString::Printf(TEXT("%s follows you"), *Man->Called());
	}
	else
	{
		const int32 Side = What == ERFEOrder::Reed ? -1 : 1;
		const bool bFull = CountAt(Side) - (Man->Belongs() == Side ? 1 : 0) >= URFETuning::Get().PerBunker;
		Man->Give(What);
		const TCHAR* Where = Side < 0 ? TEXT("Reed") : TEXT("Bell");
		Line = !Map->Site(Side)->IsStanding() ? FString::Printf(TEXT("%s goes to what is left of %s"), *Man->Called(), Where)
			: bFull ? FString::Printf(TEXT("%s is full. %s guards outside"), Where, *Man->Called()) : FString::Printf(TEXT("%s goes to %s"), *Man->Called(), Where);
	}
	return true;
}

void ARFESiege::Order(ERFEOrder What)
{
	TArray<ARFETrooper*> Men;
	FString Group, Line;
	if (bRadio)
	{
		const TArray<FRadioRow> Rows = RadioRows();
		if (!Rows.IsValidIndex(RadioRow)) { return; }
		if (const int32 Deal = Rows[RadioRow].Deal; Deal != INDEX_NONE)
		{
			RadioAge = 0.f;
			if (Deal < 3) { Train(static_cast<ETrain>(Deal)); }
			else if (!CallFlare(true)) { ARFEFx::Play2D(this, TEXT("S_Deny"), 0.6f); Say(this, TEXT("No flare ready yet"), RFEColor::Bone()); }
			return;
		}
		Men = Rows[RadioRow].Men;
		if (Men.Num() > 1) { Group = Rows[RadioRow].Name; }
		RadioAge = 0.f;
	}
	else if (Selected && Selected->IsAlive()) { Men.Add(Selected); }
	if (Men.IsEmpty()) { return; }
	ARFETrooper* First = nullptr;
	int32 Did = 0;
	for (ARFETrooper* M : Men) { FString One; if (OrderOne(M, What, One)) { ++Did; if (!First) { First = M; Line = One; } } else if (!First) { Line = One; } }
	if (!First)
	{
		ARFEFx::Play2D(this, TEXT("S_Deny"), 0.6f);
		Say(this, Line, RFEColor::Bone());
		return;
	}
	if (bRadio) { ++RadioOrders; }
	if (!Group.IsEmpty())
	{
		static const TCHAR* const Where[] = { TEXT("to Reed"), TEXT("to Bell"), TEXT("to you"), TEXT("to that spot"), TEXT("to the outpost") };
		Line = FString::Printf(TEXT("%d soldiers go %s"), Did, Where[static_cast<int32>(What)]);
	}
	ARFEFx::Play2D(this, TEXT("S_Order"), 0.8f);
	static const TCHAR* const Answers[] = { TEXT("AckReed"), TEXT("AckBell"), TEXT("AckFollow"), TEXT("AckHold"), TEXT("AckOutpost") };
	ARFEVoices::Cue(this, Answers[static_cast<int32>(What)], First);
	Say(this, Line, RFEColor::Mint());
	Selected = nullptr;
	SelectedFor = 0.f;
}

TArray<ARFESiege::FRadioRow> ARFESiege::RadioRows() const
{
	TArray<FRadioRow> Rows;
	FRadioRow All{ TEXT("Everyone"), FString(), {} }, AtReed{ TEXT("All at Reed"), FString(), {} }, AtBell{ TEXT("All at Bell"), FString(), {} }, Fixers{ TEXT("All Patchers"), FString(), {} };
	for (ARFETrooper* M : Squad)
	{
		if (!M->IsAlive()) { continue; }
		All.Men.Add(M);
		if (M->Belongs() == -1) { AtReed.Men.Add(M); }
		if (M->Belongs() == 1) { AtBell.Men.Add(M); }
		if (M->GetKit() == ERFEKit::Patcher) { Fixers.Men.Add(M); }
	}
	for (const FRadioRow& G : { All, AtReed, AtBell, Fixers }) { if (G.Men.Num() > 1) { Rows.Add(G); Rows.Last().Note = FString::Printf(TEXT("%d"), G.Men.Num()); } }
	static const TCHAR* const Kits[] = { TEXT("rifle"), TEXT("flame"), TEXT("repairs") };
	static const TCHAR* const Jobs[] = { TEXT("Reed"), TEXT("Bell"), TEXT("with you"), TEXT("holding"), TEXT("outpost") };
	for (ARFETrooper* M : All.Men) { Rows.Add({ M->Called(), FString::Printf(TEXT("%s   %s   %d"), Kits[static_cast<int32>(M->GetKit())], Jobs[static_cast<int32>(M->GetOrder())], FMath::CeilToInt32(M->GetHealth())), { M } }); }
	// Things to ask for that are not soldiers. They come last, one step up from the top.
	const ARFEGameMode* Game = GameOf(this);
	static const TCHAR* const Deals[] = { TEXT("Train: armor"), TEXT("Train: welding"), TEXT("Train: aim") };
	if (Game && Game->Upgrades > 0) { for (int32 i = 0; i < 3; ++i) { if (Trained[i] < 2) { Rows.Add({ Deals[i], FString::Printf(TEXT("level %d"), Trained[i] + 1), {}, i }); } } }
	Rows.Add({ TEXT("Fire a flare"), FlareWait > 0.f ? TEXT("loading") : TEXT("ready"), {}, 3 });
	return Rows;
}

void ARFESiege::SetRadio(bool bOn)
{
	bRadio = bOn && IsOn();
	RadioAge = 0.f;
	if (bRadio) { RadioRow = FMath::Clamp(RadioRow, 0, FMath::Max(0, RadioRows().Num() - 1)); }
	ARFEFx::Play2D(this, bRadio ? TEXT("S_Pick") : TEXT("S_Deny"), 0.45f, bRadio ? 1.f : 1.3f);
}

void ARFESiege::RadioStep(int32 By)
{
	const int32 N = RadioRows().Num();
	if (N > 0) { RadioRow = (RadioRow + By + N) % N; }
	RadioAge = 0.f;
	ARFEFx::Play2D(this, TEXT("S_Tick"), 0.35f, 1.6f);
}

FTransform ARFESiege::SpawnPoint() const
{
	for (const int32 Side : { LastShelter, -LastShelter })
	{
		if (Map->Site(Side)->IsStanding()) { return FTransform(FRotator::ZeroRotator, Map->Center(Side) + FVector(60, -90, 95)); }
	}
	return FTransform(FRotator::ZeroRotator, Map->Barracks() + FVector(120, 0, 95));
}
