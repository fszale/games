#include "RFEVoices.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFEOutwork.h"
#include "RFESiege.h"
#include "RFESoldier.h"
#include "RFESwarm.h"
#include "RFETrooper.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const FRFELine Table[] = {
#include "RFEVoiceLines.inl"
	};
	constexpr float Again = 120.f;
	bool Is(const TCHAR* A, const TCHAR* B) { return FCString::Strcmp(A, B) == 0; }
}

TConstArrayView<FRFELine> ARFEVoices::Lines() { return Table; }

ARFEVoices::ARFEVoices()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Radio = CreateDefaultSubobject<UAudioComponent>(TEXT("Radio"));
	Radio->SetupAttachment(RootComponent);
	Radio->bAutoActivate = false;
	Radio->bAllowSpatialization = false;
	Radio->SetUsingAbsoluteLocation(true);
	// Talk among soldiers comes from where they stand and carries across a bunker and a bit beyond.
	Radio->bOverrideAttenuation = true;
	Radio->AttenuationOverrides.bAttenuate = true;
	Radio->AttenuationOverrides.bSpatialize = true;
	Radio->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	Radio->AttenuationOverrides.AttenuationShapeExtents = FVector(900.f);
	Radio->AttenuationOverrides.FalloffDistance = 5200.f;
}

void ARFEVoices::BeginPlay()
{
	Super::BeginPlay();
	const FDateTime Now = FDateTime::Now();
	Today = Now.GetYear() * 10000 + Now.GetMonth() * 100 + Now.GetDay();
	// Loaded up front, so nobody clears their throat from disk mid-fight.
	for (int32 i = 0; i < UE_ARRAY_COUNT(Table); ++i)
	{
		for (int32 V = 0; V <= 6; ++V)
		{
			const TCHAR Who = V == 0 ? TEXT('C') : static_cast<TCHAR>(TEXT('0') + V);
			if (Table[i].Who != Who && !(Table[i].Who == TEXT('*') && V > 0)) { continue; }
			const FString Name = FString::Printf(TEXT("V_%s_%c"), Table[i].Name, Who);
			if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/Voice/%s.%s"), *Name, *Name), nullptr, LOAD_Quiet | LOAD_NoWarn)) { Clips.Add(Name, S); }
		}
	}
	Recorded = Clips.Num();
	UE_LOG(LogRFE, Display, TEXT("Voices: %d lines, %d recordings"), static_cast<int32>(UE_ARRAY_COUNT(Table)), Recorded);
}

USoundBase* ARFEVoices::Clip(int32 Line, int32 Voice) const
{
	const TObjectPtr<USoundBase>* S = Clips.Find(FString::Printf(TEXT("V_%s_%c"), Table[Line].Name, Voice == 0 ? TEXT('C') : static_cast<TCHAR>(TEXT('0') + Voice)));
	return S ? S->Get() : nullptr;
}

/** 3 cuts off anything lower. 0 only fills a silence. */
int32 ARFEVoices::RankOf(const TCHAR* When)
{
	for (const TCHAR* W : { TEXT("ReedHalf"), TEXT("BellHalf"), TEXT("ReedLow"), TEXT("BellLow"), TEXT("ReedDown"), TEXT("BellDown"), TEXT("BothDown"), TEXT("CannonOut"), TEXT("OutpostDown"), TEXT("Won"), TEXT("Lost"), TEXT("SeeBoss"), TEXT("WaveBoss"), TEXT("WaveDark"), TEXT("Storm"), TEXT("Nest"), TEXT("WaveDrop"), TEXT("DropLost"), TEXT("BossDead") }) { if (Is(W, When)) { return 3; } }
	for (const TCHAR* W : { TEXT("NiceShot"), TEXT("Arrive"), TEXT("Repair"), TEXT("CannonHit"), TEXT("Grenade") }) { if (Is(W, When)) { return 1; } }
	return Is(When, TEXT("Banter")) || Is(When, TEXT("FightTalk")) || Is(When, TEXT("RunTalk")) ? 0 : 2;
}

