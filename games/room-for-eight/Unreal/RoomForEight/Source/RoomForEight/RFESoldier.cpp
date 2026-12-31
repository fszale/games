#include "RFESoldier.h"
#include "RoomForEight.h"
#include "RFEWorks.h"
#include "RFEFx.h"
#include "RFEGame.h"
#include "RFELane.h"
#include "RFESiege.h"
#include "RFEVoices.h"
#include "RFEWeather.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "RFETuning.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"

namespace
{
	constexpr float StandHalf = 90.f;
	constexpr float CrouchHalf = 60.f;
	constexpr float Radius = 34.f;
}

ARFESoldier::ARFESoldier()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = true;

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(Radius, StandHalf);
	Capsule->SetCollisionResponseToChannel(ECC_RFEWeapon, ECR_Ignore);

	Eyes = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
	Eyes->SetupAttachment(Capsule);
	Eyes->bUsePawnControlRotation = true;
	Eyes->bEnableFirstPersonFieldOfView = true;
	Eyes->bEnableFirstPersonScale = true;
	Eyes->FirstPersonFieldOfView = 68.f;
	Eyes->FirstPersonScale = 0.55f;

	auto HitVolume = [Capsule](UPrimitiveComponent* Volume)
	{
		Volume->SetupAttachment(Capsule);
		Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Volume->SetCollisionObjectType(ECC_Pawn);
		Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
		Volume->SetCollisionResponseToChannel(ECC_RFEWeapon, ECR_Block);
		Volume->SetCanEverAffectNavigation(false);
	};
	HeadHit = CreateDefaultSubobject<USphereComponent>(TEXT("HeadHit"));
	BodyHit = CreateDefaultSubobject<UCapsuleComponent>(TEXT("BodyHit"));
	HitVolume(HeadHit);
	HitVolume(BodyHit);

	Kit = CreateDefaultSubobject<URFEKit>(TEXT("Kit"));

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->NavAgentProps.bCanCrouch = true;
	Move->bCanWalkOffLedgesWhenCrouching = true;
	Move->SetCrouchedHalfHeight(CrouchHalf);
	Move->MaxStepHeight = 38.f;
	Move->AirControl = 0.35f;
	Move->GravityScale = 1.35f;
	Move->GroundFriction = 9.f;
}

void ARFESoldier::BeginPlay()
{
	Super::BeginPlay();
	const URFETuning& T = URFETuning::Get();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxAcceleration = T.Acceleration;
	Move->BrakingDecelerationWalking = T.Braking;
	Move->MaxWalkSpeed = T.WalkSpeed;
	Move->MaxWalkSpeedCrouched = T.CrouchSpeed;
	EyeHeight = T.StandEye;
	HeadHit->SetSphereRadius(T.HeadRadius);
	PlaceEyes();
}

// Input

FKey ARFESoldier::DefaultKey(ERFEAction Action)
{
	switch (Action)
	{
	case ERFEAction::Forward: return EKeys::W;
	case ERFEAction::Left: return EKeys::A;
	case ERFEAction::Back: return EKeys::S;
	case ERFEAction::Right: return EKeys::D;
	case ERFEAction::Sprint: return EKeys::LeftShift;
	case ERFEAction::Crouch: return EKeys::LeftControl;
	case ERFEAction::Jump: return EKeys::SpaceBar;
	case ERFEAction::Vault: return EKeys::C;
	case ERFEAction::Peek: return EKeys::V;
	case ERFEAction::Fire: return EKeys::LeftMouseButton;
	case ERFEAction::Alternate: return EKeys::RightMouseButton;
	case ERFEAction::Reload: return EKeys::R;
	case ERFEAction::Interact: return EKeys::E;
	case ERFEAction::Order: return EKeys::T;
	case ERFEAction::OrderReed: return EKeys::One;
	case ERFEAction::OrderBell: return EKeys::Two;
	case ERFEAction::OrderFollow: return EKeys::Three;
	case ERFEAction::OrderHold: return EKeys::Four;
	case ERFEAction::Grenade: return EKeys::G;
	case ERFEAction::OrderOutpost: return EKeys::Five;
	case ERFEAction::Radio: return EKeys::Q;
	default: return EKeys::Invalid;
	}
}

const TCHAR* ARFESoldier::ActionName(ERFEAction Action)
{
	static const TCHAR* Names[] = { TEXT("Move forward"), TEXT("Move left"), TEXT("Move back"), TEXT("Move right"), TEXT("Sprint"), TEXT("Crouch or slide"),
		TEXT("Jump"), TEXT("Vault"), TEXT("Peek"), TEXT("Fire"), TEXT("Aim, vent or brace"), TEXT("Reload or cool"), TEXT("Interact"),
		TEXT("Pick a soldier"), TEXT("Send to Reed"), TEXT("Send to Bell"), TEXT("Follow me"), TEXT("Hold this spot"), TEXT("Throw a grenade"), TEXT("Send to the outpost"), TEXT("Radio") };
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(ERFEAction::Count));
	return Names[static_cast<int32>(Action)];
}

