#include "RFESky.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFETuning.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr int32 WispCount = 46;
	// Where the low drift lives. A wisp that blows out of one side comes back in at the other, at zero opacity.
	const FBox DriftArea(FVector(900, -9500, 0), FVector(15000, 7500, 0));
}

ARFESky::ARFESky()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void ARFESky::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (Dome) { return; }
	Dome = RFEParts::Asset(this, RootComponent, TEXT("SM_SkyDome"), FVector::ZeroVector);
	// The nearer layer turns against the painted one, so craft and moons pass behind something that moves.
	Clouds = RFEParts::Asset(this, RootComponent, TEXT("SM_CloudDome"), FVector::ZeroVector);
	for (UStaticMeshComponent* Part : { Dome.Get(), Clouds.Get() })
	{
		Part->SetCastShadow(false);
		Part->bAffectDistanceFieldLighting = false;
		Part->bAffectDynamicIndirectLighting = false;
	}
}

void ARFESky::BeginPlay()
{
	Super::BeginPlay();
	Rest = FMath::FRandRange(12.f, 25.f);
	Drift = RFEParts::Sprites(this, TEXT("M_Smoke"), WispCount);
	Drift->SetTranslucentSortPriority(-1);
	const FVector Size = DriftArea.GetSize();
	for (int32 i = 0; i < WispCount; ++i)
	{
		FWisp W;
		W.At = DriftArea.Min + FVector(FMath::FRand() * Size.X, FMath::FRand() * Size.Y, 0);
		W.Size = FMath::FRandRange(900.f, 2400.f);
		W.At.Z = W.Size * 0.16f;
		W.Alpha = FMath::FRandRange(0.10f, 0.24f);
		W.Seed = FMath::RandRange(0, 3);
		W.Phase = FMath::FRand() * 2.f * PI;
		Wisps.Add(W);
	}
	Engine = NewObject<UAudioComponent>(this);
	Engine->bAutoActivate = false;
	Engine->bAllowSpatialization = true;
	Engine->SetupAttachment(RootComponent);
	Engine->RegisterComponent();
}

float ARFESky::GetPassAlpha() const { return IsPassing() ? FMath::Clamp(PassTime / PassLength, 0.f, 1.f) : 0.f; }
FVector ARFESky::CraftLocation() const { return PathAt(GetPassAlpha()); }

FVector ARFESky::PathAt(float A) const
{
	return From * FMath::Square(1.f - A) + Bend * 2.f * A * (1.f - A) + To * FMath::Square(A);
}

void ARFESky::BeginPass(int32 Kind)
{
	EndPass();
	const URFETuning& T = URFETuning::Get();
	// Both ends are far past the haze. The middle passes in front of the split peak or behind Bell's rocks.
	const float Side = FMath::RandBool() ? 1.f : -1.f;
	const float Near = Kind == 0 ? FMath::FRandRange(26000.f, 34000.f) : FMath::FRandRange(38000.f, 50000.f);
	const float High = Kind == 0 ? FMath::FRandRange(9000.f, 12000.f) : FMath::FRandRange(15000.f, 20000.f);
	From = FVector(FMath::FRandRange(90000.f, 130000.f), -Side * 190000.f, High * 1.3f);
	Bend = FVector(Near * 2.f - 90000.f, 0, High * 0.8f);
	To = FVector(FMath::FRandRange(70000.f, 110000.f), Side * 190000.f, High * 1.7f);
	PassLength = T.FlybyTime * FMath::FRandRange(0.9f, 1.2f) * (Kind == 0 ? 1.f : 1.25f);
	PassTime = 0.f;
	++Passes;
	const int32 Count = Kind == 0 ? 1 : 2;
	for (int32 i = 0; i < Count; ++i)
	{
		UStaticMeshComponent* Hull = RFEParts::Asset(this, RootComponent, Kind == 0 ? TEXT("SM_Tug") : TEXT("SM_Transport"), PathAt(0.f));
		Hull->SetCastShadow(false);
		Hull->bAffectDistanceFieldLighting = false;
		Craft.Add(Hull);
	}
	if (USoundBase* S = ARFEFx::Sound(TEXT("S_Flyby")))
	{
		Engine->SetSound(S);
		Engine->FadeIn(6.f, 0.16f, FMath::FRand());
	}
	UE_LOG(LogRFE, Display, TEXT("Flyby %d: %s for %.0f s"), Passes, Kind == 0 ? TEXT("tug") : TEXT("two transports"), PassLength);
}

