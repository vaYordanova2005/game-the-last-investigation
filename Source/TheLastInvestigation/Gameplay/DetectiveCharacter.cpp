#include "DetectiveCharacter.h"
#include "DetectiveLanternComponent.h"
#include "InteractionComponent.h"
#include "ExaminableInterface.h"
#include "Components/PrimitiveComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"
#include "RoomBuildLibrary.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "InputModifiers.h"
#include "Components/PostProcessComponent.h"
#include "ClueActor.h"
#include "EngineUtils.h"

namespace
{
	/** The detective's lantern's metal (Tools/make_lantern.py): texel sizes match its SLOTS. */
	const FRoomSurface DetectiveLanternTin{ TEXT("rusty_metal_02"), 45.f };
	const FRoomSurface DetectiveLanternRust{ TEXT("rust_coarse_01"), 30.f };
}

ADetectiveCharacter::ADetectiveCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->MaxWalkSpeed = 220.f; // slow, tense pace — not a shooter sprint
	GetCharacterMovement()->JumpZVelocity = 0.f;
	// Crouching (C or Ctrl, toggled): low enough to look under a bed or into a bottom drawer.
	GetCharacterMovement()->NavAgentProps.bCanCrouch = true;
	GetCharacterMovement()->SetCrouchedHalfHeight(CrouchedHalfHeight);
	GetCharacterMovement()->MaxWalkSpeedCrouched = 105.f;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, EyeHeight));
	FirstPersonCamera->bUsePawnControlRotation = true;

	// The rig the whole left arm hangs from, so the sway is applied in one place.
	LanternRig = CreateDefaultSubobject<USceneComponent>(TEXT("LanternRig"));
	LanternRig->SetupAttachment(FirstPersonCamera);
	LanternRig->SetMobility(EComponentMobility::Movable);

	// The lantern hangs from the left fist by the top of its bail, the way the reference photograph
	// has it: the hand a little left of and below the middle of the frame, the forearm running off
	// its lower-left corner, the lantern hanging under the fist. The lantern's origin is the top of
	// its bail and the hand's is the grip, so both sit at the same point.
	const FVector Grip(GripForward, GripRight, GripUp);
	const FRotator HandTurn(0.f, HandYaw, 0.f);

	LanternMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LanternMesh"));
	LanternMesh->SetupAttachment(LanternRig);
	LanternMesh->SetRelativeLocationAndRotation(Grip, HandTurn);
	LanternMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// The lantern must not cast a shadow. Its own flame is *inside* it, so a shadow-casting body
	// puts the light source behind solid geometry and the lamp lights nothing at all: a bright
	// object in a black room. Suppressing it is not a cheat; the housing is glass and wire, and the
	// shadow it would really throw is the barred pattern, not a sealed blob.
	LanternMesh->SetCastShadow(false);
	LanternMesh->SetMobility(EComponentMobility::Movable);
	LanternMesh->SetLightingChannels(false, false, true);

	HandMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandMesh"));
	HandMesh->SetupAttachment(LanternRig);
	HandMesh->SetRelativeLocationAndRotation(Grip, HandTurn);
	HandMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// No shadow either: the flame is a hand's height under the fist, and a shadow-casting hand
	// paints itself across the whole ceiling.
	HandMesh->SetCastShadow(false);
	HandMesh->SetMobility(EComponentMobility::Movable);
	HandMesh->SetLightingChannels(false, false, true);

	FlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlameMesh"));
	FlameMesh->SetupAttachment(LanternMesh);
	FlameMesh->SetRelativeLocation(FVector(0.f, 0.f, -LanternFlameRoot));
	FlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlameMesh->SetCastShadow(false);
	FlameMesh->SetMobility(EComponentMobility::Movable);

	LanternLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("LanternLight"));
	// Parented to the lantern, a centimetre up the candle's flame, so light and flame never drift apart.
	LanternLight->SetupAttachment(LanternMesh);
	LanternLight->SetRelativeLocation(FVector(0.f, 0.f, -LanternFlameRoot + 1.f));
	// Candelas are a real photometric unit: UE's own point-light default is 8. Values in the
	// thousands (the legacy "unitless" scale) blow every surface to pure white.
	LanternLight->SetIntensityUnits(ELightUnits::Candelas);
	LanternLight->SetLightColor(FLinearColor(1.f, 0.72f, 0.34f)); // warm gold: the lantern's colour cue, and the cold storm's opposite
	// Reaches across the room but falls off hard, so the near floor and the wall the detective is
	// facing are readable while the far corners stay dark and have to be walked into.
	LanternLight->SetAttenuationRadius(1100.f);
	// A candle flame is small, so its shadows are sharper than a big wick's.
	LanternLight->SetSourceRadius(2.5f);
	LanternLight->SetCastShadows(true);
	LanternLight->SetMobility(EComponentMobility::Movable);

	LanternNearLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("LanternNearLight"));
	LanternNearLight->SetupAttachment(LanternMesh);
	LanternNearLight->SetRelativeLocation(FVector(0.f, 0.f, -LanternFlameRoot + 1.f));
	LanternNearLight->SetLightingChannels(false, false, true);
	LanternNearLight->SetIntensityUnits(ELightUnits::Candelas);
	LanternNearLight->SetLightColor(FLinearColor(1.f, 0.66f, 0.30f));
	LanternNearLight->SetAttenuationRadius(LanternNearRadius);
	LanternNearLight->SetSourceRadius(1.5f);
	LanternNearLight->SetCastShadows(false);
	LanternNearLight->SetAffectTranslucentLighting(true);

	// A held thing is lit on its own, the same whatever the lantern is doing: it goes to lighting
	// channel 1 (the outside's moon channel, which is off indoors) and only these two lights reach it.
	// A key over the camera and a little left, a softer fill from the right, both shadowless.
	ExamineLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ExamineLight"));
	ExamineLight->SetupAttachment(FirstPersonCamera);
	ExamineLight->SetRelativeLocation(FVector(0.f, -14.f, 18.f));
	ExamineLight->SetLightingChannels(false, true, false);
	ExamineLight->SetIntensityUnits(ELightUnits::Candelas);
	ExamineLight->SetIntensity(0.f);
	ExamineLight->SetLightColor(FLinearColor(1.f, 0.86f, 0.68f));
	ExamineLight->SetAttenuationRadius(160.f);
	ExamineLight->SetSourceRadius(1.f);
	// A phone's glass mirrored the light itself as a white disc across its screen.
	ExamineLight->SetSpecularScale(0.15f);
	ExamineLight->SetCastShadows(false);
	ExamineLight->SetVolumetricScatteringIntensity(0.f);
	ExamineLight->SetVisibility(false);

	ExamineFill = CreateDefaultSubobject<UPointLightComponent>(TEXT("ExamineFill"));
	ExamineFill->SetupAttachment(FirstPersonCamera);
	ExamineFill->SetRelativeLocation(FVector(6.f, 26.f, -6.f));
	ExamineFill->SetLightingChannels(false, true, false);
	ExamineFill->SetIntensityUnits(ELightUnits::Candelas);
	ExamineFill->SetIntensity(0.f);
	ExamineFill->SetLightColor(FLinearColor(0.92f, 0.86f, 0.78f));
	ExamineFill->SetAttenuationRadius(160.f);
	ExamineFill->SetSourceRadius(1.f);
	ExamineFill->SetSpecularScale(0.15f);
	ExamineFill->SetCastShadows(false);
	ExamineFill->SetVolumetricScatteringIntensity(0.f);
	ExamineFill->SetVisibility(false);

	LanternNearLight->SetVolumetricScatteringIntensity(0.f);
	LanternNearLight->SetMobility(EComponentMobility::Movable);

	// The line round what can be picked up (M_PickupOutline): unbound, so it applies wherever he is.
	OutlinePost = CreateDefaultSubobject<UPostProcessComponent>(TEXT("OutlinePost"));
	OutlinePost->SetupAttachment(GetCapsuleComponent());
	OutlinePost->bUnbound = true;

	LanternController = CreateDefaultSubobject<UDetectiveLanternComponent>(TEXT("LanternController"));
	InteractionComponent = CreateDefaultSubobject<UInteractionComponent>(TEXT("InteractionComponent"));
}

void ADetectiveCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	BuildInputActions();
}

void ADetectiveCharacter::BuildInputActions()
{
	// Input Actions/Mapping Contexts are normally binary Data Assets authored in the Content
	// Browser. Built here at runtime instead so input stays fully code-first, matching the rest
	// of this project's no-editor-GUI workflow. Must happen outside the constructor: NewObject()
	// on a plain (non-component) UObject while still inside a UObject constructor is treated as
	// an invalid anonymous default-subobject creation and fatals — CreateDefaultSubobject is only
	// for actual components. PostInitializeComponents runs synchronously during spawn (unlike
	// BeginPlay, which can be deferred until the world's later BeginPlay dispatch), so the mapping
	// context and actions are guaranteed to exist before PossessedBy/SetupPlayerInputComponent run
	// — for a GameMode-spawned player, those fire immediately after spawn, before the world (and
	// this pawn's own deferred BeginPlay) has necessarily begun play.
	MoveAction = NewObject<UInputAction>(this, TEXT("IA_Move"));
	MoveAction->ValueType = EInputActionValueType::Axis2D;

	LookAction = NewObject<UInputAction>(this, TEXT("IA_Look"));
	LookAction->ValueType = EInputActionValueType::Axis2D;

	InteractAction = NewObject<UInputAction>(this, TEXT("IA_Interact"));
	InteractAction->ValueType = EInputActionValueType::Boolean;

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Default"));

	// Move: X = forward/back, Y = right/left.
	MappingContext->MapKey(MoveAction, EKeys::W);
	{
		FEnhancedActionKeyMapping& S = MappingContext->MapKey(MoveAction, EKeys::S);
		S.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	}
	{
		FEnhancedActionKeyMapping& D = MappingContext->MapKey(MoveAction, EKeys::D);
		D.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this)); // raw X -> Y (right)
	}
	{
		FEnhancedActionKeyMapping& A = MappingContext->MapKey(MoveAction, EKeys::A);
		A.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this)); // raw X -> Y (right)
		A.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	}

	// Look: X = yaw, Y = pitch.
	MappingContext->MapKey(LookAction, EKeys::MouseX);
	{
		FEnhancedActionKeyMapping& MouseY = MappingContext->MapKey(LookAction, EKeys::MouseY);
		MouseY.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this)); // raw X -> Y (pitch)
		MouseY.Modifiers.Add(NewObject<UInputModifierNegate>(this)); // mouse up -> look up
	}

	MappingContext->MapKey(InteractAction, EKeys::E);

	// Examine: the wheel brings the held thing closer. E alone lifts it and sets it down (or keeps it).
	ZoomAction = NewObject<UInputAction>(this, TEXT("IA_Zoom"));
	ZoomAction->ValueType = EInputActionValueType::Axis1D;
	MappingContext->MapKey(ZoomAction, EKeys::MouseWheelAxis);

	CrouchAction = NewObject<UInputAction>(this, TEXT("IA_Crouch"));
	CrouchAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(CrouchAction, EKeys::C);
	MappingContext->MapKey(CrouchAction, EKeys::LeftControl);
}