/** Seconds before the same kind of remark is welcome again. */
float ARFEVoices::RestOf(const TCHAR* When)
{
	static const TPair<const TCHAR*, float> Rests[] = { { TEXT("SeeSliver"), 50.f }, { TEXT("SeeBoss"), 400.f }, { TEXT("Flare"), 20.f }, { TEXT("BossHurt"), 12.f }, { TEXT("SeeFlyer"), 45.f }, { TEXT("SeeBorer"), 45.f }, { TEXT("SeeAnchor"), 60.f }, { TEXT("Swarm"), 45.f }, { TEXT("HurtMan"), 14.f }, { TEXT("ManDown"), 9.f }, { TEXT("PlayerLow"), 22.f },
		{ TEXT("Repair"), 50.f }, { TEXT("Grenade"), 16.f }, { TEXT("NiceShot"), 25.f }, { TEXT("CannonHit"), 22.f }, { TEXT("CannonLow"), 20.f }, { TEXT("Arrive"), 50.f }, { TEXT("Thanks"), 4.f } };
	for (const auto& R : Rests) { if (Is(R.Key, When)) { return R.Value; } }
	return 0.f;
}

void ARFEVoices::Cue(const UObject* Context, const TCHAR* When, const ARFETrooper* Who)
{
	const ARFEGameMode* G = Context->GetWorld()->GetAuthGameMode<ARFEGameMode>();
	if (G && G->GetVoices()) { G->GetVoices()->Call(When, Who); }
}

/** A living soldier with that voice, 0 for any, close to the player first. */
const ARFETrooper* ARFEVoices::Nearest(int32 Voice, float Range) const
{
	const ARFEGameMode* G = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!G || !G->GetSiege() || !Me) { return nullptr; }
	const ARFETrooper* Best = nullptr;
	for (const ARFETrooper* T : G->GetSiege()->GetSquad())
	{
		if (!T->IsAlive() || (Voice != 0 && T->GetVoice() != Voice)) { continue; }
		const float Gap = FVector::Dist(T->GetActorLocation(), Me->GetActorLocation());
		if (Gap < Range) { Range = Gap; Best = T; }
	}
	return Best;
}

bool ARFEVoices::Call(const TCHAR* When, const ARFETrooper* Who)
{
	const FName Kind(When);
	if (const float* Until = Quiet.Find(Kind); Until && Clock < *Until) { return false; }
	const int32 Level = RankOf(When);
	TArray<TPair<int32, int32>, TInlineAllocator<16>> Open;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Table); ++i)
	{
		const FRFELine& L = Table[i];
		if (!Is(L.When, When) || !InDate(L, Today)) { continue; }
		int32 V = 0;
		if (L.Who != TEXT('C'))
		{
			if (!Who) { Who = Nearest(0, 1.e6f); }
			if (!Who) { return false; }
			V = Who->GetVoice();
		}
		const float* Before = Last.Find(FString::Printf(TEXT("%s_%d"), L.Name, V));
		// A real warning is worth hearing twice. Nothing else is.
		if (Before && Clock - *Before < Again && Level < 3) { continue; }
		if (Queue.ContainsByPredicate([i, V](const FWant& W) { return W.Line == i && W.Voice == V; })) { continue; }
		Open.Add({ i, V });
	}
	if (Open.IsEmpty()) { return false; }
	const TPair<int32, int32> Pick = Open[FMath::RandHelper(Open.Num())];
	Quiet.Add(Kind, Clock + RestOf(When));
	const FWant Want{ Pick.Key, Pick.Value, Level, Clock + (Level >= 3 ? 9.f : Level == 2 ? 3.5f : 1.2f), Who && Pick.Value > 0 ? Who->Called() : FString() };
	if (!IsTalking() || Level > Rank)
	{
		if (IsTalking() && Said.Num() > 0) { Said.Last().bCut = true; }
		Rest.Reset();
		Play(Want);
		return true;
	}
	Queue.Add(Want);
	Queue.StableSort([](const FWant& A, const FWant& B) { return A.Rank > B.Rank; });
	if (Queue.Num() > 3) { Queue.SetNum(3); }
	return true;
}