void ARFESoldier::ApplyBindings()
{
	if (!Mapping) { return; }
	Mapping->UnmapAll();
	for (int32 i = 0; i < Actions.Num(); ++i)
	{
		const FKey Key = URFEProfile::Get().KeyFor(static_cast<ERFEAction>(i));
		if (Key.IsValid()) { Mapping->MapKey(Actions[i], Key); }
	}
	Mapping->MapKey(LookAction, EKeys::Mouse2D);
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && PC->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->RequestRebuildControlMappings();
		}
	}
}

void ARFESoldier::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	Mapping = NewObject<UInputMappingContext>(this);
	Actions.Reset();
	UEnhancedInputComponent* Enhanced = CastChecked<UEnhancedInputComponent>(Input);
	for (int32 i = 0; i < static_cast<int32>(ERFEAction::Count); ++i)
	{
		const ERFEAction Which = static_cast<ERFEAction>(i);
		UInputAction* Action = NewObject<UInputAction>(this);
		Action->ValueType = EInputActionValueType::Boolean;
		Actions.Add(Action);
		Enhanced->BindActionValueLambda(Action, ETriggerEvent::Started, [this, Which](const FInputActionValue&) { OnPressed(Which); });
		Enhanced->BindActionValueLambda(Action, ETriggerEvent::Completed, [this, Which](const FInputActionValue&) { OnReleased(Which); });
	}
	LookAction = NewObject<UInputAction>(this);
	LookAction->ValueType = EInputActionValueType::Axis2D;
	Enhanced->BindAction(LookAction, ETriggerEvent::Triggered, this, &ARFESoldier::OnLook);
	ApplyBindings();
}

void ARFESoldier::PawnClientRestart()
{
	Super::PawnClientRestart();
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && PC->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->ClearAllMappings();
			Subsystem->AddMappingContext(Mapping, 0);
		}
	}
}

void ARFESoldier::OnPressed(ERFEAction Action)
{
	bHeld[static_cast<int32>(Action)] = true;
	// An exchange takes both hands. Letting go of Interact ends it and gives everything back.
	if (IsDown() || (IsExchanging() && Action != ERFEAction::Interact)) { return; }
	if (Mounted && (Action == ERFEAction::Jump || Action == ERFEAction::Vault || Action == ERFEAction::Crouch || Action == ERFEAction::Peek || Action == ERFEAction::Reload)) { return; }
	switch (Action)
	{
	case ERFEAction::Crouch:
		if (bSprinting && SlideRest <= 0.f && GetCharacterMovement()->IsMovingOnGround()) { StartSlide(); }
		break;
	case ERFEAction::Jump:
		TryJump();
		break;
	case ERFEAction::Vault:
		TryVault();
		break;
	case ERFEAction::Peek:
		bPeekToggled = !bPeekToggled;
		break;
	case ERFEAction::Reload:
		Kit->Reload();
		break;
	case ERFEAction::Grenade:
		Kit->Throw();
		break;
	case ERFEAction::Interact:
		if (Mounted) { Mount(nullptr); bInteractSpent = true; break; }
		InteractTime = 0.f;
		InteractHits = HitCount;
		bInteractSpent = false;
		break;
	case ERFEAction::Order:
	case ERFEAction::OrderReed:
	case ERFEAction::OrderBell:
	case ERFEAction::OrderFollow:
	case ERFEAction::OrderHold:
	case ERFEAction::OrderOutpost:
	case ERFEAction::Radio:
		if (const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>(); Game && Game->GetSiege() && Game->GetSiege()->IsOn())
		{
			if (Action == ERFEAction::Radio) { Game->GetSiege()->SetRadio(!Game->GetSiege()->IsRadioOn()); }
			else if (Action == ERFEAction::Order) { Game->GetSiege()->Select(); }
			else if (Action == ERFEAction::OrderOutpost) { Game->GetSiege()->Order(ERFEOrder::Outpost); }
			else { Game->GetSiege()->Order(static_cast<ERFEOrder>(static_cast<int32>(Action) - static_cast<int32>(ERFEAction::OrderReed))); }
		}
		break;
	default: break;
	}
}

void ARFESoldier::OnReleased(ERFEAction Action)
{
	bHeld[static_cast<int32>(Action)] = false;
	if (Action == ERFEAction::Interact) { bExchanging = false; }
}

void ARFESoldier::OnLook(const FInputActionValue& Value)
{
	const FVector2D Delta = Value.Get<FVector2D>();
	const URFEProfile& Profile = URFEProfile::Get();
	// The engine has already scaled mouse counts by 0.07, so 1.0 here means 0.07 degrees per count.
	const float Scale = (IsAiming() ? Profile.AimSensitivity * URFETuning::Get().AimFOVScale : Profile.LookSensitivity);
	AddControllerYawInput(Delta.X * Scale / 2.5f);
	AddControllerPitchInput(Delta.Y * Scale / -2.5f * (Profile.bInvertLook ? -1.f : 1.f));
	// Pulling down against the climb counts as recovery, so the sight never sinks below the aim point.
	if (Delta.Y < 0.f) { KickToRecover = FMath::Max(0.f, KickToRecover + Delta.Y * Scale); }
}