void ADetectiveCharacter::BeginPlay()
{
	Super::BeginPlay();

	BuildLanternArm();

	if (UMaterialInterface* Outline = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_PickupOutline.M_PickupOutline")))
	{
		OutlinePost->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(1.f, Outline));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("M_PickupOutline not found: run Tools/build_art.py -ArtStage=outline"));
	}

	// Holding something up to the eye: the room behind it goes out of focus and the edges darken.
	// Blended in by UpdateExamine; at weight 0 the camera adds nothing to the room's own settings.
	FPostProcessSettings& Look = FirstPersonCamera->PostProcessSettings;
	Look.bOverride_DepthOfFieldFstop = true;
	// The f-number also sets the exposure under the room's physical camera: f/1 brightened the whole
	// frame by four stops. It stays at the default f/4, and the blur comes from a wide sensor instead.
	Look.DepthOfFieldFstop = 4.f;
	Look.bOverride_DepthOfFieldSensorWidth = true;
	Look.DepthOfFieldSensorWidth = 110.f;
	Look.bOverride_DepthOfFieldFocalDistance = true;
	Look.DepthOfFieldFocalDistance = 30.f;
	Look.bOverride_VignetteIntensity = true;
	Look.VignetteIntensity = 0.9f;
	FirstPersonCamera->PostProcessBlendWeight = 0.f;
}

