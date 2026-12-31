#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFEDrills.generated.h"

class ARFEGameMode;
class ARFESoldier;
class ARFETrooper;

/** Short lessons at the start: one thing to do at a time, each one ends when it has been done, and Enter skips any of them. */
UCLASS(NotPlaceable)
class ARFEDrills : public AActor
{
	GENERATED_BODY()

public:
	ARFEDrills();
	virtual void Tick(float DeltaSeconds) override;
	void Begin();
	void End();
	void Skip();
	bool IsOn() const { return Step >= 0; }
	bool IsDone() const { return Step >= Count; }
	int32 GetStep() const { return Step; }
	FString Title() const;
	FString Words() const;
	/** Progress of the current lesson, 0 to 1, or below 0 when there is nothing to count. */
	float Alpha() const;
	/** Seconds since the last lesson was finished, for the tick on screen. */
	float Praise() const { return Praised; }
	enum { Move, Peek, Shoot, Throw, Swap, Weld, Mend, Burn, Send, Radio, Count };

private:
	void Next();
	void Prepare();
	bool Passed() const;
	int32 Left() const;
	UPROPERTY(Transient) TObjectPtr<ARFETrooper> Man;
	int32 Step = -1, Pouch = 0, Wanted = 0;
	float Age = 0.f, Praised = 100.f, Worked = 0.f;
};