FVector2D ARFESoldier::MoveInput() const
{
	if (IsExchanging() || Mounted) { return FVector2D::ZeroVector; }
	return FVector2D(
		(Held(ERFEAction::Forward) ? 1.f : 0.f) - (Held(ERFEAction::Back) ? 1.f : 0.f),
		(Held(ERFEAction::Right) ? 1.f : 0.f) - (Held(ERFEAction::Left) ? 1.f : 0.f));
}

bool ARFESoldier::IsAiming() const { return Kit->GetKind() == ERFEKit::Rattler && Kit->WantsAim(); }

bool ARFESoldier::WantsPeek() const
{
	return !IsDown() && !bSprinting && !bSliding && !IsVaulting() && !IsAirborne() && !IsExchanging()
		&& (URFEProfile::Get().bPeekToggle ? bPeekToggled : Held(ERFEAction::Peek));
}

// Body

bool ARFESoldier::IsAirborne() const { return GetCharacterMovement()->IsFalling(); }

int32 ARFESoldier::GetShelter() const
{
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	return Game && Game->GetMap() ? Game->GetMap()->ShelterAt(Feet()) : 0;
}

bool ARFESoldier::IsExchanging() const
{
	return bExchanging && Held(ERFEAction::Interact) && !IsDown() && Focus && Focus->IsExchange() && IsSupplied();
}

FVector ARFESoldier::Feet() const { return GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }
FVector ARFESoldier::HeadPoint() const { return HeadHit->GetComponentLocation(); }
FVector ARFESoldier::ChestPoint() const { return BodyHit->GetComponentLocation() + FVector(0, 0, BodyHit->GetScaledCapsuleHalfHeight() * 0.35f); }
FVector ARFESoldier::GetPawnViewLocation() const { return Eyes->GetComponentLocation(); }

void ARFESoldier::PlaceEyes()
{
	const URFETuning& T = URFETuning::Get();
	const float Half = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	const float Rise = PeekAlpha * T.PeekRise;
	// The head goes up on an arc and comes forward to the gap, so it reads as a lean and not a lift.
	const float Lean = FMath::Sin(PeekAlpha * PI * 0.5f);
	const float Now = GetWorld()->GetTimeSeconds(), Quake = Shaking * Shaking * 5.f * URFEProfile::Get().CameraMotion;
	Eyes->SetRelativeLocation(FVector(T.PeekLean * Lean, Quake * FMath::Sin(Now * 61.f), EyeHeight + Rise - LandDip - Half + Quake * FMath::Sin(Now * 47.f + 1.f)));
	HeadHit->SetRelativeLocation(FVector(0, 0, EyeHeight + Rise - Half));
	// The torso stays behind the sill. Peeking lifts only the head.
	const float Top = FMath::Max(45.f, EyeHeight - T.HeadRadius - 2.f);
	const float R = FMath::Min(26.f, Top * 0.5f);
	BodyHit->SetCapsuleSize(R, Top * 0.5f);
	BodyHit->SetRelativeLocation(FVector(0, 0, Top * 0.5f - Half));
}

void ARFESoldier::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	PlaceEyes();
}

void ARFESoldier::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	PlaceEyes();
}

void ARFESoldier::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Hurt = FMath::Max(0.f, Hurt - DeltaSeconds * 1.6f);
	Shrug = FMath::Max(0.f, Shrug - DeltaSeconds * 2.5f);
	for (int32 i = Blots.Num() - 1; i >= 0; --i) { if ((Blots[i].Age += DeltaSeconds) > 3.5f) { Blots.RemoveAt(i); } }
	// A heartbeat that hurries as health runs out.
	HeartIn -= DeltaSeconds;
	if (!IsDown() && Health < LowHealth && HeartIn <= 0.f)
	{
		HeartIn = FMath::GetMappedRangeValueClamped(FVector2D(0, LowHealth), FVector2D(0.55f, 0.95f), Health);
		ARFEFx::Play2D(this, TEXT("S_Heart"), 0.9f);
	}
	if (IsDown())
	{
		DownTime += DeltaSeconds;
		EyeHeight = FMath::FInterpTo(EyeHeight, 28.f, DeltaSeconds, 7.f);
		PeekAlpha = PeekPhase = 0.f;
		PlaceEyes();
		if (ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>())
		{
			const bool bSiege = Game->GetSiege() && Game->GetSiege()->IsOn();
			if (DownTime >= (bSiege ? URFETuning::Get().SiegeDownedTime : URFETuning::Get().DownedTime)) { ResetAt(Game->SpawnPoint()); }
		}
		return;
	}
	// Being inside is enough. Shooting, peeking, crouching and even taking hits never stop it, they only cost health.
	ShelterTime = IsSupplied() ? ShelterTime + DeltaSeconds : 0.f;
	if (ShelterTime >= URFETuning::Get().HealDelay) { Health = FMath::Min(100.f, Health + HealRate(Health) * DeltaSeconds); }
	if (IsVaulting()) { TickVault(DeltaSeconds); }
	else { TickMove(DeltaSeconds); }
	TickEyes(DeltaSeconds);
	TickRecoil(DeltaSeconds);
	TickInteract(DeltaSeconds);
	TickVisor(DeltaSeconds);
	Kit->Advance(DeltaSeconds);
}