void ADetectiveCharacter::BuildLanternArm()
{
	// The hand, the lantern and its flame are generated models (Tools/make_detective_hand.py,
	// Tools/make_lantern.py), loaded here rather than with a constructor ObjectFinder: they come out
	// of the art pipeline, and a missing one must leave the game playable (the light still burns).
	// The box-and-cylinder arm they replace read as a toy at arm's length from the lens.
	FRoomBuilder Build(this, LanternRig);
	UMaterialInstanceDynamic* FlameMat = nullptr;

	// For the models' own UVs, which are already in repeats of each slot's texel size.
	auto Sheet = [&Build](const FRoomSurface& Set, const FLinearColor& Tint, float RoughnessScale)
	{
		UMaterialInstanceDynamic* Mat = Build.Surface(Set, Tint, RoughnessScale);
		if (Mat)
		{
			Mat->SetVectorParameterValue(TEXT("TilingXY"), FLinearColor(1.f, 1.f, 0.f, 1.f));
			Mat->SetVectorParameterValue(TEXT("UVOffset"), FLinearColor(0.f, 0.f, 0.f, 1.f));
		}
		return Mat;
	};
	auto Dress = [](UStaticMeshComponent* Part, const TCHAR* Slot, UMaterialInterface* Mat)
	{
		if (Part && Mat && Part->GetMaterialIndex(FName(Slot)) != INDEX_NONE)
		{
			Part->SetMaterialByName(FName(Slot), Mat);
		}
	};

	if (UStaticMesh* Lantern = FRoomShapes::Prop(RoomProps::Lantern))
	{
		LanternMesh->SetStaticMesh(Lantern);
		// Galvanised tin gone to rust (rusty_metal_02, linear mean 0.42/0.29/0.14) and the fully
		// rusted wire of the frame (rust_coarse_01, 0.13/0.04/0.012), both taken down to a dark
		// brown about 0.06 albedo: a lantern this close to the eye and paler than that is a toy.
		Dress(LanternMesh, TEXT("Tin"), Sheet(DetectiveLanternTin, FLinearColor(0.17f, 0.16f, 0.20f), 0.9f));
		Dress(LanternMesh, TEXT("Rust"), Sheet(DetectiveLanternRust, FLinearColor(0.42f, 0.6f, 0.9f), 1.f));
		// The globe: clear glass a candle has been smoking for years. At the window's values a
		// globe this near the eye is milk-white porcelain (the wine glasses, 10-08).
		Dress(LanternMesh, TEXT("Glass"), Build.Glass(FLinearColor(0.035f, 0.031f, 0.025f), 0.06f, 0.05f));
		Dress(LanternMesh, TEXT("Wax"), Build.Flat(FLinearColor(0.30f, 0.25f, 0.17f), 0.55f));
		Dress(LanternMesh, TEXT("Wick"), Build.Flat(FLinearColor(0.01f, 0.009f, 0.008f), 0.9f));
	}
	if (UStaticMesh* Flame = FRoomShapes::Prop(RoomProps::LanternFlame))
	{
		FlameMesh->SetStaticMesh(Flame);
		FlameMat = Build.Emissive(FLinearColor(1.f, 0.56f, 0.2f), 40.f);
		Dress(FlameMesh, TEXT("Flame"), FlameMat);
	}
	if (UStaticMesh* Hand = FRoomShapes::Prop(RoomProps::DetectiveHand))
	{
		HandMesh->SetStaticMesh(Hand);
		// His own skin and his dark suit, as on the man on the hook: the textures MakeHuman ships,
		// taken down a little into the room's dark.
		struct FHandTint { const TCHAR* Slot; FLinearColor Tint; };
		const FHandTint Tints[] = {
			{ TEXT("Skin"), FLinearColor(0.55f, 0.50f, 0.47f) },
			{ TEXT("Suit"), FLinearColor(0.45f, 0.45f, 0.47f) },
		};
		for (const FHandTint& T : Tints)
		{
			const int32 Index = HandMesh->GetMaterialIndex(FName(T.Slot));
			if (Index == INDEX_NONE)
			{
				continue;
			}
			if (UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(HandMesh->GetMaterial(Index), this))
			{
				Mat->SetVectorParameterValue(TEXT("Tint"), T.Tint);
				HandMesh->SetMaterial(Index, Mat);
			}
		}
	}

	LanternController->Initialize(LanternLight, FlameMesh, FlameMat, LanternNearLight, LanternNearCandelas);
}

void ADetectiveCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateLanternSway(DeltaTime);
	UpdateLanternSwing(DeltaTime);
	UpdateExamine(DeltaTime);
	UpdateCrouchCamera(DeltaTime);
	UpdatePickupOutlines(DeltaTime);
}

