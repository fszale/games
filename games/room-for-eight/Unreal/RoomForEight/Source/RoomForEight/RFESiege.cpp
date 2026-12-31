#include "RFESiege.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFELane.h"
#include "RFELethari.h"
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
	/** Waves change at 1:15, 2:40 and 4:15. */
	constexpr float Starts[] = { 0.f, 75.f, 160.f, 255.f, 360.f };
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
	for (int32 i = 0; i < 14; ++i)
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
	const int32 Want[] = { 40, 6, 4, 4, 2, 6, 2, 3 };
	for (int32 k = 0; k < static_cast<int32>(ERFEFoe::Count); ++k) { for (int32 i = 0; i < Want[k]; ++i) { Grab(static_cast<ERFEFoe>(k)); } }
	UE_LOG(LogRFE, Display, TEXT("Siege: %d enemies waiting, %d places at the walls"), Foes.Num(), Slots.Num());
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
	Map->Outpost = bUp ? Which : nullptr;
	Map->Ways().Shut(C + FVector(-240, -285, 0), C + FVector(265, 285, 0), bUp);
	Remap();
	for (ARFEOutpost* P : Plots) { if (P != Which && bUp && !P->IsStanding()) { P->Remove(); } }
	ARFEVoices::Cue(this, bUp ? TEXT("OutpostUp") : TEXT("OutpostDown"));
	if (bUp) { Say(this, FString::Printf(TEXT("Outpost is up %s. It heals, supplies and holds four"), Which->GetPlace()), RFEColor::Mint()); }
	else if (IsOn()) { Say(this, FString::Printf(TEXT("The outpost %s is gone"), Which->GetPlace()), RFEColor::Coral()); }
}

int32 ARFESiege::OutpostCount() const
{
	const ARFESoldier* Me = Player();
	int32 N = Me && Map->ShelterAt(Me->Feet()) == 2 ? 1 : 0;
	for (const ARFETrooper* T : Squad) { N += T->IsAlive() && T->GetOrder() == ERFEOrder::Outpost; }
	return N;
}

int32 ARFESiege::OutpostIndex(const ARFETrooper& Who) const
{
	int32 N = 0;
	for (const ARFETrooper* T : Squad) { if (T == &Who) { break; } N += T->IsAlive() && T->GetOrder() == ERFEOrder::Outpost; }
	return N;
}

ARFEOutwork* ARFESiege::RaidNear(const FVector& At, float Range) const
{
	ARFEOutwork* Best = nullptr;
	auto Try = [&](ARFEOutwork* W) { if (W && W->IsTarget()) { const float Gap = FVector::Dist2D(At, W->GetActorLocation()); if (Gap < Range) { Range = Gap; Best = W; } } };
	Try(Cannon);
	Try(GetOutpost());
	return Best;
}

int32 ARFESiege::Raiding(const ARFEOutwork* What) const { int32 N = 0; for (const ARFEFoe* F : Foes) { N += F->IsActive() && F->GetRaid() == What; } return N; }

void ARFESiege::HitOutworks(const FVector& At, float Amount)
{
	auto Try = [&](ARFEOutwork* W) { if (W && W->IsTarget() && FVector::Dist2D(At, W->GetActorLocation()) < W->Reach + 70.f && At.Z < W->GetActorLocation().Z + 420.f) { W->Hit(Amount, At); } };
	Try(Cannon);
	Try(GetOutpost());
}

ARFESoldier* ARFESiege::Player() const { return Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0)); }

const TCHAR* ARFESiege::DifficultyName(ERFEDifficulty D) { return D == ERFEDifficulty::Easy ? TEXT("Easy") : D == ERFEDifficulty::Medium ? TEXT("Medium") : TEXT("Hard"); }
float ARFESiege::WaveStart(int32 Wave) { return Starts[FMath::Clamp(Wave, 0, Waves)]; }

int32 ARFESiege::GetWave() const
{
	for (int32 i = Waves - 1; i > 0; --i) { if (Clock >= Starts[i]) { return i; } }
	return 0;
}

void ARFESiege::ScanBreaks(TArray<float>& Out) const
{
	for (int32 i = 1; i < Arrivals.Num(); ++i) { for (int32 w = 1; w < Waves; ++w) { if (Arrivals[i].At >= Starts[w] && Arrivals[i - 1].At < Starts[w]) { Out.Add(Arrivals[i].At - Arrivals[i - 1].At); } } }
}

