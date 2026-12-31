#include "RFEMusic.h"

#include "Components/AudioComponent.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFEKit.h"
#include "RFELane.h"
#include "RFESiege.h"
#include "RFEVoices.h"
#include "RFESite.h"
#include "RFESoldier.h"
#include "RFETargets.h"
#include "RoomForEight.h"
#include "Kismet/GameplayStatics.h"
#include "Quartz/AudioMixerClockHandle.h"
#include "Quartz/QuartzSubsystem.h"

static const TCHAR* const StemNames[] = { TEXT("Mus_Breath"), TEXT("Mus_Drums"), TEXT("Mus_Pulse"), TEXT("Mus_Voices"), TEXT("Mus_Answer"), TEXT("Mus_March"), TEXT("Mus_Glass") };

ARFEMusic::ARFEMusic()
{
	PrimaryActorTick.bCanEverTick = true;
	// The volume slider lives on the pause screen, so the score has to keep up there.
	PrimaryActorTick.bTickEvenWhenPaused = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARFEMusic::BeginPlay()
{
	Super::BeginPlay();
	for (const TCHAR* Name : StemNames)
	{
		UAudioComponent* Player = NewObject<UAudioComponent>(this);
		Player->bAutoActivate = false;
		Player->bAllowSpatialization = false;
		Player->bIsUISound = true;
		Player->bIsMusic = true;
		Player->SetupAttachment(RootComponent);
		Player->RegisterComponent();
		USoundBase* Loop = ARFEFx::Sound(Name);
		if (!Loop) { UE_LOG(LogRFE, Error, TEXT("Missing /Game/Audio/%s. Run Tools/make_music.py and Tools/make_content.py."), Name); }
		Player->SetSound(Loop);
		Player->SetVolumeMultiplier(0.f);
		const int32 Stem = Players.Add(Player);
		Player->OnAudioPlaybackPercentNative.AddWeakLambda(this, [this, Stem](const UAudioComponent*, const USoundWave*, const float Percent) { Progress[Stem] = Percent; });
	}
	// Seven plain Play calls can land in different audio buffers, 21 ms apart. A shared clock puts them on one sample.
	UQuartzSubsystem* Quartz = UQuartzSubsystem::Get(GetWorld());
	UQuartzClockHandle* Clock = Quartz && GetWorld()->GetAudioDeviceRaw() ? Quartz->CreateNewClock(this, TEXT("Score"), FQuartzClockSettings(), true) : nullptr;
	if (Clock)
	{
		Clock->SetBeatsPerMinute(this, FQuartzQuantizationBoundary(EQuartzCommandQuantization::None), FOnQuartzCommandEventBP(), Clock, 120.f);
		for (UAudioComponent* Player : Players)
		{
			FQuartzQuantizationBoundary NextBar(EQuartzCommandQuantization::Bar);
			Player->PlayQuantized(this, Clock, NextBar, FOnQuartzCommandEventBP());
		}
		Clock->StartClock(this, Clock);
		Metronome = Clock;
	}
	else { for (UAudioComponent* Player : Players) { Player->Play(); } }
	Began = FApp::GetCurrentTime();
}

int32 ARFEMusic::GetLoaded() const
{
	int32 Count = 0;
	for (const UAudioComponent* Player : Players) { Count += Player->Sound != nullptr ? 1 : 0; }
	return Count;
}

float ARFEMusic::GetOutput(int32 Stem) const { return Levels[Stem] * Duck * URFEProfile::Get().MusicVolume; }

ARFEMusic::EMood ARFEMusic::Read(float DeltaSeconds)
{
	const ARFESoldier* Me = Cast<ARFESoldier>(UGameplayStatics::GetPlayerPawn(this, 0));
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	const ARFESingingCut* Map = Game ? Game->GetMap() : nullptr;
	if (!Me || !Map) { return EMood::Quiet; }

	SinceFight += DeltaSeconds;
	SinceOther += DeltaSeconds;
	const FVector At = Me->GetActorLocation();
	const FVector Far = At.Y < 0.f ? Map->Bell() : Map->Reed();
	if (Me->Kit->ShotsFired != LastShots || Me->HitCount != LastHits || Me->Kit->IsFlaming()) { SinceFight = 0.f; }
	LastShots = Me->Kit->ShotsFired;
	LastHits = Me->HitCount;
	for (const ARFESkirl* S : Map->Skirls)
	{
		if (!S->IsRunner() || S->GetPhase() != ARFETarget::EPhase::Active) { continue; }
		if (FVector::Dist2D(S->GetActorLocation(), At) < 1200.f) { SinceFight = 0.f; }
		if (FVector::Dist2D(S->GetActorLocation(), Far) < 1200.f) { SinceOther = 0.f; }
	}
	bool bAimedAt = false;
	for (const ARFESpitter* S : Map->Spitters) { bAimedAt |= S->IsWindingUp(); }

	const ARFESiege* Siege = Game->GetSiege();
	const bool bSiege = Siege && Siege->IsOn();
	if (bSiege) { for (const ARFEFoe* F : Siege->GetFoes()) { bAimedAt |= F->IsActive() && F->GetPrey() == Me && F->IsWinding(); } }

	// Down at once, back slowly. Warnings and hits stay on top of the loudest chant.
	const float Want = GetWorld()->IsPaused() ? 0.6f : Me->IsDown() ? 0.25f : Me->GetHurt() > 0.f ? 0.4f : bAimedAt ? 0.55f : Game->GetVoices() && Game->GetVoices()->IsTalking() ? (Game->GetVoices()->GetRank() >= 2.f ? 0.55f : 0.72f) : 1.f;
	Duck = FMath::FInterpTo(Duck, Want, DeltaSeconds, Want < Duck ? 22.f : 1.8f);

	if (bSiege)
	{
		const ARFESite* Reed = Map->Site(-1);
		const ARFESite* Bell = Map->Site(1);
		if (!Reed->IsStanding() && !Bell->IsStanding()) { return EMood::Fallen; }
		const int32 Swarm = Siege->CountUp(0), Machines = Siege->CountUp(1);
		SinceFight = Swarm + Machines > 0 ? 0.f : SinceFight;
		if (SinceFight > 5.f) { return EMood::Quiet; }
		if (Machines > 0 && Swarm > 3) { return EMood::Both; }
		if (Machines > 0) { return EMood::Machines; }
		return Reed->SinceHit() < 6.f && Bell->SinceHit() < 6.f ? EMood::Split : EMood::Contact;
	}
	if (SinceFight > 7.f || Me->IsDown()) { return EMood::Quiet; }
	return SinceOther < 5.f ? EMood::Split : EMood::Contact;
}

void ARFEMusic::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const EMood Now = Read(GetWorld()->IsPaused() ? 0.f : DeltaSeconds);
	// Bars are counted where the player hears them.
	if (Progress[Breath] > 0.f && Progress[Breath] != LastProgress)
	{
		LastProgress = Progress[Breath];
		constexpr double Loop = 64.0;
		double Off = FMath::Frac(LastProgress) * Loop - FMath::Fmod(GetClock(), Loop);
		Off -= Loop * FMath::RoundToDouble(Off / Loop);
		if (FMath::Abs(Off) > 0.05) { Began -= Off; }
	}
	const int64 Current = FMath::FloorToInt64(GetClock() / BarSeconds);
	if (Current != Bar)
	{
		Bar = Current;
		if (Now != Mood) { UE_LOG(LogRFE, Verbose, TEXT("Score: mood %d at bar %lld"), static_cast<int32>(Now), Bar); }
		// Easing off waits for a two-bar phrase. Building up takes the next bar.
		if (Now >= Mood || Bar % 2 == 0) { Mood = Now; }
		BarsInFight = Mood == EMood::Quiet ? 0 : BarsInFight + 1;
		static constexpr float Mix[static_cast<int32>(EMood::Moods)][Stems] = {
			// Breath, drums, pulse, voices, answer, march, glass
			{ 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f },
			{ 0.9f, 0.f, 0.45f, 0.f, 0.f, 0.f, 0.25f },
			{ 0.6f, 1.f, 0.9f, 0.85f, 0.f, 0.f, 0.f },
			{ 0.55f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f },
			{ 0.5f, 1.f, 1.f, 1.f, 1.f, 0.f, 0.f },
			{ 0.4f, 0.9f, 0.7f, 0.8f, 0.8f, 0.75f, 0.5f } };
		for (int32 i = 0; i < Stems; ++i) { Targets[i] = Mix[static_cast<int32>(Mood)][i]; }
		// The first group joins once the fight has lasted, so a stray shot does not summon a choir.
		if (Mood == EMood::Contact && BarsInFight < 5) { Targets[Voices] = 0.f; }
	}
	for (int32 i = 0; i < Stems; ++i)
	{
		Levels[i] = FMath::FInterpConstantTo(Levels[i], Targets[i], DeltaSeconds, Targets[i] > Levels[i] ? 6.f : 0.7f);
		// Never exactly zero, so no loop is ever dropped and brought back out of step.
		Players[i]->SetVolumeMultiplier(FMath::Max(0.0001f, GetOutput(i)));
	}
}
