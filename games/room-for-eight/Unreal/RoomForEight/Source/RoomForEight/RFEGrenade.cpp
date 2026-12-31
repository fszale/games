#include "RFEGrenade.h"
#include "RoomForEight.h"
#include "RFEFx.h"
#include "RFETargets.h"
#include "RFETuning.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ARFEGrenade::ARFEGrenade()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ARFEGrenade* ARFEGrenade::Throw(AActor& Thrower, const FVector& From, const FVector& InVelocity, float InStrength, bool bPlayer)
{
	FActorSpawnParameters Params;
	Params.Owner = &Thrower;
	ARFEGrenade* G = Thrower.GetWorld()->SpawnActor<ARFEGrenade>(From, FRotator::ZeroRotator, Params);
	G->Velocity = InVelocity;
	G->Strength = InStrength;
	G->bByPlayer = bPlayer;
	G->Fuse = URFETuning::Get().GrenadeFuse;
	RFEParts::Add(G, G->RootComponent, ERFEShape::Sphere, FVector::ZeroVector, FVector(Size * 2.2f), FRotator::ZeroRotator, RFEParts::Material(G, RFEColor::Basalt(), 0.f, 0.5f));
	RFEParts::Add(G, G->RootComponent, ERFEShape::Cylinder, FVector::ZeroVector, FVector(Size * 2.4f, Size * 2.4f, 2.4f), FRotator::ZeroRotator, RFEParts::Material(G, RFEColor::Saffron(), 5.f));
	return G;
}

int32 ARFEGrenade::Burst(const UObject* Context, const FVector& At, float Radius, float Damage, bool bPlayer, int32 MaxTargets)
{
	UWorld* World = Context->GetWorld();
	TArray<TPair<float, ARFETarget*>> Near;
	for (TActorIterator<ARFETarget> It(World); It; ++It)
	{
		if (!It->IsUp() || It->GetDepth() > 120.f) { continue; }
		const float Gap = FMath::Min(FVector::Dist(It->Center(), At), FVector::Dist(It->GetActorLocation(), At));
		FHitResult Block;
		if (Gap < Radius && !World->LineTraceSingleByObjectType(Block, At + FVector(0, 0, 25), It->Center(), FCollisionObjectQueryParams(ECC_WorldStatic))) { Near.Add({ Gap, *It }); }
	}
	Near.Sort([](const TPair<float, ARFETarget*>& A, const TPair<float, ARFETarget*>& B) { return A.Key < B.Key; });
	const int32 Count = FMath::Min(Near.Num(), MaxTargets);
	for (int32 i = 0; i < Count; ++i)
	{
		Near[i].Value->bByPlayer = bPlayer;
		Near[i].Value->Blow = ((Near[i].Value->Center() - At) * FVector(1, 1, 0)).GetSafeNormal() * 2.f;
		Near[i].Value->ApplyHit(Damage * FMath::GetMappedRangeValueClamped(FVector2D(Radius * 0.3f, Radius), FVector2D(1.f, 0.33f), Near[i].Key), false);
	}
	return Count;
}

void ARFEGrenade::Explode()
{
	const URFETuning& T = URFETuning::Get();
	const FVector At = GetActorLocation();
	Burst(this, At, T.GrenadeRadius, T.GrenadeDamage * Strength, bByPlayer);
	ARFEFx::Play(this, TEXT("S_Grenade"), At, 1.f, FMath::FRandRange(0.93f, 1.07f));
	if (ARFEFx* Fx = ARFEFx::Get(this))
	{
		Fx->Flash(At + FVector(0, 0, 60), RFEColor::Amber(), 80000.f, 0.3f);
		Fx->Mark(At, FVector::UpVector, 190.f, ERFEMark::Blast, 90.f);
		for (int32 i = 0; i < 12; ++i)
		{
			const FVector D = (FVector::UpVector * 0.7f + FMath::VRand()).GetSafeNormal();
			Fx->Fire(At + D * 25.f, D * FMath::FRandRange(250.f, 720.f), 70.f, 230.f, FMath::FRandRange(0.28f, 0.5f), 3.f);
			Fx->Smoke(At + D * 40.f, D * 210.f + FVector(0, 0, 150), 60.f, 330.f, FMath::FRandRange(1.1f, 2.1f), FLinearColor(0.2f, 0.19f, 0.19f), 0.5f);
			Fx->Chip(At, D * 760.f + FVector(0, 0, 240), FMath::FRandRange(4.f, 12.f), 1.2f, RFEColor::Salt() * 0.6f);
			Fx->Spark(At, D * FMath::FRandRange(700.f, 1500.f), 1.6f, 0.5f, RFEColor::Amber(), 10.f, 600.f);
		}
	}
	Destroy();
}

void ARFEGrenade::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Fuse -= DeltaSeconds;
	if (Fuse <= 0.f) { Explode(); return; }
	Velocity.Z -= Gravity * DeltaSeconds;
	AddActorLocalRotation(FRotator(620.f * DeltaSeconds, 90.f * DeltaSeconds, 0));
	const FVector From = GetActorLocation(), To = From + Velocity * DeltaSeconds;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFEGrenade), false, GetOwner());
	FHitResult Hit;
	if (!GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_RFEWeapon, FCollisionShape::MakeSphere(Size), Params)) { SetActorLocation(To); }
	else
	{
		SetActorLocation(Hit.Location + Hit.Normal * 1.5f);
		if (Cast<ARFETarget>(Hit.GetActor())) { Explode(); return; }
		const float Speed = Velocity.Size();
		Velocity = FMath::GetReflectionVector(Velocity, Hit.Normal) * 0.42f;
		if (Speed > 220.f) { ARFEFx::Play(this, TEXT("S_Impact"), Hit.Location, 0.4f, 0.7f); }
		else if (Hit.Normal.Z > 0.7f) { Velocity = FVector::ZeroVector; }
	}
	Trail -= DeltaSeconds;
	if (Trail <= 0.f)
	{
		Trail = 0.03f;
		if (ARFEFx* Fx = ARFEFx::Get(this)) { Fx->Smoke(GetActorLocation(), FVector(0, 0, 25), 5.f, 34.f, 0.5f, FLinearColor(0.5f, 0.45f, 0.4f), 0.22f); }
	}
}