void ARFESoldier::TickMove(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const FVector2D Input = MoveInput();
	SlideRest = FMath::Max(0.f, SlideRest - DeltaSeconds);

	const bool bGround = Move->IsMovingOnGround();
	if (bGround && bWasFalling)
	{
		LandDip = 7.f;
		ARFEFx::Play2D(this, TEXT("S_Land"), 0.5f);
	}
	bWasFalling = !bGround;
	LandDip = FMath::FInterpTo(LandDip, 0.f, DeltaSeconds, 9.f);

	if (bSliding) { TickSlide(DeltaSeconds); }
	if (IsExchanging()) { bSprinting = false; UnCrouch(); return; }

	// Aiming, firing and timed work all end a sprint on the frame they start.
	bSprinting = Held(ERFEAction::Sprint) && Input.X > 0.f && !bSliding && !bIsCrouched && !Held(ERFEAction::Crouch)
		&& !IsAiming() && !Kit->IsBusy() && !(Focus && Held(ERFEAction::Interact) && !bInteractSpent);

	if (!bSliding)
	{
		if (Held(ERFEAction::Crouch)) { Crouch(); } else { UnCrouch(); }
		float Speed = bSprinting ? T.SprintSpeed : T.WalkSpeed;
		if (IsAiming()) { Speed = T.AimSpeed; }
		if (Kit->IsWelding()) { Speed = T.WeldSpeed; }
		if (PeekAlpha > 0.3f) { Speed = FMath::Min(Speed, T.AimSpeed); }
		Move->MaxWalkSpeed = Speed;
		Move->MaxWalkSpeedCrouched = FMath::Min(T.CrouchSpeed, Speed);
		if (!Input.IsZero())
		{
			const FRotator Yaw(0, GetControlRotation().Yaw, 0);
			const FVector2D N = Input.GetSafeNormal();
			AddMovementInput(Yaw.RotateVector(FVector(N.X, N.Y, 0)));
		}
	}

	if (bGround && !bSliding)
	{
		StepDistance += SpeedXY() * DeltaSeconds;
		if (StepDistance > (bSprinting ? 205.f : 150.f))
		{
			StepDistance = 0.f;
			const float Z = Feet().Z;
			ARFEFx::Play2D(this, Z > 60.f ? TEXT("S_StepDeck") : TEXT("S_StepSalt"), bIsCrouched ? 0.15f : bSprinting ? 0.5f : 0.32f, FMath::FRandRange(0.9f, 1.1f));
			if (ARFEFx* Fx = ARFEFx::Get(this); Fx && Z < 60.f && !IsSupplied())
			{
				StepSide = -StepSide;
				const float Yaw = GetVelocity().Rotation().Yaw;
				const FVector At = Feet() + FRotator(0, Yaw, 0).RotateVector(FVector(0, 13.f * StepSide, 0));
				Fx->Print(At, Yaw, 19.f);
				if (bSprinting) { for (int32 i = 0; i < 4; ++i) { Fx->Spark(At + FVector(0, 0, 4), GetVelocity() * 0.25f + FMath::VRand() * 110.f + FVector(0, 0, 130), 1.6f, 0.4f, FLinearColor(0.16f, 0.15f, 0.12f), 0.8f, 900.f); } }
			}
		}
	}
}

void ARFESoldier::StartSlide()
{
	const URFETuning& T = URFETuning::Get();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	bSliding = true;
	bSprinting = false;
	SlideTime = 0.f;
	Move->GroundFriction = 0.f;
	Move->BrakingDecelerationWalking = T.SlideDeceleration;
	Move->MaxWalkSpeedCrouched = T.SlideSpeed;
	Move->Velocity = GetVelocity().GetSafeNormal2D() * FMath::Max(SpeedXY(), T.SlideSpeed);
	Crouch();
	ARFEFx::Play2D(this, TEXT("S_Slide"), 0.7f);
}

void ARFESoldier::TickSlide(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	SlideTime += DeltaSeconds;
	if (ARFEFx* Fx = ARFEFx::Get(this); Fx && SlideTime < 0.6f && FMath::FRand() < DeltaSeconds * 40.f)
	{
		if (Feet().Z < 40.f)
		{
			Fx->Smoke(Feet() + FVector(0, 0, 8), GetVelocity() * 0.35f + FMath::VRand() * 60.f + FVector(0, 0, 70), 20.f, 110.f, 0.8f, RFEColor::Salt(), 0.4f);
			Fx->Chip(Feet() + FVector(0, 0, 5), GetVelocity() * 0.5f + FMath::VRand() * 150.f + FVector(0, 0, 190), FMath::FRandRange(1.5f, 4.f), 0.7f, RFEColor::Salt());
		}
	}
	if (SlideTime > T.SlideMaxTime || SpeedXY() < T.SlideEndSpeed || (SlideTime > 0.25f && !Held(ERFEAction::Crouch)) || !GetCharacterMovement()->IsMovingOnGround())
	{
		StopSlide();
	}
}