float ARFESiege::GetBreak() const
{
	if (!bWaves || !Arrivals.IsValidIndex(NextArrival)) { return 0.f; }
	auto WaveOf = [](float At) { for (int32 i = Waves - 1; i > 0; --i) { if (At >= Starts[i]) { return i; } } return 0; };
	const int32 Coming = WaveOf(Arrivals[NextArrival].At);
	return NextArrival > 0 && WaveOf(Arrivals[NextArrival - 1].At) < Coming ? FMath::Max(0.f, Arrivals[NextArrival].At - Clock) : 0.f;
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
	if (ARFEOutpost* P = GetOutpost()) { P->Remove(); Map->Outpost = nullptr; Map->Ways().Shut(FVector(-1.e6f), FVector(1.e6f), false); Remap(); }
	for (ARFEOutpost* P : Plots) { P->Remove(); }
	Work = 0.f;
	CreditAge = 100.f;
	bCannonCalled = bOutpostTime = bRadio = false;
	RadioRow = RadioOrders = 0;
	Arrivals.Reset();
	HoleFree.Reset();
	Selected = nullptr;
	Marker->SetVisibility(false);
	Clock = Fallen = RoadHeld = SelectedFor = 0.f;
	Kills = MyKills = Lost = NextArrival = NextName = 0;
	WaveSeen = QuietSeen = -1;
	LastTick = 0;
	bRoadDone = bRoadPaid = bFirstPaid = false;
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
	auto Pack = [&](float At, ERFEFoe Kind, int32 Side, int32 Count, float Gap)
	{
		const int32 N = Kind == ERFEFoe::Skirl ? FMath::Max(1, FMath::CeilToInt32(Count * Share)) : Count;
		for (int32 i = 0; i < N; ++i) { Arrivals.Add({ At + i * Gap, Kind, Side }); }
	};
	using K = ERFEFoe;
	constexpr int32 R = -1, B = 1;
	// One: the Chorus feels out both bunkers.
	Pack(4, K::Skirl, R, 10, 0.9f);
	Pack(22, K::Weeper, R, 2, 3.f);
	Pack(34, K::Skirl, B, 11, 0.9f);
	Pack(46, K::Weeper, B, 2, 3.f);
	Pack(56, K::Skirl, R, 6, 0.8f);
	// Two: the Lethari, slower and armoured.
	const float W2 = Starts[1] + Quiet * 0.5f;
	Pack(W2, K::Strider, R, 3, 4.f);
	Pack(W2 + 14, K::Skiff, B, 1, 0.f);
	Pack(W2 + 24, K::Strider, B, 3, 4.f);
	Pack(W2 + 34, K::Anchor, R, 1, 0.f);
	Pack(W2 + 48, K::Skiff, R, 1, 0.f);
	// Three: the full swarm.
	const float W3 = Starts[2] + Quiet * 0.5f;
	Pack(W3, K::Skirl, B, 10, 0.8f);
	Pack(W3 + 4, K::Borer, R, 1, 0.f);
	Pack(W3 + 8, K::Borer, B, 1, 0.f);
	Pack(W3 + 12, K::Spitter, R, 2, 5.f);
	Pack(W3 + 18, K::Husher, R, 1, 0.f);
	Pack(W3 + 24, K::Weeper, B, 3, 3.f);
	Pack(W3 + 32, K::Skirl, R, 12, 0.7f);
	Pack(W3 + 40, K::Spitter, B, 2, 5.f);
	Pack(W3 + 46, K::Skirl, B, 10, 0.8f);
	Pack(W3 + 52, K::Husher, B, 1, 0.f);
	Pack(W3 + 60, K::Borer, R, 1, 0.f);
	// Four: both at once.
	const float W4 = Starts[3] + Quiet * 0.5f;
	Pack(W4, K::Skirl, R, 14, 0.7f);
	Pack(W4 + 6, K::Strider, B, 3, 4.f);
	Pack(W4 + 16, K::Borer, R, 1, 0.f);
	Pack(W4 + 20, K::Skirl, B, 14, 0.7f);
	Pack(W4 + 28, K::Anchor, B, 1, 0.f);
	Pack(W4 + 34, K::Borer, B, 1, 0.f);
	Pack(W4 + 40, K::Weeper, R, 3, 3.f);
	Pack(W4 + 46, K::Skiff, R, 2, 5.f);
	Pack(W4 + 52, K::Skirl, R, 14, 0.7f);
	Pack(W4 + 60, K::Husher, B, 1, 0.f);
	Pack(W4 + 64, K::Strider, R, 2, 4.f);
	Pack(W4 + 70, K::Skirl, B, 12, 0.7f);
	Arrivals.Sort([](const FArrival& X, const FArrival& Y) { return X.At < Y.At; });
	NextArrival = 0;
}

void ARFESiege::SetClock(float Now)
{
	Clock = Now;
	NextArrival = 0;
	while (Arrivals.IsValidIndex(NextArrival) && Arrivals[NextArrival].At < Clock) { ++NextArrival; }
	WaveSeen = GetWave() - 1;
}