void ADetectiveCharacter::UpdateLanternSway(float DeltaTime)
{
	if (!LanternRig || DeltaTime <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float MaxSpeed = FMath::Max(GetCharacterMovement()->MaxWalkSpeed, 1.f);
	const float Pace = FMath::Clamp(GetVelocity().Size2D() / MaxSpeed, 0.f, 1.f);

	// A carried lamp traces a flattened figure of eight: once across per stride, twice up and
	// down. At a standstill the same curve keeps running at a fraction of the size, which is the
	// difference between a man holding a lantern and a tripod holding one.
	SwayPhase += DeltaTime * FMath::Lerp(1.5f, 6.2f, Pace);
	const float Amplitude = FMath::Lerp(0.5f, 2.4f, Pace);
	const FVector Stride(
		0.f,
		FMath::Sin(SwayPhase) * Amplitude * 1.5f,
		FMath::Sin(SwayPhase * 2.f) * Amplitude);

	// Turn lag. The arm is heavy: a fast look drags it behind the camera and it swings back after.
	const FRotator Control = GetControlRotation();

	// Primed on the first frame the lantern is actually swayed, not at construction and not in
	// PossessedBy. The previous angles started at zero while the waking pose is yaw 128, pitch -7,
	// so the first tick measured a turn of a hundred and twenty-eight degrees in one frame: the
	// lag target slammed into its clamp and took half a second to crawl back. That is the frame
	// the detective opens his eyes on — the lantern was being thrown aside in it. Priming in
	// PossessedBy does not help either, because the game mode sets the waking rotation *after*
	// possession, so the pose would still arrive as a jump.
	if (!bSwayPrimed)
	{
		PreviousControlYaw = Control.Yaw;
		PreviousControlPitch = Control.Pitch;
		bSwayPrimed = true;
	}

	const float YawRate = FMath::UnwindDegrees(Control.Yaw - PreviousControlYaw) / DeltaTime;
	const float PitchRate = FMath::UnwindDegrees(Control.Pitch - PreviousControlPitch) / DeltaTime;
	PreviousControlYaw = Control.Yaw;
	PreviousControlPitch = Control.Pitch;

	const FVector LagTarget(
		0.f,
		FMath::Clamp(-YawRate * 0.022f, -7.f, 7.f),
		FMath::Clamp(PitchRate * 0.02f, -6.f, 6.f));
	SwayLag = FMath::VInterpTo(SwayLag, LagTarget, DeltaTime, 7.f);

	LanternRig->SetRelativeLocation(Stride + SwayLag);
	LanternRig->SetRelativeRotation(FRotator(SwayLag.Z * 0.7f, SwayLag.Y * 0.9f, -SwayLag.Y * 0.6f));
}

void ADetectiveCharacter::UpdateLanternSwing(float DeltaTime)
{
	if (!LanternMesh || !LanternRig || DeltaTime <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	// A lantern on a bail is a pendulum hung from the fist: when the hand moves it is left behind
	// and swings back past plumb, a little less each time. Driven by how the grip point
	// accelerates in the world (a step, a turn, the sway), in world X and Y, so the lantern hangs
	// plumb whatever the camera does, and looking down at it does not tip it.
	const FTransform Rig = LanternRig->GetComponentTransform();
	const FVector Grip = Rig.TransformPosition(FVector(GripForward, GripRight, GripUp));
	if (!bSwingPrimed)
	{
		PreviousGrip = Grip;
		PreviousGripVelocity = FVector::ZeroVector;
		bSwingPrimed = true;
	}
	const FVector Velocity = (Grip - PreviousGrip) / DeltaTime;
	FVector Accel = (Velocity - PreviousGripVelocity) / DeltaTime;
	PreviousGrip = Grip;
	PreviousGripVelocity = Velocity;
	// A teleport (the waking pose, a -RoomShot camera) is not a shove.
	if (Accel.Size() > 6000.f)
	{
		Accel = FVector::ZeroVector;
		PreviousGripVelocity = FVector::ZeroVector;
	}

	const float Stiffness = 980.f / LanternSwingLength;
	const float Damping = 2.2f;
	const FVector2D Drive(Accel.X / LanternSwingLength, Accel.Y / LanternSwingLength);
	SwingRate += (-Stiffness * SwingTilt - Damping * SwingRate - Drive) * DeltaTime;
	SwingTilt += SwingRate * DeltaTime;
	const float MaxTilt = 0.5f;
	if (SwingTilt.Size() > MaxTilt)
	{
		SwingTilt = SwingTilt.GetSafeNormal() * MaxTilt;
		SwingRate *= 0.5f;
	}

	// SwingTilt is where the foot has swung to; the lantern's up runs from there to the fist. The
	// bail's wire stays along the hand's.
	const FVector Up = FVector(-SwingTilt.X, -SwingTilt.Y, 1.f).GetSafeNormal();
	const FVector Wire = Rig.TransformVectorNoScale(FRotator(0.f, HandYaw, 0.f).Vector());
	LanternMesh->SetWorldRotation(FRotationMatrix::MakeFromZX(Up, Wire).Rotator());
}

void ADetectiveCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (const APlayerController* PC = Cast<APlayerController>(NewController))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 0);
		}
	}
}

void ADetectiveCharacter::UnPossessed()
{
	// Mirror of PossessedBy: the context lives on the local player, which outlives this pawn.
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->RemoveMappingContext(MappingContext);
		}
	}

	Super::UnPossessed();
}

void ADetectiveCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ADetectiveCharacter::HandleMove);
		EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ADetectiveCharacter::HandleLook);
		EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleInteract);
		EIC->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &ADetectiveCharacter::HandleZoom);
		EIC->BindAction(CrouchAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleCrouch);
	}
}