void ARFESoldier::StopSlide()
{
	if (!bSliding) { return; }
	bSliding = false;
	SlideRest = URFETuning::Get().SlideCooldown;
	GetCharacterMovement()->GroundFriction = 9.f;
	GetCharacterMovement()->BrakingDecelerationWalking = URFETuning::Get().Braking;
}

bool ARFESoldier::TryJump()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (IsVaulting() || !Move->IsMovingOnGround()) { return false; }
	if (bIsCrouched)
	{
		// Only a slide jumps from a crouch, and only with room to stand.
		if (!bSliding) { return false; }
		Move->bWantsToCrouch = false;
		Move->UnCrouch(false);
		if (bIsCrouched) { return false; }
	}
	StopSlide();
	// Forward speed carries through. The press does nothing again until the boots are down.
	Move->Velocity.Z = FMath::Sqrt(2.f * FMath::Abs(Move->GetGravityZ()) * URFETuning::Get().JumpHeight);
	Move->SetMovementMode(MOVE_Falling);
	ARFEFx::Play2D(this, TEXT("S_Jump"), 0.45f);
	return true;
}

bool ARFESoldier::TryVault()
{
	const URFETuning& T = URFETuning::Get();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (IsVaulting() || !Move->IsMovingOnGround()) { return false; }
	UWorld* World = GetWorld();
	const FVector F = Feet();
	const FVector2D Input = MoveInput();
	const FRotator Yaw(0, GetControlRotation().Yaw, 0);
	const FVector Dir = Yaw.RotateVector(Input.IsZero() ? FVector::ForwardVector : FVector(Input.X, Input.Y, 0).GetSafeNormal());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RFEVault), false, this);

	// Find a front face at shin height, reaching further at speed.
	const float Reach = Radius + T.VaultReach + SpeedXY() * 0.08f;
	const FVector Shin = F + FVector(0, 0, T.VaultMinHeight - 4.f);
	FHitResult Face;
	if (!World->SweepSingleByChannel(Face, Shin, Shin + Dir * Reach, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(4.f), Params)
		|| Face.ImpactNormal.Z > 0.5f || FVector::DotProduct(Face.ImpactNormal, Dir) > -0.4f)
	{
		return false;
	}
	const FVector Front(Face.ImpactPoint.X, Face.ImpactPoint.Y, F.Z);
	FHitResult Top;
	const FVector Over = Front + Dir * 6.f;
	if (!World->LineTraceSingleByChannel(Top, Over + FVector(0, 0, T.VaultMaxHeight + 20.f), Over, ECC_Pawn, Params) || Top.bStartPenetrating)
	{
		return false;
	}
	const float Height = Top.ImpactPoint.Z - F.Z;
	if (Height < T.VaultMinHeight || Height > T.VaultMaxHeight) { return false; }

	// The body needs crouching headroom while it crosses the ledge.
	const FCollisionShape Tucked = FCollisionShape::MakeCapsule(Radius * 0.8f, CrouchHalf - 5.f);
	const FVector Apex(Front.X, Front.Y, Top.ImpactPoint.Z + CrouchHalf);
	if (World->OverlapBlockingTestByChannel(Apex, FQuat::Identity, ECC_Pawn, Tucked, Params)) { return false; }

	// Prefer the ground beyond. Fall back to standing on top of anything deep.
	bool bFound = false;
	const FCollisionShape Standing = FCollisionShape::MakeCapsule(Radius, StandHalf - 2.f);
	for (float D = Radius + 12.f; D <= 190.f && !bFound; D += 14.f)
	{
		const FVector At = Front + Dir * D;
		FHitResult Floor;
		float FloorZ = Top.ImpactPoint.Z - 400.f;
		if (World->LineTraceSingleByChannel(Floor, FVector(At.X, At.Y, Top.ImpactPoint.Z + 12.f), FVector(At.X, At.Y, FloorZ), ECC_Pawn, Params)) { FloorZ = Floor.ImpactPoint.Z; }
		const bool bOnTop = FloorZ > Top.ImpactPoint.Z - 20.f;
		if (bOnTop && D < 110.f) { continue; }
		// Long drops start falling just below the ledge instead of snapping to the ground.
		const float LandZ = FMath::Max(FloorZ, Top.ImpactPoint.Z - T.VaultMaxHeight);
		const FVector Stand(At.X, At.Y, LandZ + StandHalf + 2.f);
		if (!World->OverlapBlockingTestByChannel(Stand, FQuat::Identity, ECC_Pawn, Standing, Params))
		{
			VaultTo = Stand;
			bFound = true;
		}
	}
	if (!bFound) { return false; }

	StopSlide();
	UnCrouch();
	VaultFrom = GetActorLocation();
	VaultOver = FVector(Front.X, Front.Y, Top.ImpactPoint.Z + StandHalf * 0.86f);
	VaultSpeed = FMath::Clamp(SpeedXY(), 320.f, T.SprintSpeed);
	VaultLength = FMath::Clamp(FVector::Dist2D(VaultFrom, VaultTo) / VaultSpeed, T.VaultTime * 0.75f, T.VaultTime * 1.4f);
	VaultAlpha = 0.f;
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_None);
	ARFEFx::Play2D(this, TEXT("S_Vault"), 0.7f);
	return true;
}