void ARFEVoices::Play(const FWant& Want)
{
	const FRFELine& L = Table[Want.Line];
	Rank = Want.Rank;
	const float Pitch = FMath::FRandRange(0.965f, 1.035f);
	USoundBase* S = Clip(Want.Line, Want.Voice);
	const float Volume = URFEProfile::Get().VoiceVolume;
	Radio->Stop();
	if (S && Volume > 0.f)
	{
		Radio->SetSound(S);
		Radio->SetPitchMultiplier(Pitch);
		Speaker = Want.Rank == 0 ? Nearest(Want.Voice, 6000.f) : nullptr;
		Radio->bAllowSpatialization = Speaker.IsValid();
		Radio->bOverrideAttenuation = Speaker.IsValid();
		if (Speaker.IsValid()) { Radio->SetWorldLocation(Speaker->Head()); }
		Radio->SetVolumeMultiplier(Volume * (Want.Rank == 0 ? 0.92f : 1.f));
		Radio->Play();
	}
	const float Length = S ? S->GetDuration() / Pitch : 0.5f + FCString::Strlen(L.Words) * 0.055f;
	Ends = Clock + Length + (Rest.Num() > 0 ? 0.28f : 0.12f);
	Last.Add(FString::Printf(TEXT("%s_%d"), L.Name, Want.Voice), Clock);
	Said.Add({ Clock, FString::Printf(TEXT("%s_%d"), L.Name, Want.Voice), Want.Rank, false });
	// Control's lines already have their own captions.
	if (!Want.Name.IsEmpty()) { if (ARFEGameMode* G = GetWorld()->GetAuthGameMode<ARFEGameMode>()) { G->Say(FString::Printf(TEXT("%s:  %s"), *Want.Name, L.Words), RFEColor::Bone()); } }
}

void ARFEVoices::Hush()
{
	Queue.Reset();
	Rest.Reset();
	Radio->Stop();
	Ends = 0.f;
	NextChat = Clock + FMath::FRandRange(9.f, 16.f);
}

bool ARFEVoices::Chat(const TCHAR* When)
{
	// Short shouts come round again sooner than jokes do.
	const float Stale = Is(When, TEXT("Banter")) ? Again * 4.f : Again * 1.1f;
	if (IsTalking()) { return false; }
	// Conversations whose every voice is alive and which nobody has heard lately.
	TArray<int32> Open;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Table); ++i)
	{
		if (!Is(Table[i].When, When) || Table[i].Turn != 0 || !InDate(Table[i], Today)) { continue; }
		bool bFits = true;
		for (int32 k = i; k < UE_ARRAY_COUNT(Table) && bFits && (k == i || Table[k].Turn > 0); ++k)
		{
			const int32 V = Table[k].Who - TEXT('0');
			const float* Before = Last.Find(FString::Printf(TEXT("%s_%d"), Table[k].Name, V));
			bFits = Nearest(V, 4500.f) && !(Before && Clock - *Before < Stale);
		}
		// Something topical is twice as likely, while it lasts.
		if (bFits) { Open.Add(i); if (Table[i].Until) { Open.Add(i); } }
	}
	if (Open.IsEmpty()) { return false; }
	const int32 First = Open[FMath::RandHelper(Open.Num())];
	Rest.Reset();
	for (int32 k = First; k < UE_ARRAY_COUNT(Table) && (k == First || Table[k].Turn > 0); ++k)
	{
		const int32 V = Table[k].Who - TEXT('0');
		Rest.Add({ k, V, 0, Clock + 60.f, Nearest(V, 4500.f)->Called() });
	}
	const FWant Now = Rest[0];
	Rest.RemoveAt(0);
	Play(Now);
	return true;
}

void ARFEVoices::Pain(const UObject* Context, const FVector& At, int32 Voice, bool bDying)
{
	const ARFEGameMode* G = Context->GetWorld()->GetAuthGameMode<ARFEGameMode>();
	ARFEVoices* Me = G ? G->GetVoices() : nullptr;
	if (!Me) { return; }
	const bool bPlayer = Voice == 0;
	if (bPlayer) { Voice = FMath::Clamp(URFEProfile::Get().MyVoice, 1, 6); }
	// Now and then, not at every scratch.
	if (!bDying && (Me->Clock - Me->LastPain < (bPlayer ? 1.3f : 0.7f) || FMath::FRand() > (bPlayer ? 0.7f : 0.45f))) { return; }
	TArray<int32, TInlineAllocator<8>> Open;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Table); ++i) { if (Is(Table[i].When, bDying ? TEXT("Dying") : TEXT("Pain")) && i != Me->LastOw) { Open.Add(i); } }
	if (Open.IsEmpty()) { return; }
	const int32 Pick = Open[FMath::RandHelper(Open.Num())];
	Me->LastOw = Pick;
	Me->LastPain = Me->Clock;
	const FString Name = FString::Printf(TEXT("V_%s_%d"), Table[Pick].Name, Voice);
	Me->Said.Add({ Me->Clock, Name, -1, false });
	const TObjectPtr<USoundBase>* S = Me->Clips.Find(Name);
	const float Volume = URFEProfile::Get().VoiceVolume;
	if (!S || Volume <= 0.f) { return; }
	const float Pitch = FMath::FRandRange(0.92f, 1.08f);
	if (bPlayer) { UGameplayStatics::PlaySound2D(Me, *S, Volume * 0.9f, Pitch); }
	else { ARFEFx::PlaySound(Me, *S, At, Volume, Pitch); }
}