void ARFESiege::TickWaves(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	ARFEGameMode* Game = GameOf(this);
	const int32 Wave = GetWave();
	if (bWaves && Wave != WaveSeen)
	{
		WaveSeen = Wave;
		if (Wave == 1 && !bFirstPaid)
		{
			bFirstPaid = true;
			++Game->Upgrades;
			ARFEFx::Play2D(this, TEXT("S_Ready"), 0.9f);
			Say(this, TEXT("You held the first wave. A shield level is ready"), RFEColor::Mint());
		}
		if (Wave == 2 && bRoadDone && !bRoadPaid)
		{
			bRoadPaid = true;
			++Game->Upgrades;
			ARFEFx::Play2D(this, TEXT("S_Ready"), 0.9f);
			Say(this, TEXT("The high road held. Another shield level is ready"), RFEColor::Mint());
		}
		static const TCHAR* const Lines[] = { TEXT("The Chorus is coming up through the salt"), TEXT("Lethari in the sky. Hold the high road clear for 20 seconds"), TEXT("The Chorus again, all of it. Watch the walls"), TEXT("Both of them. Hold until six") };
		ARFEFx::Play2D(this, Wave == 1 ? TEXT("S_HornLethari") : TEXT("S_HornSwarm"), 0.9f);
		if (Wave == 3) { ARFEFx::Play2D(this, TEXT("S_HornLethari"), 0.8f); }
		static const TCHAR* const Calls[] = { TEXT("WaveChorus"), TEXT("WaveLethari"), TEXT("WaveAgain"), TEXT("WaveLast") };
		ARFEVoices::Cue(this, Calls[Wave]);
		Say(this, Lines[Wave], Wave == 1 ? RFEColor::Violet() : RFEColor::Coral());
	}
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
	if (!bCannonCalled && Work >= T.CannonNeed && Clock >= T.CannonFrom && Clock < Length - 25.f) { CallCannon(); }
	while (bWaves && Arrivals.IsValidIndex(NextArrival) && Arrivals[NextArrival].At <= Clock)
	{
		const FArrival& A = Arrivals[NextArrival++];
		Spawn(A.Kind, A.Side);
	}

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
			Say(this, TEXT("The high road is ours. The shield level comes when this wave ends"), RFEColor::Mint());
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
	// The lift locks at six o'clock. With nothing standing there is no overtime.
	else if (bWaves && Clock >= Length) { State = bAny ? EState::Won : EState::Lost; }
	if (State != EState::Fighting)
	{
		UE_LOG(LogRFE, Display, TEXT("Siege: %s at %.0f s, %d broken, %d by the player, %d lost"), State == EState::Won ? TEXT("held") : TEXT("lost"), Clock, Kills, MyKills, Lost);
		if (State == EState::Won) { for (ARFEFoe* F : Foes) { if (F->IsUp()) { F->SetDormant(true); } } }
		ARFEVoices::Cue(this, State == EState::Won ? TEXT("Won") : TEXT("Lost"));
		ARFEFx::Play2D(this, State == EState::Won ? TEXT("S_Rebuilt") : TEXT("S_Collapse"), 1.f, 0.8f);
		Game->OnSiegeOver();
	}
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
	if (bRadio && (RadioAge > 9.f || Alive() == 0 || !Player() || Player()->IsDown())) { bRadio = false; }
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
	static UClass* const Classes[] = { ARFEHuntSkirl::StaticClass(), ARFEWeeper::StaticClass(), ARFELobber::StaticClass(), ARFEBorer::StaticClass(), ARFEHusher::StaticClass(), ARFEStrider::StaticClass(), ARFEAnchor::StaticClass(), ARFESkiff::StaticClass() };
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
	Around(GetOutpost());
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
	if (GetOutpost() && OutpostCount() < URFETuning::Get().OutpostRoom && Kit != ERFEKit::Patcher && FMath::Min(AtReed, AtBell) >= 5)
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
		if (Gap < Range) { Near.Add({ Gap * (F->GetPrey() ? 0.7f : 1.f) * FMath::FRandRange(0.85f, 1.15f), F }); }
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
		const bool bCan = GetOutpost() && OutpostCount() - (Man->GetOrder() == ERFEOrder::Outpost ? 1 : 0) < URFETuning::Get().OutpostRoom;
		if (!bCan)
		{
			Line = GetOutpost() ? TEXT("The outpost is full") : TEXT("There is no outpost. Build one with a Patcher");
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
	return Rows;
}

void ARFESiege::SetRadio(bool bOn)
{
	bRadio = bOn && IsOn() && Alive() > 0;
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