void ARFESoldier::TickVault(float DeltaSeconds)
{
	VaultAlpha = FMath::Min(1.f, VaultAlpha + DeltaSeconds / VaultLength);
	const float A = VaultAlpha;
	// A quadratic that passes through the ledge point halfway over.
	const FVector Control = VaultOver * 2.f - (VaultFrom + VaultTo) * 0.5f;
	const FVector P = VaultFrom * FMath::Square(1.f - A) + Control * 2.f * A * (1.f - A) + VaultTo * FMath::Square(A);
	SetActorLocation(P);
	if (A >= 1.f)
	{
		VaultAlpha = -1.f;
		UCharacterMovementComponent* Move = GetCharacterMovement();
		Move->SetMovementMode(MOVE_Falling);
		Move->Velocity = (VaultTo - VaultFrom).GetSafeNormal2D() * VaultSpeed;
		LandDip = 5.f;
	}
}

void ARFESoldier::TickEyes(float DeltaSeconds)
{
	const URFETuning& T = URFETuning::Get();
	const float Target = bSliding ? T.SlideEye : bIsCrouched ? T.CrouchEye : IsVaulting() ? T.StandEye - 28.f : T.StandEye;
	EyeHeight = FMath::FInterpTo(EyeHeight, Target, DeltaSeconds, T.EyeInterpSpeed);

	float Wanted = WantsPeek() ? 1.f : 0.f;
	if (Wanted > 0.f)
	{
		// Never push the eyes through a low ceiling.
		FHitResult Roof;
		const FVector From = Feet() + FVector(0, 0, EyeHeight - 5.f);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(RFEPeek), false, this);
		if (GetWorld()->SweepSingleByChannel(Roof, From, From + FVector(0, 0, T.PeekRise + 5.f), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(T.HeadRadius), Params))
		{
			Wanted = FMath::Clamp((Roof.Distance - 5.f) / T.PeekRise, 0.f, 1.f);
		}
	}
	const float Before = PeekPhase;
	PeekPhase = FMath::FInterpConstantTo(PeekPhase, Wanted, DeltaSeconds, 1.f / FMath::Max(0.05f, Wanted > PeekPhase ? T.PeekTime : T.DuckTime));
	if (Before <= 0.f && PeekPhase > 0.f) { ARFEFx::Play2D(this, TEXT("S_PeekUp"), 0.6f, FMath::FRandRange(0.95f, 1.05f)); }
	else if (Before >= 0.95f && PeekPhase < 0.95f && Wanted <= 0.f) { ARFEFx::Play2D(this, TEXT("S_PeekDown"), 0.6f, FMath::FRandRange(0.95f, 1.05f)); }
	PeekAlpha = PeekPhase * PeekPhase * (3.f - 2.f * PeekPhase);
	Shaking = FMath::FInterpTo(FMath::Min(Shaking, 1.6f), 0.f, DeltaSeconds, 4.5f);
	PlaceEyes();

	const URFEProfile& Profile = URFEProfile::Get();
	const float Strafe = FVector::DotProduct(GetVelocity(), GetActorRightVector()) / T.SprintSpeed;
	const float WantedRoll = (Strafe * 0.9f + (bSliding ? -3.f : 0.f) + (IsVaulting() ? 3.5f : 0.f) + T.PeekRoll * FMath::Sin(PeekPhase * PI) + T.PeekRoll * 0.35f * PeekAlpha) * Profile.CameraMotion;
	Roll = FMath::FInterpTo(Roll, WantedRoll, DeltaSeconds, 9.f);
	if (Controller)
	{
		FRotator R = Controller->GetControlRotation();
		R.Roll = Roll;
		Controller->SetControlRotation(R);
	}
	FovKick = FMath::FInterpTo(FovKick, (bSprinting ? 5.f : bSliding ? 8.f : 0.f) * Profile.CameraMotion, DeltaSeconds, 8.f);
	// Scaling the tangent keeps the aim zoom the same at every field of view.
	const float HalfTan = FMath::Tan(FMath::DegreesToRadians(Profile.FieldOfView * 0.5f));
	const float Zoom = FMath::Lerp(1.f, T.AimFOVScale, Kit->GetAimAlpha());
	Eyes->SetFieldOfView(FMath::RadiansToDegrees(FMath::Atan(HalfTan * Zoom)) * 2.f + FovKick);
}

void ARFESoldier::AddRecoil(float Pitch, float Yaw)
{
	KickPending += FVector2D(Pitch, Yaw);
	SinceKick = 0.f;
}

void ARFESoldier::TickRecoil(float DeltaSeconds)
{
	if (!Controller) { return; }
	SinceKick += DeltaSeconds;
	FRotator R = Controller->GetControlRotation();
	const float Share = 1.f - FMath::Exp(-32.f * DeltaSeconds);
	const FVector2D Now = KickPending * Share;
	KickPending -= Now;
	R.Pitch += Now.X;
	R.Yaw += Now.Y;
	KickToRecover += Now.X;
	if (SinceKick > 0.13f && KickToRecover > 0.f)
	{
		const float Back = KickToRecover * (1.f - FMath::Exp(-URFETuning::Get().RecoilRecovery * DeltaSeconds));
		KickToRecover -= Back;
		R.Pitch -= Back;
	}
	R.Pitch = FMath::ClampAngle(R.Pitch, -88.f, 88.f);
	Controller->SetControlRotation(R);
}

