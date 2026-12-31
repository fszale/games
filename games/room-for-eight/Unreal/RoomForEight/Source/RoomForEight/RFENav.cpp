#include "RFENav.h"
#include "RoomForEight.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

namespace
{
	constexpr float DeckX = -180.f, DeckFoot = 1800.f, DeckFlat = 1200.f, DeckZ = 240.f;
	constexpr float TrenchY = 1700.f, TrenchX = -1770.f, TrenchTop = -420.f, RampRun = 600.f, TrenchZ = -240.f;

	float DeckHeightAt(float Y) { return DeckZ * FMath::Clamp((DeckFoot - FMath::Abs(Y)) / (DeckFoot - DeckFlat), 0.f, 1.f); }
	float TrenchHeightAt(float X) { return TrenchZ * FMath::Clamp((TrenchTop - X) / RampRun, 0.f, 1.f); }
}

int32 FRFENav::CellIndex(float X, float Y) const
{
	const int32 I = FMath::FloorToInt32((X - MinX) / Cell), J = FMath::FloorToInt32((Y - MinY) / Cell);
	return I >= 0 && I < NX && J >= 0 && J < NY ? I * NY + J : INDEX_NONE;
}

void FRFENav::Link(int32 A, int32 B, float Cost, bool bBothWays)
{
	if (A == INDEX_NONE || B == INDEX_NONE) { return; }
	In[B].Add({ A, Cost });
	if (bBothWays) { In[A].Add({ B, Cost }); }
}