void ADetectiveCharacter::HandleMove(const FInputActionValue& Value)
{
	if (IsExamining())
	{
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>();

	if (!FMath::IsNearlyZero(Axis.X))
	{
		AddMovementInput(GetActorForwardVector(), Axis.X);
	}
	if (!FMath::IsNearlyZero(Axis.Y))
	{
		AddMovementInput(GetActorRightVector(), Axis.Y);
	}
}

void ADetectiveCharacter::HandleLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (IsExamining())
	{
		// The mouse turns the held thing instead of the head: across about the camera's up, up and
		// down about its right. The turn is in the camera's frame, so "right" is always right.
		if (!bExamineReturning)
		{
			const float Rate = FMath::DegreesToRadians(1.6f);
			const FQuat Across(FVector::UpVector, Axis.X * Rate);
			const FQuat Tip(FVector::RightVector, Axis.Y * Rate);
			ExamineSpin = (Across * Tip * ExamineSpin).GetNormalized();
		}
		return;
	}
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void ADetectiveCharacter::HandleInteract(const FInputActionValue& Value)
{
	if (IsExamining())
	{
		if (!bExamineReturning)
		{
			const IExaminableInterface* Examinable = Cast<IExaminableInterface>(ExamineItem.Get());
			EndExamine(Examinable && Examinable->IsTakeable());
		}
		return;
	}
	InteractionComponent->InteractWithFocusedTarget();
}

void ADetectiveCharacter::HandleZoom(const FInputActionValue& Value)
{
	if (IsExamining() && !bExamineReturning)
	{
		ExamineZoom = FMath::Clamp(ExamineZoom - Value.Get<float>() * 0.1f, 0.55f, 1.3f);
	}
}

void ADetectiveCharacter::HandleCrouch(const FInputActionValue& Value)
{
	if (IsExamining())
	{
		return;
	}
	if (bIsCrouched)
	{
		UnCrouch();
	}
	else
	{
		Crouch();
	}
}

// The capsule changes height in one frame and the camera, fixed to it, would jump with it. The jump
// is put back on the camera here and eased out in Tick, so he sinks and rises instead of snapping.
void ADetectiveCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	FirstPersonCamera->AddRelativeLocation(FVector(0.f, 0.f, ScaledHalfHeightAdjust));
}

void ADetectiveCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	FirstPersonCamera->AddRelativeLocation(FVector(0.f, 0.f, -ScaledHalfHeightAdjust));
}

void ADetectiveCharacter::UpdateCrouchCamera(float DeltaTime)
{
	FVector At = FirstPersonCamera->GetRelativeLocation();
	if (!FMath::IsNearlyEqual(At.Z, EyeHeight, 0.01f))
	{
		At.Z = FMath::FInterpTo(At.Z, EyeHeight, DeltaTime, 7.f);
		FirstPersonCamera->SetRelativeLocation(At);
	}
}

// ---------------------------------------------------------------------------------------------
// Keys and examining.
// ---------------------------------------------------------------------------------------------

bool ADetectiveCharacter::HasKey(FName KeyId) const
{
	if (KeyId == TEXT("RoomKey"))
	{
		return bHasRoomKey;
	}
	return HeldKeys.Contains(KeyId);
}

void ADetectiveCharacter::AddKey(FName KeyId)
{
	if (KeyId == NAME_None)
	{
		return;
	}
	HeldKeys.Add(KeyId);
	if (KeyId == TEXT("RoomKey"))
	{
		bHasRoomKey = true;
	}
}

