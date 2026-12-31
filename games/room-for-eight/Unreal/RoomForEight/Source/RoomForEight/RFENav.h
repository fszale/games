#pragma once

#include "CoreMinimal.h"

class UWorld;

/** Cost to walk from every node to one goal. Followers step to whichever neighbour costs less. */
struct FRFEField
{
	TArray<float> Cost;
	/** The node each one steps to next, or INDEX_NONE at a goal and where there is no way. */
	TArray<int32> Next;
	bool IsValid() const { return Cost.Num() > 0; }
};

/**
 * Where things can walk: a one metre grid over the salt, a line of nodes over the high road and another through the trench.
 * Read once from the map's own collision. One field per goal serves any number of walkers.
 */
class FRFENav
{
public:
	static constexpr float Cell = 100.f;
	static constexpr float MinX = -3400.f, MinY = -5000.f;
	static constexpr int32 NX = 150, NY = 100;

	void Build(UWorld& World, const FVector& Reed, const FVector& Bell);
	bool IsBuilt() const { return Points.Num() > 0; }
	/** The node a walker at these feet belongs to, judged by height as well. INDEX_NONE far from anything. */
	int32 NodeAt(const FVector& Feet) const;
	/** Limit stops the search that many metres out. */
	void Solve(const TArray<int32>& Goals, FRFEField& Out, float Limit = MAX_flt) const;
	/** A point a few steps ahead. False when there is no way or the goal is here. */
	bool Ahead(const FRFEField& Field, const FVector& Feet, FVector& OutPoint, int32 Steps = 3) const;
	float CostFrom(const FRFEField& Field, const FVector& Feet) const;
	/** Open salt with room for a body. Says nothing about the high road or the trench. */
	bool IsOpen(const FVector& At) const;
	FVector PointOf(int32 Node) const { return Points[Node]; }
	bool IsDeck(int32 Node) const { return Node >= DeckStart && Node < TrenchStart; }
	bool IsTrench(int32 Node) const { return Node >= TrenchStart; }
	int32 OpenCount() const;
	/** Closes ground under something that was built, or gives it back. Fields made before this must be made again. */
	void Shut(const FVector& Min, const FVector& Max, bool bShut);

private:
	struct FLink { int32 To; float Cost; };
	int32 CellIndex(float X, float Y) const;
	int32 NearestOpen(const FVector& At, int32 Reach) const;
	void Link(int32 A, int32 B, float Cost, bool bBothWays = true);

	TArray<FVector> Points;
	TArray<uint8> Open, Natural;
	/** Links into each node, because a field spreads backwards from its goal. */
	TArray<TArray<FLink, TInlineAllocator<8>>> In;
	int32 DeckStart = 0, TrenchStart = 0;
};
