#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RFEFx.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USoundBase;
class UPointLightComponent;
class UDecalComponent;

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
	inline FLinearColor Acid() { return Hex(TEXT("C8F04A")); }
	inline FLinearColor Jade() { return Hex(TEXT("4FF0B0")); }
	inline FLinearColor Violet() { return Hex(TEXT("8A6CF0")); }
	inline FLinearColor Suit() { return Hex(TEXT("2A2628")); }
}

/** Marks that stay on walls and ground. */
enum class ERFEMark : uint8 { Shot, Blast, Acid, Ichor, Print, Trail };

enum class ERFEShape : uint8 { Cube, Sphere, Cylinder, Cone };

/** Generated meshes and materials, plus engine primitives for collision and small moving parts. */
namespace RFEParts
{
	UStaticMesh* Mesh(ERFEShape Shape);
	UStaticMesh* ArtMesh(const TCHAR* Name);
	/** A mesh from Tools/make_art.py, with its own materials. Solid uses the mesh's triangles. */
	UStaticMeshComponent* Asset(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, const FVector& Location,
		const FRotator& Rotation = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector, bool bSolid = false);
	UMaterialInterface* Skin(const TCHAR* Name);
	/** A flat tinted material that can glow. */
	UMaterialInstanceDynamic* Material(UObject* Outer, const FLinearColor& Color, float Glow = 0.f, float Roughness = 0.8f);
	/** A 100 cm primitive scaled to Size. Collision is off unless bSolid. */
	UStaticMeshComponent* Add(AActor* Owner, USceneComponent* Parent, ERFEShape Shape, const FVector& Location, const FVector& Size,
		const FRotator& Rotation, UMaterialInterface* Material, bool bSolid = false);
	/** Camera-facing sprites. Custom data is red, green, blue, opacity and a random picture index. */
	UInstancedStaticMeshComponent* Sprites(AActor* Owner, const TCHAR* Material, int32 Count);
}

/** Pooled smoke, fire, sparks, chips, spent cases, tracers, light flashes and one-shot sounds. */
UCLASS(NotPlaceable)
class ARFEFx : public AActor
{
	GENERATED_BODY()

public:
	ARFEFx();
	static ARFEFx* Get(const UObject* Context);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Soft and lit by its colour. Alpha is the opacity at its thickest. */
	void Smoke(const FVector& Location, const FVector& Velocity, float StartSize, float EndSize, float Life, const FLinearColor& Color, float Alpha);
	/** Adds light. White hot when young, orange as it cools. */
	void Fire(const FVector& Location, const FVector& Velocity, float StartSize, float EndSize, float Life, float Glow);
	void Spark(const FVector& Location, const FVector& Velocity, float Size, float Life, const FLinearColor& Color, float Glow, float Gravity = 700.f);
	void Chip(const FVector& Location, const FVector& Velocity, float Size, float Life, const FLinearColor& Color);
	/** Brass that bounces on the floor at this height and lies there. */
	void Case(const FVector& Location, const FVector& Velocity, float Floor);
	void Streak(const FVector& From, const FVector& To, float Width, float Life, const FLinearColor& Color, float Glow);
	void Impact(const FVector& Location, const FVector& Normal, const FLinearColor& Color, int32 Count = 5);
	void Flash(const FVector& Location, const FLinearColor& Color, float Intensity, float Life);

	/** Leaves a mark on whatever stands still within Depth of here. The oldest one makes room. */
	void Mark(const FVector& Location, const FVector& Normal, float Size, ERFEMark Kind, float Depth = 12.f);
	/** Salt kicked up by feet. Skipped far from the eye. */
	/** A footstep or a slime trail, laid along a heading. They have their own pool, so a fight does not wipe them away. */
	void Print(const FVector& At, float Yaw, float Size, ERFEMark Kind = ERFEMark::Print);
	void Dust(const FVector& Location, const FVector& Velocity, float Size);

	static USoundBase* Sound(const TCHAR* Name);
	static void Play(const UObject* Context, const TCHAR* Name, const FVector& Location, float Volume = 1.f, float Pitch = 1.f);
	static void PlaySound(const UObject* Context, USoundBase* What, const FVector& Location, float Volume = 1.f, float Pitch = 1.f);
	static void Play2D(const UObject* Context, const TCHAR* Name, float Volume = 1.f, float Pitch = 1.f);

private:
	struct FSprite
	{
		FVector At = FVector::ZeroVector, Velocity = FVector::ZeroVector;
		FLinearColor Color = FLinearColor::White;
		float Age = 0.f, Life = 0.f, StartSize = 0.f, EndSize = 0.f, Alpha = 1.f, Gravity = 0.f, Spin = 0.f, Turn = 0.f, Seed = 0.f;
		/** Smoke swells in, fire cools through orange, sparks stretch along their path. */
		enum class EKind : uint8 { Smoke, Fire, Spark } Kind = EKind::Smoke;
	};
	struct FSolid
	{
		FVector Velocity = FVector::ZeroVector, Scale = FVector::OneVector;
		FRotator Tumble = FRotator::ZeroRotator;
		float Age = 0.f, Life = 0.f, Floor = -100000.f;
		bool bStreak = false;
	};
	struct FCloud { TArray<FSprite> Live; int32 Shown = 0; };

	FSprite& NewSprite(FCloud& Cloud);
	void DrawCloud(FCloud& Cloud, UInstancedStaticMeshComponent* Out, const FVector& Eye, float DeltaSeconds);
	int32 TakeSolid(UStaticMesh* Mesh, const FLinearColor& Color, float Glow);

	FCloud Smokes, Glows;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> SmokeDraw;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> GlowDraw;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Pool;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> Lights;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> ChipMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> CaseMesh;
	UPROPERTY(Transient) TArray<TObjectPtr<UDecalComponent>> Marks;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> MarkMids;
	int32 NextMark = 0, NextPrint = 0;
	TArray<FSolid> Solids;
	TArray<float> LightAge, LightLife, LightPeak;
	int32 Next = 0, NextLight = 0;
};