void ADetectiveCharacter::BeginExamine(AActor* Item)
{
	if (!Item || IsExamining() || !Item->Implements<UExaminableInterface>() || !Item->GetRootComponent())
	{
		return;
	}

	// Where it lies, so it goes back exactly there: on a drawer's leaf it is attached to the leaf.
	USceneComponent* Root = Item->GetRootComponent();
	ExamineHomeParent = Root->GetAttachParent();
	ExamineHomeRelative = Root->GetRelativeTransform();
	ExamineFrom = Item->GetActorTransform();
	Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	// Its visible size, in its own frame. The hit volume is hidden and left out.
	FBox Body(ForceInit);
	ExamineSavedChannels.Reset();
	TInlineComponentArray<UPrimitiveComponent*> Parts(Item);
	for (UPrimitiveComponent* Part : Parts)
	{
		if (!Part || !Part->IsRegistered() || Part->bHiddenInGame)
		{
			continue;
		}
		const FTransform ToItem = Part->GetComponentTransform().GetRelativeTransform(Item->GetActorTransform());
		Body += Part->CalcBounds(ToItem).GetBox();

		// Lit by the examine lights only (channel 1): not by the lantern, which at thirty centimetres
		// either burns it white or, from under the fist, leaves it black.
		ExamineSavedChannels.Emplace(Part, Part->LightingChannels);
		Part->SetLightingChannels(false, true, false);
	}

	// Paper laid as a flat engine Plane has one face: turned over in the hand it vanished. Each gets
	// a back for as long as it is held, the same sheet turned over a hair behind it.
	for (UPrimitiveComponent* Part : Parts)
	{
		UStaticMeshComponent* Sheet = Cast<UStaticMeshComponent>(Part);
		if (!Sheet || Sheet->bHiddenInGame || !Sheet->GetStaticMesh()
			|| Sheet->GetStaticMesh()->GetName() != TEXT("Plane"))
		{
			continue;
		}
		UStaticMeshComponent* Back = NewObject<UStaticMeshComponent>(Item);
		Back->SetStaticMesh(Sheet->GetStaticMesh());
		for (int32 Slot = 0; Slot < Sheet->GetNumMaterials(); ++Slot)
		{
			Back->SetMaterial(Slot, Sheet->GetMaterial(Slot));
		}
		Back->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Back->SetCastShadow(false);
		Back->SetMobility(EComponentMobility::Movable);
		Back->SetupAttachment(Sheet);
		Back->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -0.02f), FRotator(0.f, 0.f, 180.f));
		Back->SetLightingChannels(false, true, false);
		Back->RegisterComponent();
		ExamineBacks.Add(Back);
	}
	const FVector Extent = Body.IsValid ? Body.GetExtent() : FVector(5.f);
	ExamineCentre = Body.IsValid ? Body.GetCenter() : FVector::ZeroVector;
	ExamineRadius = Extent.Size();
	ExamineDistance = FMath::Clamp(ExamineRadius * 2.6f, 16.f, 70.f);
	ExamineZoom = 1.f;

	// Held as it was seen, turned with the head. Something lying flat (a phone, a print) is tipped
	// up so its face is towards him: pitch turns its top towards the camera.
	const FRotator Control = GetControlRotation();
	const FQuat Heading = FRotator(0.f, Control.Yaw, 0.f).Quaternion();
	ExamineSpin = Heading.Inverse() * Item->GetActorQuat();
	const bool bLiesFlat = FVector::DotProduct(Item->GetActorUpVector(), FVector::UpVector) > 0.9f
		&& Extent.Z < 0.35f * FMath::Min(Extent.X, Extent.Y);
	if (bLiesFlat)
	{
		ExamineSpin = FRotator(72.f, 0.f, 0.f).Quaternion() * ExamineSpin;
	}

	ExamineItem = Item;
	ExamineLift = 0.f;
	bExamineReturning = false;
	bExamineTaking = false;
}

void ADetectiveCharacter::EndExamine(bool bTake)
{
	bExamineReturning = true;
	bExamineTaking = bTake;
	// Taken: from where it is held, not from where it lay. Put back: from where it lay.
	if (!bTake)
	{
		if (const USceneComponent* Parent = ExamineHomeParent.Get())
		{
			ExamineFrom = ExamineHomeRelative * Parent->GetComponentTransform();
		}
	}
}

void ADetectiveCharacter::UpdatePickupOutlines(float DeltaTime)
{
	OutlineClock -= DeltaTime;
	if (OutlineClock > 0.f)
	{
		return;
	}
	OutlineClock = 0.2f;

	// The list of things that can be picked up, gathered again now and then (rooms are built once,
	// and a taken thing is destroyed, which the weak pointers notice).
	OutlineScan -= 0.2f;
	if (OutlineScan <= 0.f)
	{
		OutlineScan = 5.f;
		Pickables.Reset();
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			const AClueActor* Clue = Cast<AClueActor>(*It);
			if (It->Implements<UExaminableInterface>() && (!Clue || Clue->IsExaminable()))
			{
				Pickables.Add(*It);
			}
		}
	}

	// Lined while within reach and not in his hand.
	const FVector Eye = FirstPersonCamera->GetComponentLocation();
	const float Reach = InteractionComponent ? InteractionComponent->TraceDistance : 320.f;
	for (const TWeakObjectPtr<AActor>& Weak : Pickables)
	{
		AActor* Item = Weak.Get();
		if (!Item)
		{
			continue;
		}
		const bool bShow = Item != ExamineItem.Get() && FVector::DistSquared(Item->GetActorLocation(), Eye) < FMath::Square(Reach);
		TInlineComponentArray<UPrimitiveComponent*> Parts(Item);
		for (UPrimitiveComponent* Part : Parts)
		{
			if (Part && !Part->bHiddenInGame && Part->bRenderCustomDepth != bShow)
			{
				Part->SetRenderCustomDepth(bShow);
			}
		}
	}
}

void ADetectiveCharacter::RemoveExamineBacks()
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& Back : ExamineBacks)
	{
		if (UStaticMeshComponent* B = Back.Get())
		{
			B->DestroyComponent();
		}
	}
	ExamineBacks.Reset();
}