void FRFENav::Build(UWorld& World, const FVector& Reed, const FVector& Bell)
{
	const double Began = FPlatformTime::Seconds();
	Points.Reset();
	Open.Reset();
	const int32 Cells = NX * NY;
	Points.SetNum(Cells);
	Open.SetNumZeroed(Cells);
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RFENavBuild), false);
	for (int32 I = 0; I < NX; ++I)
	{
		for (int32 J = 0; J < NY; ++J)
		{
			const float X = MinX + (I + 0.5f) * Cell, Y = MinY + (J + 0.5f) * Cell;
			const int32 N = I * NY + J;
			Points[N] = FVector(X, Y, 0);
			const bool bUnderDeck = X > -320.f && X < -40.f && FMath::Abs(Y) < DeckFoot + 20.f;
			if (bUnderDeck && FMath::Abs(Y) > DeckFlat - 60.f) { continue; }
			// The open ramps down into the trench are holes in the salt.
			if (X > TrenchTop - RampRun - 40.f && X < TrenchTop + 10.f && FMath::Abs(FMath::Abs(Y) - TrenchY) < 130.f) { continue; }
			FHitResult Hit;
			if (!World.LineTraceSingleByObjectType(Hit, FVector(X, Y, bUnderDeck ? 205.f : 3000.f), FVector(X, Y, -300.f), Static, Params)) { continue; }
			// Between two trench lids the trace falls through. Feet do not.
			const float Z = FMath::Max(0.f, static_cast<float>(Hit.ImpactPoint.Z));
			Points[N].Z = Z;
			// Only the ridge across the fan is high ground that anything walks on.
			if (X < 7600.f && Z > 130.f) { continue; }
			const FCollisionShape Room = FCollisionShape::MakeBox(FVector(46.f, 46.f, 26.f));
			Open[N] = World.OverlapAnyTestByObjectType(FVector(X, Y, Z + 162.f), FQuat::Identity, Static, Room, Params) ? 0 : 1;
		}
	}
	// The bunkers are solid to walkers, whatever their doors look like.
	for (const FVector& C : { Reed, Bell })
	{
		for (int32 N = 0; N < Cells; ++N) { if (FMath::Abs(Points[N].X - C.X) < 365.f && FMath::Abs(Points[N].Y - C.Y) < 420.f) { Open[N] = 0; } }
	}
	DeckStart = Points.Num();
	for (float Y = -DeckFoot; Y <= DeckFoot; Y += Cell) { Points.Add(FVector(DeckX, Y, DeckHeightAt(Y))); }
	TrenchStart = Points.Num();
	for (float X = TrenchTop + 10.f; X > TrenchX + 50.f; X -= Cell) { Points.Add(FVector(X, -TrenchY, TrenchHeightAt(X))); }
	for (float Y = -TrenchY; Y <= TrenchY; Y += Cell) { Points.Add(FVector(TrenchX, Y, TrenchZ)); }
	const int32 Leg = Points.Num();
	for (float X = TrenchTop + 10.f; X > TrenchX + 50.f; X -= Cell) { Points.Add(FVector(X, TrenchY, TrenchHeightAt(X))); }
	Algo::Reverse(MakeArrayView(Points.GetData() + Leg, Points.Num() - Leg));
	Open.SetNum(Points.Num());
	for (int32 N = Cells; N < Points.Num(); ++N) { Open[N] = 1; }

	In.Reset();
	In.SetNum(Points.Num());
	for (int32 I = 0; I < NX; ++I)
	{
		for (int32 J = 0; J < NY; ++J)
		{
			const int32 N = I * NY + J;
			if (!Open[N]) { continue; }
			static const FIntPoint Ways[] = { { 1, 0 }, { 0, 1 }, { 1, 1 }, { 1, -1 } };
			for (const FIntPoint& W : Ways)
			{
				const int32 A = I + W.X, B = J + W.Y;
				if (A < 0 || A >= NX || B < 0 || B >= NY) { continue; }
				const int32 M = A * NY + B;
				if (!Open[M]) { continue; }
				// No cutting across the corner of something solid.
				if (W.X && W.Y && (!Open[A * NY + J] || !Open[I * NY + B])) { continue; }
				const float Rise = FMath::Abs(Points[N].Z - Points[M].Z);
				if (Rise > (Points[N].X < 7600.f ? 122.f : 70.f)) { continue; }
				// Climbing over low cover works, but the open way is quicker.
				Link(N, M, (W.X && W.Y ? 1.414f : 1.f) + (Rise > 30.f && Points[N].X < 7600.f ? 1.5f : 0.f));
			}
		}
	}
	for (int32 N = DeckStart; N + 1 < TrenchStart; ++N) { Link(N, N + 1, 1.f); }
	for (int32 N = TrenchStart; N + 1 < Points.Num(); ++N) { Link(N, N + 1, 1.f); }
	for (int32 N = DeckStart; N < TrenchStart; ++N)
	{
		const float Y = Points[N].Y;
		for (const float X : { -350.f, -10.f })
		{
			const int32 Beside = CellIndex(X, Y);
			if (Beside == INDEX_NONE || !Open[Beside]) { continue; }
			// The foot of a ramp is a small step. Higher up it only works as a way down.
			if (Points[N].Z <= 45.f) { Link(N, Beside, 1.8f); }
			else { Link(N, Beside, 4.f, false); }
		}
	}
	for (const int32 End : { TrenchStart, Points.Num() - 1 })
	{
		const float Side = FMath::Sign(Points[End].Y);
		for (const float Y : { 1650.f, 1750.f }) { Link(End, CellIndex(-350.f, Side * Y), 1.f); }
	}
	UE_LOG(LogRFE, Display, TEXT("Ways: %d open cells of %d, %d on the high road, %d in the trench, %.0f ms"), OpenCount(), Cells, TrenchStart - DeckStart, Points.Num() - TrenchStart, (FPlatformTime::Seconds() - Began) * 1000.0);
}

int32 FRFENav::OpenCount() const
{
	int32 Count = 0;
	for (int32 N = 0; N < DeckStart; ++N) { Count += Open[N]; }
	return Count;
}

void FRFENav::Shut(const FVector& Min, const FVector& Max, bool bShut)
{
	if (Natural.IsEmpty()) { Natural = Open; }
	for (int32 I = 0; I < NX; ++I)
	{
		for (int32 J = 0; J < NY; ++J)
		{
			const int32 N = I * NY + J;
			const FVector& P = Points[N];
			if (P.X > Min.X && P.X < Max.X && P.Y > Min.Y && P.Y < Max.Y) { Open[N] = bShut ? 0 : Natural[N]; }
		}
	}
}

bool FRFENav::IsOpen(const FVector& At) const
{
	const int32 N = CellIndex(At.X, At.Y);
	return N != INDEX_NONE && Open[N] != 0;
}