void ARFESoldier::Mount(ARFEMountedGun* What)
{
	if (What == Mounted) { return; }
	if (Mounted) { Mounted->LetGo(); }
	Mounted = What;
	Focus = nullptr;
	ARFEFx::Play2D(this, TEXT("S_Pick"), 0.7f, What ? 0.8f : 1.2f);
	if (!What) { return; }
	StopSlide();
	UnCrouch();
	bPeekToggled = false;
	Kit->Interrupt();
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocation(What->Stand() + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f), false, nullptr, ETeleportType::TeleportPhysics);
}

void ARFESoldier::TickInteract(float DeltaSeconds)
{
	if (Mounted)
	{
		if (!Mounted->IsThere() || IsDown()) { Mount(nullptr); return; }
		// The gun turns as far as its post allows and the view goes with it.
		if (Controller)
		{
			FRotator R = Controller->GetControlRotation().GetNormalized();
			R.Yaw = FMath::Clamp(R.Yaw, -85.f, 85.f);
			R.Pitch = FMath::Clamp(R.Pitch, -20.f, 55.f);
			Controller->SetControlRotation(R);
			// They stand on the step behind it and walk round as it turns.
			GetCharacterMovement()->Velocity = FVector::ZeroVector;
			SetActorLocation(Mounted->Stand() + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f));
		}
		return;
	}
	ARFEInteractable* Best = nullptr;
	float BestDistance = 260.f;
	const FVector From = Eyes->GetComponentLocation();
	const FVector Dir = GetControlRotation().Vector();
	for (TActorIterator<ARFEInteractable> It(GetWorld()); It; ++It)
	{
		float Distance = 0.f;
		if (It->LookedAt(From, Dir, BestDistance, Distance) && It->CanUse(*this)) { Best = *It; BestDistance = Distance; }
	}
	if (Best != Focus)
	{
		Focus = Best;
		InteractTime = 0.f;
		bExchanging = false;
	}
	if (!Held(ERFEAction::Interact) || !Focus || bInteractSpent)
	{
		if (!Held(ERFEAction::Interact)) { InteractTime = 0.f; }
		bExchanging = false;
		return;
	}
	if (Focus->HoldTime() > 0.f && Focus->Refusal(*this).Len() > 0)
	{
		bInteractSpent = true;
		ARFEFx::Play2D(this, TEXT("S_Deny"), 0.5f);
		return;
	}
	if (Focus->IsExchange())
	{
		// Boots on the floor of a working shelter. The structure around the soldier can still be hit.
		if (IsVaulting() || IsAirborne() || !IsSupplied()) { bExchanging = false; InteractTime = 0.f; return; }
		if (!bExchanging)
		{
			bExchanging = true;
			StopSlide();
			Kit->Interrupt();
			GetCharacterMovement()->StopMovementImmediately();
		}
	}
	else if (HitCount != InteractHits)
	{
		// Unprotected timed work drops on a hit and has to be started again.
		bInteractSpent = true;
		InteractTime = 0.f;
		ARFEFx::Play2D(this, TEXT("S_Deny"), 0.6f);
		return;
	}
	InteractTime += DeltaSeconds;
	if (InteractTime >= Focus->HoldTime())
	{
		bInteractSpent = true;
		bExchanging = false;
		InteractTime = 0.f;
		Focus->Use(*this);
	}
}

float ARFESoldier::GetInteractAlpha() const
{
	const float Need = Focus ? Focus->HoldTime() : 0.f;
	return Need > 0.f ? FMath::Clamp(InteractTime / Need, 0.f, 1.f) : 0.f;
}

float ARFESoldier::HealRate(float AtHealth)
{
	const URFETuning& T = URFETuning::Get();
	return FMath::GetMappedRangeValueClamped(FVector2D(T.HealLowHealth, T.HealHighHealth), FVector2D(T.HealSlowRate, T.HealFastRate), AtHealth);
}

float ARFESoldier::GetHealAlpha() const
{
	return IsDown() || Health >= 100.f || ShelterTime <= 0.f ? 0.f : FMath::Clamp(ShelterTime / FMath::Max(0.01f, URFETuning::Get().HealDelay), 0.f, 1.f);
}

void ARFESoldier::TakeSpike(float Damage, const FVector& From)
{
	if (IsDown()) { return; }
	if (IsExchanging())
	{
		if (Shrug <= 0.f) { ARFEFx::Play2D(this, TEXT("S_Shrug"), 0.6f); }
		Shrug = 1.f;
		return;
	}
	Health = FMath::Max(0.f, Health - Damage);
	Hurt = 1.f;
	HurtFrom = From;
	++HitCount;
	ARFEFx::Play2D(this, TEXT("S_Hurt"), 0.9f);
	ARFEVoices::Pain(this, GetActorLocation(), 0, Health <= 0.f);
	const float Side = FVector::DotProduct((From - GetActorLocation()).GetSafeNormal2D(), GetActorRightVector());
	AddRecoil(0.9f * URFEProfile::Get().CameraMotion, -Side * 1.4f * URFEProfile::Get().CameraMotion);
	if (Health <= 0.f)
	{
		DownTime = 0.f;
		Mount(nullptr);
		StopSlide();
		if (IsVaulting()) { VaultAlpha = -1.f; GetCharacterMovement()->SetMovementMode(MOVE_Falling); }
		bSprinting = false;
		bExchanging = false;
		Kit->Interrupt();
		GetCharacterMovement()->StopMovementImmediately();
		ARFEFx::Play2D(this, TEXT("S_Down"), 0.9f);
	}
}