void ADetectiveCharacter::FinishPutBack()
{
	for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, FLightingChannels>& Saved : ExamineSavedChannels)
	{
		if (UPrimitiveComponent* Part = Saved.Key.Get())
		{
			Part->SetLightingChannels(Saved.Value.bChannel0, Saved.Value.bChannel1, Saved.Value.bChannel2);
		}
	}
	ExamineSavedChannels.Reset();
	RemoveExamineBacks();

	if (AActor* Item = ExamineItem.Get())
	{
		if (USceneComponent* Parent = ExamineHomeParent.Get())
		{
			Item->GetRootComponent()->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform);
			Item->GetRootComponent()->SetRelativeTransform(ExamineHomeRelative);
		}
		else
		{
			Item->SetActorTransform(ExamineFrom);
		}
	}
	if (LanternNearLight)
	{
		LanternNearLight->SetAttenuationRadius(LanternNearRadius);
	}
	ExamineItem = nullptr;
	ExamineHomeParent = nullptr;
	bExamineReturning = false;
	bExamineTaking = false;
	FirstPersonCamera->PostProcessBlendWeight = 0.f;
	ExamineLight->SetVisibility(false);
	ExamineFill->SetVisibility(false);
}

void ADetectiveCharacter::UpdateExamine(float DeltaTime)
{
	AActor* Item = ExamineItem.Get();
	if (!Item)
	{
		if (ExamineHomeParent.IsValid() || ExamineSavedChannels.Num() > 0)
		{
			FinishPutBack();
		}
		return;
	}

	const float Step = DeltaTime / ExamineLiftTime;
	ExamineLift = FMath::Clamp(ExamineLift + (bExamineReturning ? -Step : Step), 0.f, 1.f);

	if (bExamineReturning && bExamineTaking && ExamineLift <= 0.6f)
	{
		// Kept: it goes into a pocket as it comes down out of view.
		if (IExaminableInterface* Examinable = Cast<IExaminableInterface>(Item))
		{
			Examinable->OnTaken(this);
		}
		ExamineSavedChannels.Reset();
		RemoveExamineBacks();
		ExamineHomeParent = nullptr;
		ExamineItem = nullptr;
		Item->Destroy();
		if (LanternNearLight)
		{
			LanternNearLight->SetAttenuationRadius(LanternNearRadius);
		}
		bExamineReturning = false;
		bExamineTaking = false;
		FirstPersonCamera->PostProcessBlendWeight = 0.f;
		ExamineLight->SetVisibility(false);
		ExamineFill->SetVisibility(false);
		return;
	}
	if (bExamineReturning && ExamineLift <= 0.f)
	{
		FinishPutBack();
		return;
	}

	// Held in front of the eye, a little right of the middle (the lantern hangs to the left), never
	// so close that its near side is cut by the camera's near plane.
	const FVector Scale = Item->GetActorScale3D();
	const float Distance = FMath::Max(ExamineDistance * ExamineZoom, ExamineRadius * 0.65f + 11.f);
	const FQuat Head = GetControlRotation().Quaternion();
	const FVector Eye = FirstPersonCamera->GetComponentLocation();
	const FQuat HeldTurn = Head * ExamineSpin;
	const FVector HeldAt = Eye + Head.RotateVector(FVector(Distance, 2.5f, 0.5f)) - HeldTurn.RotateVector(ExamineCentre * Scale);

	// Taking: it drops down and away under the frame instead of going back.
	FVector FromAt = ExamineFrom.GetLocation();
	FQuat FromTurn = ExamineFrom.GetRotation();
	if (bExamineReturning && bExamineTaking)
	{
		FromAt = Eye + Head.RotateVector(FVector(Distance * 0.6f, 6.f, -28.f));
		FromTurn = HeldTurn;
	}
	const float Eased = FMath::InterpEaseInOut(0.f, 1.f, ExamineLift, 2.f);
	Item->SetActorLocationAndRotation(FMath::Lerp(FromAt, HeldAt, Eased), FQuat::Slerp(FromTurn, HeldTurn, Eased));

	FirstPersonCamera->PostProcessSettings.DepthOfFieldFocalDistance = Distance;
	FirstPersonCamera->PostProcessBlendWeight = Eased;
	ExamineLight->SetVisibility(true);
	ExamineLight->SetIntensity(ExamineCandelas * Eased);
	ExamineFill->SetVisibility(true);
	ExamineFill->SetIntensity(ExamineFillCandelas * Eased);
}

FText ADetectiveCharacter::GetExaminePrompt() const
{
	const IExaminableInterface* Examinable = Cast<const IExaminableInterface>(ExamineItem.Get());
	if (!Examinable || bExamineReturning)
	{
		return FText::GetEmpty();
	}
	return FText::FromString(Examinable->IsTakeable()
		? TEXT("[E] Take      [Mouse] Turn      [Wheel] Closer")
		: TEXT("[E] Put back      [Mouse] Turn      [Wheel] Closer"));
}
