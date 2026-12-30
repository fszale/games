#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFEFx.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class USoundBase;
class UPointLightComponent;

/** Ossa Vale palette from visuals.md, converted from sRGB. */
namespace RFEColor
{
	inline FLinearColor Hex(const TCHAR* H) { return FLinearColor(FColor::FromHex(H)); }
	inline FLinearColor Petrol() { return Hex(TEXT("245456")); }
	inline FLinearColor Bone() { return Hex(TEXT("DED5BE")); }
	inline FLinearColor Saffron() { return Hex(TEXT("F2AA26")); }
	inline FLinearColor Mint() { return Hex(TEXT("A5F2DC")); }
	inline FLinearColor Basalt() { return Hex(TEXT("202936")); }
	inline FLinearColor Coral() { return Hex(TEXT("FF806F")); }
	inline FLinearColor Amber() { return Hex(TEXT("FFB564")); }
	inline FLinearColor Copper() { return Hex(TEXT("B86A3C")); }
	inline FLinearColor Salt() { return Hex(TEXT("C9D3DC")); }
	inline FLinearColor Suit() { return Hex(TEXT("2A2628")); }
}

enum class ERFEShape : uint8 { Cube, Sphere, Cylinder, Cone };

/** Engine primitive meshes and tinted material instances for graybox parts. */
namespace RFEParts
{
	UStaticMesh* Mesh(ERFEShape Shape);
	/** Grain adds world-space mottling, for things that never move. */
	UMaterialInstanceDynamic* Material(UObject* Outer, const FLinearColor& Color, float Glow = 0.f, float Grain = 0.f, float Roughness = 0.8f);
	/** A 100 cm primitive scaled to Size. Collision is off unless bSolid. */
	UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, ERFEShape Shape, const FVector& Location, const FVector& Size,
		const FRotator& Rotation, UMaterialInstanceDynamic* Material, bool bSolid = false);
}

/** Pooled placeholder particles, tracers, flashes and one-shot sounds. */
UCLASS(NotPlaceable)
class ARFEFx : public AActor
{
	GENERATED_BODY()

public:
	ARFEFx();
	static ARFEFx* Get(const UObject* Context);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void Puff(const FVector& Location, const FVector& Velocity, float StartSize, float EndSize, float Life, const FLinearColor& Color, float Glow, float Gravity = 0.f);
	void Streak(const FVector& From, const FVector& To, float Width, float Life, const FLinearColor& Color, float Glow);
	void Impact(const FVector& Location, const FVector& Normal, const FLinearColor& Color, int32 Count = 5);
	void Flash(const FVector& Location, const FLinearColor& Color, float Intensity, float Life);

	static USoundBase* Sound(const TCHAR* Name);
	static void Play(const UObject* Context, const TCHAR* Name, const FVector& Location, float Volume = 1.f, float Pitch = 1.f);
	static void Play2D(const UObject* Context, const TCHAR* Name, float Volume = 1.f, float Pitch = 1.f);

private:
	struct FParticle
	{
		FVector Velocity = FVector::ZeroVector;
		float Age = 0.f, Life = 0.f, StartSize = 0.f, EndSize = 0.f, Gravity = 0.f;
		bool bStreak = false;
		FVector StreakScale = FVector::OneVector;
	};

	int32 Take(ERFEShape Shape, const FLinearColor& Color, float Glow);

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Pool;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<FParticle> Particles;
	TArray<float> LightAge, LightLife, LightPeak;
	int32 Next = 0, NextLight = 0;
};