int32 FRFENav::NearestOpen(const FVector& At, int32 Reach) const
{
	const int32 I = FMath::Clamp(FMath::FloorToInt32((At.X - MinX) / Cell), 0, NX - 1), J = FMath::Clamp(FMath::FloorToInt32((At.Y - MinY) / Cell), 0, NY - 1);
	if (Open[I * NY + J]) { return I * NY + J; }
	int32 Best = INDEX_NONE;
	float BestDistance = 1.e12f;
	for (int32 A = FMath::Max(0, I - Reach); A <= FMath::Min(NX - 1, I + Reach); ++A)
	{
		for (int32 B = FMath::Max(0, J - Reach); B <= FMath::Min(NY - 1, J + Reach); ++B)
		{
			const int32 N = A * NY + B;
			const float D = FVector::DistSquared2D(Points[N], At);
			if (Open[N] && D < BestDistance) { Best = N; BestDistance = D; }
		}
	}
	return Best;
}

int32 FRFENav::NodeAt(const FVector& Feet) const
{
	if (!IsBuilt()) { return INDEX_NONE; }
	int32 First = INDEX_NONE, Last = INDEX_NONE;
	if (Feet.Z < -35.f) { First = TrenchStart; Last = Points.Num(); }
	else if (FMath::Abs(Feet.X - DeckX) < 135.f && FMath::Abs(Feet.Y) < DeckFoot + 10.f && Feet.Z > FMath::Max(8.f, DeckHeightAt(Feet.Y) - 60.f)) { First = DeckStart; Last = TrenchStart; }
	if (First == INDEX_NONE) { return NearestOpen(Feet, 4); }
	int32 Best = First;
	for (int32 N = First; N < Last; ++N) { if (FVector::DistSquared2D(Points[N], Feet) < FVector::DistSquared2D(Points[Best], Feet)) { Best = N; } }
	return Best;
}

void FRFENav::Solve(const TArray<int32>& Goals, FRFEField& Out, float Limit) const
{
	struct FEntry { float Cost; int32 Node; bool operator<(const FEntry& B) const { return Cost < B.Cost; } };
	Out.Cost.Init(MAX_flt, Points.Num());
	Out.Next.Init(INDEX_NONE, Points.Num());
	TArray<FEntry> Heap;
	Heap.Reserve(2048);
	for (const int32 G : Goals) { if (Points.IsValidIndex(G)) { Out.Cost[G] = 0.f; Heap.HeapPush({ 0.f, G }); } }
	while (Heap.Num() > 0)
	{
		FEntry E;
		Heap.HeapPop(E, EAllowShrinking::No);
		if (E.Cost > Out.Cost[E.Node]) { continue; }
		if (E.Cost > Limit) { break; }
		for (const FLink& L : In[E.Node])
		{
			if (L.To < DeckStart && !Open[L.To]) { continue; }
			const float C = E.Cost + L.Cost;
			if (C < Out.Cost[L.To]) { Out.Cost[L.To] = C; Out.Next[L.To] = E.Node; Heap.HeapPush({ C, L.To }); }
		}
	}
}

bool FRFENav::Ahead(const FRFEField& Field, const FVector& Feet, FVector& OutPoint, int32 Steps) const
{
	int32 N = NodeAt(Feet);
	if (!Field.IsValid() || N == INDEX_NONE || Field.Cost[N] == MAX_flt) { return false; }
	const bool bSalt = N < DeckStart;
	if (Field.Next[N] == INDEX_NONE) { OutPoint = Points[N]; return false; }
	// Standing where nothing should be: get back on open ground first.
	if (bSalt && !IsOpen(Feet)) { OutPoint = Points[N]; return true; }
	const int32 Turn = Field.Next[N] - N;
	int32 At = Field.Next[N];
	// Looking further along a straight run gives smooth headings. A bend is taken at the bend.
	for (int32 i = 1; i < Steps && Field.Next[At] != INDEX_NONE && Field.Next[At] - At == Turn; ++i) { At = Field.Next[At]; }
	OutPoint = Points[At];
	return true;
}

float FRFENav::CostFrom(const FRFEField& Field, const FVector& Feet) const
{
	const int32 N = NodeAt(Feet);
	return Field.IsValid() && N != INDEX_NONE ? Field.Cost[N] : MAX_flt;
}