void ARFESky::EndPass()
{
	for (UStaticMeshComponent* Hull : Craft) { if (Hull) { Hull->DestroyComponent(); } }
	Craft.Reset();
	PassTime = -1.f;
	if (Engine) { Engine->FadeOut(1.f, 0.f); }
	Rest = FMath::FRandRange(URFETuning::Get().FlybyRestMin, URFETuning::Get().FlybyRestMax);
}

void ARFESky::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Clouds) { Clouds->AddRelativeRotation(FRotator(0, DeltaSeconds * 0.07f, 0)); }

	if (IsPassing())
	{
		PassTime += DeltaSeconds;
		const float A = GetPassAlpha();
		if (PassTime >= PassLength || !bTraffic) { EndPass(); }
		else
		{
			const FVector At = PathAt(A), Ahead = PathAt(FMath::Min(1.f, A + 0.004f));
			const FRotator Turn = (Ahead - At).Rotation();
			for (int32 i = 0; i < Craft.Num(); ++i)
			{
				// The second transport hangs back and a little high.
				const FVector Slot = i == 0 ? FVector::ZeroVector : Turn.RotateVector(FVector(-7200, 3400, 900));
				Craft[i]->SetWorldLocationAndRotation(At + Slot, FRotator(Turn.Pitch * 0.5f, Turn.Yaw, 5.f * FMath::Sin(A * PI)));
			}
			// The sound sits in the right direction but arrives already thinned by distance.
			const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
			if (Pawn) { Engine->SetWorldLocation(Pawn->GetActorLocation() + (At - Pawn->GetActorLocation()).GetSafeNormal() * 900.f); }
			Engine->SetVolumeMultiplier(0.05f + 0.16f * FMath::Square(FMath::Sin(A * PI)));
			Engine->SetPitchMultiplier(FMath::Lerp(1.06f, 0.9f, A));
		}
	}
	else if (bTraffic)
	{
		Rest -= DeltaSeconds;
		if (Rest <= 0.f) { BeginPass(FMath::FRand() < 0.6f ? 0 : 1); }
	}

	if (!Drift) { return; }
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector Eye = Camera ? Camera->GetCameraLocation() : FVector::ZeroVector;
	const FVector Size = DriftArea.GetSize();
	const float Now = GetWorld()->GetTimeSeconds();
	Wisps.Sort([&Eye](const FWisp& L, const FWisp& R) { return FVector::DistSquared(L.At, Eye) > FVector::DistSquared(R.At, Eye); });
	TArray<FTransform> Where;
	Where.Reserve(Wisps.Num());
	for (int32 i = 0; i < Wisps.Num(); ++i)
	{
		FWisp& W = Wisps[i];
		W.At += FVector(-70.f, 125.f, 0) * DeltaSeconds;
		if (W.At.Y > DriftArea.Max.Y) { W.At.Y -= Size.Y; }
		if (W.At.X < DriftArea.Min.X) { W.At.X += Size.X; }
		// Fade at the borders of the area and close to the eye, where one sheet would fill the slit.
		const float EdgeY = FMath::Min(W.At.Y - DriftArea.Min.Y, DriftArea.Max.Y - W.At.Y), EdgeX = FMath::Min(W.At.X - DriftArea.Min.X, DriftArea.Max.X - W.At.X);
		const float Fade = FMath::Clamp(FMath::Min(EdgeX, EdgeY) / 1500.f, 0.f, 1.f) * FMath::Clamp((FVector::Dist2D(W.At, Eye) - 1100.f) / 1800.f, 0.f, 1.f);
		const FVector Flat = ((Eye - W.At) * FVector(1, 1, 0)).GetSafeNormal();
		Where.Add(FTransform(Flat.Rotation(), W.At, FVector(1.f, W.Size * 2.4f / 100.f, W.Size * 0.55f / 100.f)));
		const FLinearColor C = RFEColor::Salt();
		const float Data[] = { C.R, C.G, C.B, W.Alpha * Fade * (0.7f + 0.3f * FMath::Sin(Now * 0.35f + W.Phase)), W.Seed };
		Drift->SetCustomData(i, MakeArrayView(Data, 5), false);
	}
	Drift->BatchUpdateInstancesTransforms(0, Where, true, true, true);
}