/** Things worth a remark that no single event reports. */
void ARFEVoices::Watch(float DeltaSeconds)
{
	const ARFEGameMode* G = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	const ARFESiege& Siege = *G->GetSiege();
	const ARFESoldier* Me = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Me) { return; }
	StreakAge += DeltaSeconds;
	if (Siege.MyKills != SeenKills) { Streak = StreakAge < 2.5f ? Streak + FMath::Max(0, Siege.MyKills - SeenKills) : 1; StreakAge = 0.f; SeenKills = Siege.MyKills; if (Streak >= 5) { Streak = 0; Call(TEXT("NiceShot")); } }
	Look -= DeltaSeconds;
	if (Look > 0.f) { return; }
	Look = 0.5f;
	int32 Close = 0;
	for (const ARFEFoe* F : Siege.GetFoes())
	{
		if (!F->IsActive()) { continue; }
		const float Gap = FVector::Dist2D(F->GetActorLocation(), Me->GetActorLocation());
		Close += Gap < 3500.f;
		if (Gap > 6500.f) { continue; }
		if (F->Flies()) { Call(TEXT("SeeFlyer")); }
		else if (F->GetKind() == ERFEFoe::Glut) { Call(TEXT("SeeBoss")); }
		else if (F->GetKind() == ERFEFoe::Sliver && !F->IsUnseen(Me->GetPawnViewLocation())) { Call(TEXT("SeeSliver")); }
		else if (F->GetKind() == ERFEFoe::Borer) { Call(TEXT("SeeBorer")); }
		else if (F->GetKind() == ERFEFoe::Anchor) { Call(TEXT("SeeAnchor")); }
	}
	if (Close >= 13) { Call(TEXT("Swarm")); }
	if (!Me->IsDown() && Me->GetHealth() < 30.f) { if (const ARFETrooper* T = Nearest(0, 1800.f)) { Call(TEXT("PlayerLow"), T); } }
	if (const ARFECannon* Gun = Siege.GetCannon(); Gun->IsTarget() && Gun->GetHealth() < 45.f && Gun->SinceHit() < 4.f) { Call(TEXT("CannonLow")); }
	// They talk all the time. Under fire it is short and loud, between waves it is slow, and there is much more of it.
	const bool bRest = Siege.GetBreak() > 0.f && Siege.CountUp() <= 2, bLull = (bRest || Close <= 1) && Me->GetHurt() <= 0.f && !Me->IsDown();
	Silent = IsTalking() ? 0.f : Silent + 0.5f;
	if (!URFEProfile::Get().bBanter || Clock < NextChat || Me->IsDown()) { return; }
	if (bLull)
	{
		if (Silent >= (bRest ? 1.f : 2.f) && Chat(TEXT("Banter"))) { NextChat = Clock + (bRest ? FMath::FRandRange(3.f, 6.f) : FMath::FRandRange(10.f, 18.f)); }
	}
	else if (Silent >= 1.5f)
	{
		bool bRunning = false;
		for (const ARFETrooper* T : Siege.GetSquad()) { bRunning |= T->IsAlive() && T->GetVelocity().Size2D() > 250.0 && FVector::Dist2D(T->GetActorLocation(), Me->GetActorLocation()) < 4000.f; }
		if ((bRunning && FMath::FRand() < 0.45f && Chat(TEXT("RunTalk"))) || Chat(TEXT("FightTalk"))) { NextChat = Clock + FMath::FRandRange(8.f, 15.f); }
	}
}

void ARFEVoices::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	const ARFEGameMode* G = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	if (G && G->GetSiege() && G->GetSiege()->IsOn()) { Watch(DeltaSeconds); }
	if (Ends > 0.f && Clock >= Ends) { Ends = 0.f; Rank = -1; }
	if (Speaker.IsValid() && IsTalking()) { Radio->SetWorldLocation(Speaker->Head()); }
	Queue.RemoveAll([this](const FWant& W) { return Clock > W.Dies; });
	if (IsTalking()) { return; }
	if (Queue.Num() > 0) { const FWant W = Queue[0]; Queue.RemoveAt(0); Rest.Reset(); Play(W); }
	else if (Rest.Num() > 0) { const FWant W = Rest[0]; Rest.RemoveAt(0); Play(W); }
}