void ARFESoldier::TickVisor(float DeltaSeconds)
{
	if (!Visor)
	{
		UMaterialInterface* Skin = RFEParts::Skin(TEXT("M_VisorWet"));
		if (!Skin || Skin->GetMaterial()->MaterialDomain != MD_PostProcess) { return; }
		Visor = UMaterialInstanceDynamic::Create(Skin, this);
		Eyes->PostProcessSettings.AddBlendable(Visor, 1.f);
	}
	const ARFEGameMode* Game = GetWorld()->GetAuthGameMode<ARFEGameMode>();
	const ARFEWeather* Sky = Game && Game->GetSiege() ? Game->GetSiege()->GetWeather() : nullptr;
	const float Rain = Sky ? Sky->GetRain() : 0.f;
	const bool bOut = !IsSupplied();
	// Looking up into it is worse. A roof lets it run off.
	const float Want = bOut ? Rain * (0.55f + 0.6f * FMath::Clamp(GetControlRotation().GetNormalized().Pitch / 45.f, 0.f, 1.f)) : 0.f;
	VisorWater = FMath::FInterpConstantTo(VisorWater, FMath::Min(1.f, Want), DeltaSeconds, bOut ? 0.3f : 0.13f);
	// Rain rinses mud and slime, and a sleeve does it indoors.
	VisorDirt = FMath::Max(0.f, FMath::Min(0.85f, VisorDirt + (bOut && SpeedXY() > 260.f ? 0.012f * DeltaSeconds : 0.f)) - DeltaSeconds * (bOut ? 0.007f + 0.02f * Rain : 0.10f));
	VisorSlime = FMath::Max(0.f, VisorSlime - DeltaSeconds * (bOut ? 0.07f + 0.08f * Rain : 0.16f));
	Mud = FMath::Clamp(Mud + (bOut ? DeltaSeconds * 0.0035f * (SpeedXY() > 60.f ? 1.6f : 0.4f) : 0.f), 0.f, 0.62f);
	Visor->SetScalarParameterValue(TEXT("Water"), VisorWater);
	Visor->SetScalarParameterValue(TEXT("Dirt"), VisorDirt);
	Visor->SetScalarParameterValue(TEXT("Slime"), VisorSlime);
	if (Eyes->PostProcessSettings.WeightedBlendables.Array.Num() > 0) { Eyes->PostProcessSettings.WeightedBlendables.Array[0].Weight = VisorWater + VisorDirt + VisorSlime > 0.01f ? 1.f : 0.f; }
}

void ARFESoldier::Splash(const FLinearColor& Color, float Amount)
{
	VisorSlime = FMath::Min(0.9f, VisorSlime + 0.4f * Amount);
	const int32 Count = FMath::RoundToInt32(Amount * 9.f);
	for (int32 i = 0; i < Count && Blots.Num() < 24; ++i)
	{
		// Mostly round the edges, where it does not hide the sight.
		const float A = FMath::FRand() * 2.f * PI, R = FMath::FRandRange(0.27f, 0.62f);
		Blots.Add({ FVector2D(0.5f + FMath::Cos(A) * R, 0.5f + FMath::Sin(A) * R * 0.85f), FMath::FRandRange(0.008f, 0.034f), -FMath::FRand() * 0.12f, FMath::FRand(), Color });
	}
}

void ARFESoldier::Eject(const FVector& Where)
{
	Mount(nullptr);
	StopSlide();
	if (IsVaulting()) { VaultAlpha = -1.f; }
	bExchanging = false;
	bInteractSpent = true;
	Kit->Interrupt();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	SetActorLocation(Where + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f), false, nullptr, ETeleportType::TeleportPhysics);
	Hurt = 1.f;
	HurtFrom = Where + FVector(400, 0, 0);
}

void ARFESoldier::ResetAt(const FTransform& Where)
{
	Mount(nullptr);
	StopSlide();
	VaultAlpha = -1.f;
	UnCrouch();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetActorLocation(Where.GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
	if (Controller) { Controller->SetControlRotation(Where.Rotator()); }
	Health = 100.f;
	Hurt = 0.f;
	ShelterTime = 0.f;
	DownTime = -1.f;
	EyeHeight = URFETuning::Get().StandEye;
	PeekAlpha = PeekPhase = 0.f;
	Blots.Reset();
	bPeekToggled = false;
	bExchanging = false;
	KickPending = FVector2D::ZeroVector;
	KickToRecover = 0.f;
	Kit->Issue();
	PlaceEyes();
}
