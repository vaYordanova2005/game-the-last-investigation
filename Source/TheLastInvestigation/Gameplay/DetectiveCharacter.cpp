#include "DetectiveCharacter.h"
#include "ExploreMode.h"
#include "HouseSoundActor.h"
#include "InvestigationSettings.h"
#include "RoomHUD.h"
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
#include "KeyPickupActor.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "LanternPickupActor.h"
#include "MasterBedroomActor.h"
#include "CodeEntryInterface.h"
#include "InteractableInterface.h"
#include "CodeLockActor.h"
#include "DetectiveThoughts.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "StoppedClockComponent.h"
#include "KeypadTones.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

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

	EyeFillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EyeFillLight"));
	EyeFillLight->SetupAttachment(FirstPersonCamera);
	EyeFillLight->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
	EyeFillLight->SetUseInverseSquaredFalloff(false);
	EyeFillLight->SetLightFalloffExponent(EyeFillFalloff);
	EyeFillLight->SetLightColor(FLinearColor(1.f, 0.72f, 0.34f)); // the lantern's own gold
	EyeFillLight->SetAttenuationRadius(EyeFillRadius);
	EyeFillLight->SetCastShadows(false);
	// It is only there to take the black out of a shadow: no glint on lacquer or glass, no glow in the
	// fog round his head, and nothing bounced on into the rest of the room.
	EyeFillLight->SetSpecularScale(0.f);
	EyeFillLight->SetVolumetricScatteringIntensity(0.f);
	EyeFillLight->SetIndirectLightingIntensity(0.f);
	EyeFillLight->SetAffectTranslucentLighting(false);
	EyeFillLight->SetMobility(EComponentMobility::Movable);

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

	ToggleLanternAction = NewObject<UInputAction>(this, TEXT("IA_ToggleLantern"));
	ToggleLanternAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(ToggleLanternAction, EKeys::L);

	// The inventory. A and D move him as well, but he does not move while it is open.
	InventoryAction = NewObject<UInputAction>(this, TEXT("IA_Inventory"));
	InventoryAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(InventoryAction, EKeys::Tab);
	PrevAction = NewObject<UInputAction>(this, TEXT("IA_Prev"));
	PrevAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(PrevAction, EKeys::A);
	MappingContext->MapKey(PrevAction, EKeys::Left);
	NextAction = NewObject<UInputAction>(this, TEXT("IA_Next"));
	NextAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(NextAction, EKeys::D);
	MappingContext->MapKey(NextAction, EKeys::Right);

	// The code screen: W/S and the arrows turn a dial (A/D pick one, through the inventory's actions),
	// Esc steps back as Tab does. W and S move him as well, but he does not move while it is open.
	CodeUpAction = NewObject<UInputAction>(this, TEXT("IA_CodeUp"));
	CodeUpAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(CodeUpAction, EKeys::W);
	MappingContext->MapKey(CodeUpAction, EKeys::Up);
	CodeDownAction = NewObject<UInputAction>(this, TEXT("IA_CodeDown"));
	CodeDownAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(CodeDownAction, EKeys::S);
	MappingContext->MapKey(CodeDownAction, EKeys::Down);
	CancelAction = NewObject<UInputAction>(this, TEXT("IA_Cancel"));
	CancelAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(CancelAction, EKeys::Escape);

	// The keypad (the study door): the number keys type, Backspace erases, Enter tries as E does,
	// the left button presses the key picked on screen. None of them does anything elsewhere.
	const FKey RowKeys[10] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	const FKey PadKeys[10] = { EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour,
		EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
	for (int32 Digit = 0; Digit < 10; ++Digit)
	{
		UInputAction* Action = NewObject<UInputAction>(this, *FString::Printf(TEXT("IA_KeypadDigit%d"), Digit));
		Action->ValueType = EInputActionValueType::Boolean;
		MappingContext->MapKey(Action, RowKeys[Digit]);
		MappingContext->MapKey(Action, PadKeys[Digit]);
		KeypadDigitActions.Add(Action);
	}
	KeypadEraseAction = NewObject<UInputAction>(this, TEXT("IA_KeypadErase"));
	KeypadEraseAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(KeypadEraseAction, EKeys::BackSpace);
	MappingContext->MapKey(KeypadEraseAction, EKeys::Delete);
	KeypadPressAction = NewObject<UInputAction>(this, TEXT("IA_KeypadPress"));
	KeypadPressAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(KeypadPressAction, EKeys::LeftMouseButton);
	KeypadEnterAction = NewObject<UInputAction>(this, TEXT("IA_KeypadEnter"));
	KeypadEnterAction->ValueType = EInputActionValueType::Boolean;
	MappingContext->MapKey(KeypadEnterAction, EKeys::Enter);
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

	float EyeFill = EyeFillBrightness;
	FParse::Value(FCommandLine::Get(), TEXT("-EyeFill="), EyeFill);
	LanternController->Initialize(LanternLight, FlameMesh, FlameMat, LanternNearLight, LanternNearCandelas, EyeFillLight, EyeFill);
}

void ADetectiveCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateLanternSway(DeltaTime);
	UpdateLanternSwing(DeltaTime);
	UpdateExamine(DeltaTime);
	UpdateWakeUp(DeltaTime);
	if (!bInventoryOpen)
	{
		// Waits while the inventory is open, or opening it at once would swallow the line.
		TakenTime = FMath::Max(TakenTime - DeltaTime, 0.f);
	}
	CodeShake = FMath::Max(CodeShake - DeltaTime * 2.5f, 0.f);
	KeypadPressGlow = FMath::Max(KeypadPressGlow - DeltaTime * 6.f, 0.f);
	if (CodeAccept > 0.f)
	{
		// The right code on the keypad: the display stays green a moment, then the screen goes.
		CodeAccept = FMath::Max(CodeAccept - DeltaTime * 1.4f, 0.f);
		if (CodeAccept <= 0.f)
		{
			CodeTarget.Reset();
		}
	}
	ThoughtTime += DeltaTime;
	if (IsCodeEntryOpen() && !CodeTarget->Implements<UCodeEntryInterface>())
	{
		CodeTarget.Reset();
	}
	if (!bWaking && WakeRigDrop > 0.f)
	{
		WakeRigDrop = FMath::FInterpTo(WakeRigDrop, 0.f, DeltaTime, 4.5f);
		WakeRigDrop = WakeRigDrop < 0.05f ? 0.f : WakeRigDrop;
	}
	UpdateCrouchCamera(DeltaTime);
	if (!bInScene)
	{
		UpdatePickupOutlines(DeltaTime);
		UpdateClockGlance(DeltaTime);
	}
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

	LanternRig->SetRelativeLocation(Stride + SwayLag + FVector(0.f, 0.f, -WakeRigDrop));
	LanternRig->SetRelativeRotation(FRotator(SwayLag.Z * 0.7f, SwayLag.Y * 0.9f, -SwayLag.Y * 0.6f));
}

void ADetectiveCharacter::UpdateLanternSwing(float DeltaTime)
{
	if (!LanternMesh || !LanternRig || !bCarryingLantern || DeltaTime <= KINDA_SMALL_NUMBER)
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
		EIC->BindAction(CrouchAction, ETriggerEvent::Completed, this, &ADetectiveCharacter::HandleCrouchEnd);
		EIC->BindAction(ToggleLanternAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleToggleLantern);
		EIC->BindAction(InventoryAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleInventory);
		EIC->BindAction(PrevAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandlePrev);
		EIC->BindAction(NextAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleNext);
		EIC->BindAction(CodeUpAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleCodeUp);
		EIC->BindAction(CodeDownAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleCodeDown);
		EIC->BindAction(CancelAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleCancel);
		for (int32 Digit = 0; Digit < KeypadDigitActions.Num(); ++Digit)
		{
			// Digit 0 is the key under 8 (10), 1-9 are 0-8.
			const int32 Key = Digit == 0 ? 10 : Digit - 1;
			EIC->BindActionValueLambda(KeypadDigitActions[Digit], ETriggerEvent::Started, [this, Key](const FInputActionValue&)
			{
				if (IsKeypadOpen())
				{
					KeypadPick = Key;
					PressKeypadKey(Key);
				}
			});
		}
		EIC->BindAction(KeypadEraseAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleKeypadErase);
		EIC->BindAction(KeypadPressAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleKeypadPress);
		EIC->BindAction(KeypadEnterAction, ETriggerEvent::Started, this, &ADetectiveCharacter::HandleKeypadEnter);
	}
}

void ADetectiveCharacter::HandleMove(const FInputActionValue& Value)
{
	if (IsInputHeld())
	{
		return;
	}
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
	if (IsCodeEntryOpen())
	{
		// Dragging the mouse: across picks a dial, up and down turns it, a step per so much travel.
		CodeMouse += Axis;
		const float PickTravel = 22.f;
		const float TurnTravel = 14.f;
		while (FMath::Abs(CodeMouse.X) >= PickTravel)
		{
			const int32 Step = CodeMouse.X > 0.f ? 1 : -1;
			CodeMouse.X -= Step * PickTravel;
			CodeMouse.Y = 0.f;
			PickCodeDial(Step);
		}
		while (FMath::Abs(CodeMouse.Y) >= TurnTravel)
		{
			const int32 Step = CodeMouse.Y > 0.f ? 1 : -1;
			CodeMouse.Y -= Step * TurnTravel;
			TurnCodeDial(Step);
		}
		return;
	}
	if (IsInputHeld() && !bInventoryOpen && !bSceneLook)
	{
		return;
	}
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
	if (bInventoryOpen)
	{
		return;
	}
	const UInvestigationSettings& Settings = UInvestigationSettings::Get();
	AddControllerYawInput(Axis.X * Settings.MouseSensitivity);
	AddControllerPitchInput(Axis.Y * Settings.MouseSensitivity * (Settings.bInvertMouse ? -1.f : 1.f));
}

void ADetectiveCharacter::HandleInteract(const FInputActionValue& Value)
{
	if (IsCodeEntryOpen())
	{
		TryCode();
		return;
	}
	if (IsInputHeld())
	{
		return;
	}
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
	if (IsCodeEntryOpen())
	{
		const float Wheel = Value.Get<float>();
		if (!FMath::IsNearlyZero(Wheel))
		{
			TurnCodeDial(Wheel > 0.f ? 1 : -1);
		}
		return;
	}
	if (IsExamining() && !bExamineReturning)
	{
		ExamineZoom = FMath::Clamp(ExamineZoom - Value.Get<float>() * 0.1f, 0.55f, 1.3f);
	}
}

void ADetectiveCharacter::HandleCrouch(const FInputActionValue& Value)
{
	if (IsExamining() || IsInputHeld())
	{
		return;
	}
	if (bIsCrouched && !UInvestigationSettings::Get().bHoldToCrouch)
	{
		UnCrouch();
	}
	else
	{
		Crouch();
	}
}

void ADetectiveCharacter::HandleCrouchEnd(const FInputActionValue& Value)
{
	if (UInvestigationSettings::Get().bHoldToCrouch)
	{
		UnCrouch();
	}
}

// Visibility, not intensity: the lantern component sets the lights' intensity and the flame's scale
// every frame for the flicker, and a hidden component keeps its values but neither lights nor draws.
void ADetectiveCharacter::HandleToggleLantern(const FInputActionValue& Value)
{
	// Only a lantern in his hand: the one he wakes beside is cold until he has picked it up.
	if (IsInputHeld() || !bCarryingLantern)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(LanternBlinkTimer);
	SetLanternLit(!bLanternLit);
	AHouseSoundActor::PlayHeld(this, bLanternLit ? TEXT("lantern_light") : TEXT("lantern_out"), 0.7f);
}

void ADetectiveCharacter::HandleInventory(const FInputActionValue& Value)
{
	if (IsCodeEntryOpen())
	{
		EndCodeEntry();
		return;
	}
	if (bInventoryOpen)
	{
		CloseInventory();
		return;
	}
	if (bInScene || bWaking || IsExamining())
	{
		return;
	}
	OpenInventory();
}

void ADetectiveCharacter::HandlePrev(const FInputActionValue& Value)
{
	if (IsCodeEntryOpen())
	{
		PickCodeDial(-1);
		return;
	}
	StepInventory(-1);
}

void ADetectiveCharacter::HandleNext(const FInputActionValue& Value)
{
	if (IsCodeEntryOpen())
	{
		PickCodeDial(1);
		return;
	}
	StepInventory(1);
}

void ADetectiveCharacter::HandleCodeUp(const FInputActionValue& Value)
{
	if (IsCodeEntryOpen())
	{
		TurnCodeDial(1);
	}
}

void ADetectiveCharacter::HandleCodeDown(const FInputActionValue& Value)
{
	if (IsCodeEntryOpen())
	{
		TurnCodeDial(-1);
	}
}

void ADetectiveCharacter::HandleCancel(const FInputActionValue& Value)
{
	// Esc steps back out of what is open; with nothing open, it is the pause.
	if (bInventoryOpen)
	{
		CloseInventory();
	}
	else if (IsCodeEntryOpen())
	{
		EndCodeEntry();
	}
	else if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ARoomHUD* HUD = PC->GetHUD<ARoomHUD>())
		{
			HUD->OpenPauseMenu();
		}
	}
}

void ADetectiveCharacter::HandleKeypadErase(const FInputActionValue& Value)
{
	if (IsKeypadOpen())
	{
		KeypadPick = KeypadEraseKey;
		PressKeypadKey(KeypadEraseKey);
	}
}

void ADetectiveCharacter::HandleKeypadPress(const FInputActionValue& Value)
{
	if (IsKeypadOpen())
	{
		PressKeypadKey(KeypadPick);
	}
}

void ADetectiveCharacter::HandleKeypadEnter(const FInputActionValue& Value)
{
	if (IsCodeEntryOpen())
	{
		TryCode();
	}
}

void ADetectiveCharacter::PressKeypadKey(int32 Key)
{
	if (!IsKeypadOpen() || CodeAccept > 0.f || Key < 0 || Key >= KeypadKeys)
	{
		return;
	}
	KeypadLastKey = Key;
	KeypadPressGlow = 1.f;
	if (Key == KeypadEnterKey)
	{
		TryCode();
		return;
	}
	KeypadTones::Play(this, KeypadTones::ETone::Press);
	if (Key == KeypadEraseKey)
	{
		if (CodeDigits.Num() > 0)
		{
			CodeDigits.Pop();
		}
		return;
	}
	const ICodeEntryInterface* Entry = Cast<ICodeEntryInterface>(CodeTarget.Get());
	if (Entry && CodeDigits.Num() < Entry->GetCodeLength())
	{
		CodeDigits.Add(Key == 10 ? 0 : Key + 1);
	}
}

void ADetectiveCharacter::BeginCodeEntry(AActor* Target)
{
	ICodeEntryInterface* Entry = Cast<ICodeEntryInterface>(Target);
	if (!Entry || IsCodeEntryOpen() || IsExamining() || bWaking || bInventoryOpen)
	{
		return;
	}
	CodeTarget = Target;
	bCodeKeypad = Entry->IsKeypad();
	CodeDigits = Entry->GetCodeDigits();
	if (bCodeKeypad)
	{
		// A keypad's field is empty every time it is woken.
		CodeDigits.Reset();
		KeypadPick = 4;
		KeypadLastKey = -1;
		KeypadPressGlow = 0.f;
	}
	else
	{
		CodeDigits.SetNumZeroed(FMath::Max(Entry->GetCodeLength(), 1));
	}
	CodeAccept = 0.f;
	CodeSlot = 0;
	CodeShake = 0.f;
	CodeMouse = FVector2D::ZeroVector;
	GetCharacterMovement()->StopMovementImmediately();
}

void ADetectiveCharacter::EndCodeEntry()
{
	if (CodeAccept > 0.f)
	{
		return;
	}
	if (ICodeEntryInterface* Entry = Cast<ICodeEntryInterface>(CodeTarget.Get()))
	{
		Entry->SetCodeDigits(CodeDigits);
	}
	CodeTarget.Reset();
}

void ADetectiveCharacter::TurnCodeDial(int32 Steps)
{
	if (bCodeKeypad)
	{
		// On the keypad, "turn" moves the pick up and down the grid (a positive step is up).
		const int32 Row = FMath::Clamp(KeypadPick / 3 - Steps, 0, KeypadKeys / 3 - 1);
		KeypadPick = Row * 3 + KeypadPick % 3;
		return;
	}
	if (CodeDigits.IsValidIndex(CodeSlot))
	{
		CodeDigits[CodeSlot] = ((CodeDigits[CodeSlot] + Steps) % 10 + 10) % 10;
		AHouseSoundActor::PlayHeld(this, TEXT("lock_dial"), 1.f);
	}
}

void ADetectiveCharacter::PickCodeDial(int32 Slots)
{
	if (bCodeKeypad)
	{
		const int32 Column = FMath::Clamp(KeypadPick % 3 + Slots, 0, 2);
		KeypadPick = (KeypadPick / 3) * 3 + Column;
		return;
	}
	CodeSlot = FMath::Clamp(CodeSlot + Slots, 0, FMath::Max(CodeDigits.Num() - 1, 0));
}

void ADetectiveCharacter::TryCode()
{
	ICodeEntryInterface* Entry = Cast<ICodeEntryInterface>(CodeTarget.Get());
	if (!Entry)
	{
		CodeTarget.Reset();
		return;
	}
	if (bCodeKeypad)
	{
		if (CodeAccept > 0.f)
		{
			return;
		}
		KeypadLastKey = KeypadEnterKey;
		KeypadPressGlow = 1.f;
		if (Entry->SubmitCode(CodeDigits, this))
		{
			KeypadTones::Play(this, KeypadTones::ETone::Right);
			CodeAccept = 1.f;
		}
		else
		{
			KeypadTones::Play(this, KeypadTones::ETone::Wrong);
			CodeShake = 1.f;
			CodeDigits.Reset();
		}
		return;
	}
	if (Entry->SubmitCode(CodeDigits, this))
	{
		CodeTarget.Reset();
	}
	else
	{
		CodeShake = 1.f;
	}
}

FText ADetectiveCharacter::GetCodeEntryPrompt() const
{
	if (bCodeKeypad)
	{
		return NSLOCTEXT("Detective", "KeypadControls", "[0-9] Type   [Backspace] Erase   [E] Enter   [Tab] Back");
	}
	return NSLOCTEXT("Detective", "CodeEntryControls", "[W/S] Turn   [A/D] Next   [E] Try   [Tab] Back");
}

void ADetectiveCharacter::OpenNearestCodeEntry(bool bAndTry)
{
	// Anything a code goes into that would take E now: an unopened code lock, the television's
	// remote while the set asks for its code.
	AActor* Nearest = nullptr;
	float Best = 400.f;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		IInteractableInterface* Usable = Cast<IInteractableInterface>(*It);
		if (!Usable || !It->Implements<UCodeEntryInterface>() || Usable->GetInteractPrompt(this).IsEmpty())
		{
			continue;
		}
		const float Away = FVector::Dist(It->GetActorLocation(), GetPawnViewLocation());
		if (Away < Best)
		{
			Best = Away;
			Nearest = *It;
		}
	}
	if (IInteractableInterface* Usable = Cast<IInteractableInterface>(Nearest))
	{
		Usable->Interact(this);
		if (bAndTry)
		{
			// -RoomShotCodeWrong=<digits>: those, not what the dials stand at.
			FString Digits;
			if (FParse::Value(FCommandLine::Get(), TEXT("-RoomShotCodeWrong="), Digits) && Digits.Len() == CodeDigits.Num())
			{
				for (int32 i = 0; i < Digits.Len(); ++i)
				{
					CodeDigits[i] = FChar::ConvertCharDigitToInt(Digits[i]);
				}
			}
			TryCode();
		}
	}
}

void ADetectiveCharacter::Think(FName ThoughtId, bool bEvenIfHad)
{
	const FDetectiveThought* Thought = DetectiveThoughts::Find(ThoughtId);
	if (!Thought || ExploreMode::IsActive() || (ThoughtsHad.Contains(ThoughtId) && !bEvenIfHad))
	{
		return;
	}
	ThoughtsHad.Add(ThoughtId);
	UE_LOG(LogTemp, Log, TEXT("Thought: %s"), *ThoughtId.ToString());
	ThoughtText = Thought->Line;
	ThoughtTime = 0.f;
	ThoughtLength = Thought->Seconds;
	// The voice, once the line is recorded: it decides how long the words stay up.
	if (Thought->Voice)
	{
		if (USoundBase* Voice = Cast<USoundBase>(FSoftObjectPath(Thought->Voice).TryLoad()))
		{
			UGameplayStatics::SpawnSound2D(this, Voice);
			ThoughtLength = FMath::Max(ThoughtLength, Voice->GetDuration() + 0.6f);
		}
	}
}

FText ADetectiveCharacter::GetThoughtLine() const
{
	return GetThoughtOpacity() > 0.f ? ThoughtText : FText::GetEmpty();
}

float ADetectiveCharacter::GetThoughtOpacity() const
{
	if (ThoughtText.IsEmpty() || ThoughtTime >= ThoughtLength)
	{
		return 0.f;
	}
	const float In = FMath::Clamp(ThoughtTime / 0.35f, 0.f, 1.f);
	const float Out = FMath::Clamp((ThoughtLength - ThoughtTime) / 0.6f, 0.f, 1.f);
	return FMath::Min(In, Out);
}

FText ADetectiveCharacter::GetTakenLine() const
{
	if (TakenTime > 0.f && !TakenName.IsEmpty())
	{
		return FText::Format(NSLOCTEXT("Detective", "Taken", "{0}      [Tab] Inventory"), TakenName);
	}
	return FText::GetEmpty();
}

void ADetectiveCharacter::SetLanternLit(bool bLit)
{
	bLanternLit = bLit;
	bLanternEverLit |= bLit;
	for (USceneComponent* Part : { static_cast<USceneComponent*>(LanternLight), static_cast<USceneComponent*>(LanternNearLight),
								   static_cast<USceneComponent*>(EyeFillLight), static_cast<USceneComponent*>(FlameMesh) })
	{
		if (Part)
		{
			Part->SetVisibility(bLit);
		}
	}
}

void ADetectiveCharacter::HoldLanternForFilm(bool bHeld, bool bLit)
{
	LanternRig->SetVisibility(bHeld, /*bPropagateToChildren*/ true);
	SetLanternLit(bHeld && bLit);
}

void ADetectiveCharacter::SetLanternLevel(float Level)
{
	LanternController->SetLevel(Level);
}

void ADetectiveCharacter::ShowScareFace(float Seconds)
{
	ScareFaceStart = GetWorld()->GetTimeSeconds();
	ScareFaceEnd = ScareFaceStart + Seconds;
}

bool ADetectiveCharacter::IsScareFaceShown() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < ScareFaceEnd;
}

float ADetectiveCharacter::GetScareFaceAge() const
{
	return GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds() - ScareFaceStart) : 0.f;
}

void ADetectiveCharacter::BlinkLantern(float Seconds)
{
	if (!bLanternLit)
	{
		return;
	}
	SetLanternLit(false);
	GetWorldTimerManager().SetTimer(LanternBlinkTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { SetLanternLit(true); }), Seconds, false);
}

void ADetectiveCharacter::PutOutLantern()
{
	if (!IsLanternLit())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(LanternBlinkTimer);
	SetLanternLit(false);
	bLanternEverLit = false;
}

FText ADetectiveCharacter::GetHintPrompt() const
{
	// Until he has lit it once: the one thing the game tells him about the lantern.
	if (bCarryingLantern && !bLanternLit && !bLanternEverLit && !bWaking)
	{
		return NSLOCTEXT("Detective", "LightLanternHint", "[L] Light the lantern");
	}
	return FText::GetEmpty();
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
	if (bWaking)
	{
		return;
	}
	FVector At = FirstPersonCamera->GetRelativeLocation();
	if (!FMath::IsNearlyEqual(At.Z, EyeHeight, 0.01f))
	{
		At.Z = FMath::FInterpTo(At.Z, EyeHeight, DeltaTime, 7.f);
		FirstPersonCamera->SetRelativeLocation(At);
	}
}

// ---------------------------------------------------------------------------------------------
// The waking.
// ---------------------------------------------------------------------------------------------

namespace
{
	/** Piecewise linear through (time, value) keys; held at the ends. */
	float WakeCurve(float T, std::initializer_list<FVector2f> Keys)
	{
		const FVector2f* Prev = nullptr;
		for (const FVector2f& Key : Keys)
		{
			if (T <= Key.X)
			{
				if (!Prev)
				{
					return Key.Y;
				}
				const float Alpha = (T - Prev->X) / FMath::Max(Key.X - Prev->X, KINDA_SMALL_NUMBER);
				return FMath::Lerp(Prev->Y, Key.Y, FMath::SmoothStep(0.f, 1.f, Alpha));
			}
			Prev = &Key;
		}
		return Prev ? Prev->Y : 0.f;
	}
}

void ADetectiveCharacter::BeginWakeUp(float StartAt, bool bHold)
{
	bWaking = true;
	bWakeHold = bHold;
	WakeTime = StartAt;
	WakeYaw = GetControlRotation().Yaw;
	// The game mode starts this as the player logs in, before the rooms have run BeginPlay: there is no
	// floor yet to trace, and a lantern put down now went in under the boards. It goes down on the
	// first frame of the waking instead; the hand is out of sight from the start.
	bLanternToFloor = true;
	if (HandMesh)
	{
		HandMesh->SetVisibility(false);
	}
	if (HasActorBegunPlay() && GetWorld() && GetWorld()->HasBegunPlay())
	{
		bLanternToFloor = false;
		PutLanternDown();
	}
	UpdateWakeUp(0.f);
}

void ADetectiveCharacter::PutLanternDown()
{
	if (!bCarryingLantern || !LanternMesh || !GetWorld())
	{
		return;
	}

	// On the edge of the bed, where it is seen (on the floor beside him nobody looked down).
	// Beside him on the floor if the room is not there.
	const FRotator Facing(0.f, GetControlRotation().Yaw, 0.f);
	FVector Spot = GetActorLocation() + Facing.RotateVector(FVector(40.f, 52.f, 0.f));
	float RestYaw = Facing.Yaw + 70.f;
	bool bOnBed = false;
	for (TActorIterator<AMasterBedroomActor> It(GetWorld()); It; ++It)
	{
		Spot = It->LanternRestSpot();
		RestYaw = It->GetActorRotation().Yaw + LanternBedYaw;
		bOnBed = true;
		break;
	}
	FHitResult Floor;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LanternFloor), false, this);
	// The bedding over the mattress, if it answers a trace; otherwise the mattress top.
	FHitResult Bedding;
	if (bOnBed && GetWorld()->LineTraceSingleByChannel(Bedding, Spot + FVector(0.f, 0.f, 40.f), Spot - FVector(0.f, 0.f, 10.f), ECC_Visibility, Params))
	{
		Spot.Z = Bedding.ImpactPoint.Z;
	}
	if (!bOnBed && GetWorld()->LineTraceSingleByChannel(Floor, Spot + FVector(0.f, 0.f, 50.f), Spot - FVector(0.f, 0.f, 300.f), ECC_Visibility, Params))
	{
		Spot = Floor.ImpactPoint;
	}
	else if (!bOnBed)
	{
		Spot.Z -= GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}

	// The mesh's origin is the top of its bail; stand its foot on the floor.
	float FootBelowOrigin = 0.f;
	if (const UStaticMesh* LanternShape = LanternMesh->GetStaticMesh())
	{
		FootBelowOrigin = -LanternShape->GetBoundingBox().Min.Z;
	}
	LanternMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	LanternMesh->SetWorldLocationAndRotation(Spot + FVector(0.f, 0.f, FootBelowOrigin), FRotator(0.f, RestYaw, 0.f));
	if (HandMesh)
	{
		HandMesh->SetVisibility(false);
	}
	bCarryingLantern = false;
	// He wakes in the dark: the lantern beside him has gone out. The pickup outline is what finds it.
	SetLanternLit(false);
	bLanternEverLit = false;
	LanternMesh->SetRenderCustomDepth(true);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GetWorld()->SpawnActor<ALanternPickupActor>(Spot, FRotator(0.f, Facing.Yaw, 0.f), SpawnParams);
	UE_LOG(LogTemp, Log, TEXT("Wake: lantern set down at %s (%s)"), *Spot.ToString(), bOnBed ? TEXT("on the bed") : Floor.bBlockingHit ? TEXT("floor") : TEXT("no floor found"));
}

void ADetectiveCharacter::PickUpLantern()
{
	if (bCarryingLantern || !LanternMesh || !LanternRig)
	{
		return;
	}
	LanternMesh->AttachToComponent(LanternRig, FAttachmentTransformRules::KeepRelativeTransform);
	LanternMesh->SetRelativeLocationAndRotation(FVector(GripForward, GripRight, GripUp), FRotator(0.f, HandYaw, 0.f));
	if (HandMesh)
	{
		HandMesh->SetVisibility(true);
	}
	bCarryingLantern = true;
	AHouseSoundActor::PlayHeld(this, TEXT("lantern_lift"), 0.7f);
	LanternMesh->SetRenderCustomDepth(false);
	bSwingPrimed = false;
	// The arm comes up into the frame from below.
	WakeRigDrop = 45.f;
}

void ADetectiveCharacter::UpdateWakeUp(float DeltaTime)
{
	if (!bWaking)
	{
		return;
	}
	if (bLanternToFloor && DeltaTime > 0.f)
	{
		bLanternToFloor = false;
		PutLanternDown();
	}
	if (!bWakeHold)
	{
		WakeTime += DeltaTime;
	}
	const float T = WakeTime;
	if (!bWakeHold && T >= WakeWhereAt)
	{
		Think(DetectiveThoughts::WakeWhere);
	}
	if (!bWakeHold && T >= WakeWhatAt)
	{
		Think(DetectiveThoughts::WakeWhat);
	}
	const float Standing = EyeHeight;
	const float Lying = WakeLyingEye - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	// Lying on his back with the head turned a little: looking up at the man over him, feet to
	// head. Then up to an elbow, a breath, and up onto his feet, ending on the waking pose's
	// slight downward look.
	const float Breath = FMath::Sin(T * 1.9f) * 0.8f;
	const float EyeZ = WakeCurve(T, { {7.5f, Lying}, {9.0f, Lying + 34.f}, {9.8f, Lying + 36.f}, {11.8f, Standing + 3.f}, {WakeDuration, Standing} })
		+ (T < 7.5f ? Breath : 0.f);
	const float Back = WakeCurve(T, { {7.5f, -18.f}, {9.0f, -12.f}, {11.8f, 0.f} });
	const float Pitch = WakeCurve(T, { {3.f, 34.f}, {7.5f, 31.f}, {9.0f, 20.f}, {9.8f, 18.f}, {11.8f, -9.f}, {WakeDuration, -7.f} })
		+ (T < 7.5f ? Breath * 0.6f : 0.f);
	const float Roll = WakeCurve(T, { {7.5f, 11.f}, {9.0f, 5.f}, {11.8f, -2.f}, {WakeDuration, 0.f} });

	FirstPersonCamera->SetRelativeLocation(FVector(Back, 0.f, EyeZ));
	if (AController* PC = GetController())
	{
		PC->SetControlRotation(FRotator(Pitch, WakeYaw, Roll));
	}

	// The eyes: black, half open, shut again, open, a last slow blink, open.
	if (APlayerController* Player = Cast<APlayerController>(GetController()))
	{
		if (Player->PlayerCameraManager)
		{
			const float Shut = WakeCurve(T, { {1.2f, 1.f}, {1.9f, 0.45f}, {2.3f, 1.f}, {2.6f, 1.f}, {3.4f, 0.2f}, {3.9f, 0.15f},
											  {4.2f, 0.7f}, {4.6f, 0.05f}, {5.2f, 0.f} });
			Player->PlayerCameraManager->SetManualCameraFade(Shut, FLinearColor::Black, false);
		}
	}

	if (!bWakeHold && T >= WakeDuration)
	{
		bWaking = false;
		FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, EyeHeight));
		if (APlayerController* Player = Cast<APlayerController>(GetController()))
		{
			Player->SetControlRotation(FRotator(-7.f, WakeYaw, 0.f));
			if (Player->PlayerCameraManager)
			{
				Player->PlayerCameraManager->StopCameraFade();
				Player->PlayerCameraManager->SetManualCameraFade(0.f, FLinearColor::Black, false);
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------
// The finale.
// ---------------------------------------------------------------------------------------------

void ADetectiveCharacter::BeginScene()
{
	HoldForScene();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	LanternMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	bCarryingLantern = false;
	HandMesh->SetVisibility(false);
	// A film camera's shutter: half the frame open.
	FPostProcessSettings& Film = FirstPersonCamera->PostProcessSettings;
	Film.bOverride_MotionBlurAmount = true;
	Film.MotionBlurAmount = 0.5f;
	Film.bOverride_MotionBlurTargetFPS = true;
	Film.MotionBlurTargetFPS = 24;
	// Seen from across a lamplit room, not in his own hand: the room's lamps light it too.
	LanternMesh->SetLightingChannels(true, false, true);
}

void ADetectiveCharacter::PoseForScene(const FVector& Eye, const FRotator& Look, float Fov)
{
	SetActorLocation(Eye - FVector(0.f, 0.f, EyeHeight));
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, EyeHeight));
	FirstPersonCamera->SetFieldOfView(Fov);
	if (AController* PC = GetController())
	{
		PC->SetControlRotation(Look);
	}
}

void ADetectiveCharacter::SetSceneLanternLit(bool bLit, float Candelas)
{
	SetLanternLit(bLit);
	EyeFillLight->SetVisibility(false);
	LanternController->SetBurn(Candelas);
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

	AHouseSoundActor::PlayHeld(this, Cast<IExaminableInterface>(Item)->GetItemKey() != NAME_None ? TEXT("item_key") : TEXT("item_lift"), 1.5f);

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

void ADetectiveCharacter::Carry(AActor* Item)
{
	const IExaminableInterface* Examinable = Cast<IExaminableInterface>(Item);
	if (!Examinable)
	{
		return;
	}
	Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Item->SetActorHiddenInGame(true);
	Item->SetActorEnableCollision(false);
	FCarriedItem& Added = Carried.AddDefaulted_GetRef();
	Added.Item = Item;
	Added.Name = Examinable->GetItemName();
	Added.Line = Examinable->GetItemLine();
	Added.KeyId = Examinable->GetItemKey();
	++CarriedRevision;
	// Opened next time on the thing just found.
	InventoryIndex = Carried.Num() - 1;
	TakenName = Added.Name;
	TakenTime = 5.f;
}

void ADetectiveCharacter::UseUpKey(FName KeyId)
{
	const int32 At = Carried.IndexOfByPredicate([KeyId](const FCarriedItem& One) { return KeyId != NAME_None && One.KeyId == KeyId; });
	if (At == INDEX_NONE)
	{
		return;
	}
	if (AActor* Key = Carried[At].Item)
	{
		Key->Destroy();
	}
	Carried.RemoveAt(At);
	++CarriedRevision;
	InventoryIndex = FMath::Clamp(InventoryIndex, 0, FMath::Max(Carried.Num() - 1, 0));
	TakenTime = 0.f;
}

void ADetectiveCharacter::OpenInventory()
{
	if (bInScene || bInventoryOpen || bWaking || IsExamining() || IsCodeEntryOpen() || ExploreMode::IsActive())
	{
		return;
	}
	bInventoryOpen = true;
	GetCharacterMovement()->StopMovementImmediately();
	HoldCarried();
}

void ADetectiveCharacter::CloseInventory()
{
	if (bInventoryOpen)
	{
		PutAwayCarried();
		bInventoryOpen = false;
	}
}

void ADetectiveCharacter::StepInventory(int32 Steps)
{
	if (bInventoryOpen && Carried.Num() > 1)
	{
		PutAwayCarried();
		InventoryIndex = ((InventoryIndex + Steps) % Carried.Num() + Carried.Num()) % Carried.Num();
		HoldCarried();
	}
}

void ADetectiveCharacter::HoldCarried()
{
	AActor* Item = Carried.IsValidIndex(InventoryIndex) ? Carried[InventoryIndex].Item.Get() : nullptr;
	if (!Item)
	{
		return;
	}
	Item->SetActorHiddenInGame(false);
	BeginExamine(Item);
	// Face on, whatever way it was lying: its top (+Z) to the eye, its +Y up, tipped a little so the
	// light runs over it. Already in the hand: it does not come from anywhere.
	FQuat FaceOn = FRotationMatrix::MakeFromZY(-FVector::ForwardVector, FVector::UpVector).ToQuat();
	if (Carried[InventoryIndex].KeyId == HouseKeys::MusicBox)
	{
		// Hung by its bow, so that the note engraved on it stands upright.
		FaceOn = FQuat(FVector::ForwardVector, HALF_PI) * FaceOn;
	}
	ExamineSpin = FRotator(-8.f, 10.f, 0.f).Quaternion() * FaceOn;
	ExamineLift = 1.f;
}

void ADetectiveCharacter::PutAwayCarried()
{
	if (AActor* Item = ExamineItem.Get())
	{
		FinishPutBack();
		Item->SetActorHiddenInGame(true);
	}
}

void ADetectiveCharacter::ShowInventoryForShot(int32 Index, bool bBack)
{
	TArray<AActor*> Found;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const IExaminableInterface* Examinable = Cast<IExaminableInterface>(*It);
		if (Examinable && Examinable->IsTakeable() && !It->IsHidden())
		{
			Found.Add(*It);
		}
	}
	for (AActor* Item : Found)
	{
		Carry(Item);
	}
	InventoryIndex = FMath::Clamp(Index, 0, FMath::Max(Carried.Num() - 1, 0));
	OpenInventory();
	if (bBack)
	{
		ExamineSpin = FRotator(0.f, 180.f, 0.f).Quaternion() * ExamineSpin;
	}
}

void ADetectiveCharacter::EndExamine(bool bTake)
{
	// Looked at, taken or put back: what looking at it gives (the case file).
	if (const IExaminableInterface* Examinable = Cast<IExaminableInterface>(ExamineItem.Get()))
	{
		if (Examinable->GetKeyOnExamine() != NAME_None)
		{
			AddKey(Examinable->GetKeyOnExamine());
		}
	}
	bExamineReturning = true;
	bExamineTaking = bTake;
	AHouseSoundActor::PlayHeld(this, bTake ? TEXT("item_lift") : TEXT("item_put"), bTake ? 1.5f : 0.9f);
	if (const IExaminableInterface* Taken = bTake ? Cast<IExaminableInterface>(ExamineItem.Get()) : nullptr)
	{
		// The line about the inventory comes the moment E is pressed, not once it is out of sight.
		TakenName = Taken->GetItemName();
		TakenTime = 5.f;
	}
	// Taken: from where it is held, not from where it lay. Put back: from where it lay.
	if (!bTake)
	{
		if (const USceneComponent* Parent = ExamineHomeParent.Get())
		{
			ExamineFrom = ExamineHomeRelative * Parent->GetComponentTransform();
		}
	}
}

void ADetectiveCharacter::UpdateClockGlance(float DeltaTime)
{
	if (bWaking || bInventoryOpen || IsCodeEntryOpen() || !FirstPersonCamera)
	{
		ClockInView.Reset();
		ClockGaze = 0.f;
		return;
	}

	// Near enough to read the hands, from in front rather than edge-on, and looked at: the eye's
	// line within a few degrees of the dial (more for a dial close and large in the frame).
	constexpr float ReadRange = 420.f;
	constexpr float MinFacing = 0.35f;
	constexpr float GazeSeconds = 0.6f;
	const FVector Eye = FirstPersonCamera->GetComponentLocation();
	const FVector Look = FirstPersonCamera->GetForwardVector();
	UStoppedClockComponent* Best = nullptr;
	float BestAngle = TNumericLimits<float>::Max();
	float BestDistance = 0.f;
	for (const TWeakObjectPtr<UStoppedClockComponent>& Weak : UStoppedClockComponent::All())
	{
		UStoppedClockComponent* Clock = Weak.Get();
		if (!Clock || ClocksRead.Contains(Weak))
		{
			continue;
		}
		const FVector ToDial = Clock->GetComponentLocation() - Eye;
		const float Distance = ToDial.Size();
		if (Distance > ReadRange || Distance < 1.f)
		{
			continue;
		}
		const FVector Dir = ToDial / Distance;
		if (FVector::DotProduct(Clock->GetForwardVector(), -Dir) < MinFacing)
		{
			continue;
		}
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Look, Dir), -1.f, 1.f)));
		const float Allowance = FMath::Max(7.f, FMath::RadiansToDegrees(FMath::Atan(Clock->GetWorldRadius() / Distance)) + 3.f);
		if (Angle <= Allowance && Angle < BestAngle)
		{
			Best = Clock;
			BestAngle = Angle;
			BestDistance = Distance;
		}
	}

	if (Best != ClockInView.Get())
	{
		ClockInView = Best;
		ClockGaze = 0.f;
	}
	if (!Best)
	{
		return;
	}

	// Nothing between the eye and the dial: anything hit short of the clock's own face hides it,
	// unless it is the clock itself (its bezel or crystal).
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ClockGlance), true, this);
	const FVector Dial = Best->GetComponentLocation() + Best->GetForwardVector() * 1.f;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Dial, ECC_Visibility, Params)
		&& Hit.GetComponent() != Best->GetAttachParent()
		&& Hit.Distance < BestDistance - Best->GetWorldRadius() - 15.f)
	{
		ClockGaze = 0.f;
		return;
	}

	ClockGaze += DeltaTime;
	if (ClockGaze < GazeSeconds)
	{
		return;
	}
	ClocksRead.Add(Best);
	ClockInView.Reset();
	ClockGaze = 0.f;
	const int32 Read = ClocksRead.Num();
	UE_LOG(LogTemp, Log, TEXT("Clock read (%d): %s"), Read, *GetNameSafe(Best->GetOwner()));
	if (Read == 1)
	{
		Think(DetectiveThoughts::ClockFirst);
	}
	else if (Read == 2)
	{
		Think(DetectiveThoughts::ClockSecond);
	}
	else
	{
		Think(DetectiveThoughts::ClockEvery, /*bEvenIfHad*/ true);
	}
}

void ADetectiveCharacter::UpdatePickupOutlines(float DeltaTime)
{
	OutlineClock -= DeltaTime;
	if (OutlineClock > 0.f)
	{
		return;
	}
	OutlineClock = 0.1f;

	// The list of things that can be picked up, gathered again now and then (rooms are built once,
	// and a taken thing is destroyed, which the weak pointers notice).
	OutlineScan -= 0.1f;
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

	// Lined while within reach and not in his hand. Once E is on one of them, that one alone: with
	// several side by side he sees which he will get.
	const AActor* Chosen = InteractionComponent ? InteractionComponent->GetFocused() : nullptr;
	if (Chosen && !Chosen->Implements<UExaminableInterface>())
	{
		Chosen = nullptr;
	}
	const FVector Eye = FirstPersonCamera->GetComponentLocation();
	const float Reach = InteractionComponent ? InteractionComponent->TraceDistance : 320.f;
	for (const TWeakObjectPtr<AActor>& Weak : Pickables)
	{
		AActor* Item = Weak.Get();
		if (!Item)
		{
			continue;
		}
		const bool bShow = Item != ExamineItem.Get() && (!Chosen || Item == Chosen) && FVector::DistSquared(Item->GetActorLocation(), Eye) < FMath::Square(Reach);
		TInlineComponentArray<UPrimitiveComponent*> Parts(Item);
		for (UPrimitiveComponent* Part : Parts)
		{
			if (Part && !Part->bHiddenInGame && Part->bRenderCustomDepth != bShow)
			{
				Part->SetRenderCustomDepth(bShow);
				if (UMeshComponent* Visible = bShow ? Cast<UMeshComponent>(Part) : nullptr)
				{
					// Within reach he may lift it any moment, and it has to be sharp when he does: the
					// streamer goes by the size of it on the wall, and the calendar came up as a blur.
					Visible->SetTextureForceResidentFlag(true);
				}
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
		// Its own lighting back, for the next time it is held up; then out of sight.
		for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, FLightingChannels>& Saved : ExamineSavedChannels)
		{
			if (UPrimitiveComponent* Part = Saved.Key.Get())
			{
				Part->SetLightingChannels(Saved.Value.bChannel0, Saved.Value.bChannel1, Saved.Value.bChannel2);
			}
		}
		ExamineSavedChannels.Reset();
		RemoveExamineBacks();
		ExamineHomeParent = nullptr;
		ExamineItem = nullptr;
		Carry(Item);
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
	// A big sheet is held further off, away from the lights: they make up for it (inverse square).
	const float Further = FMath::Clamp(FMath::Square(Distance / 45.f), 1.f, 2.6f);
	ExamineLight->SetIntensity(ExamineCandelas * Eased * Further);
	ExamineFill->SetVisibility(true);
	ExamineFill->SetIntensity(ExamineFillCandelas * Eased * Further);
}

FText ADetectiveCharacter::GetExaminePrompt() const
{
	const IExaminableInterface* Examinable = Cast<const IExaminableInterface>(ExamineItem.Get());
	if (!Examinable || bExamineReturning)
	{
		return bExamineTaking ? GetTakenLine() : FText::GetEmpty();
	}
	if (bInventoryOpen)
	{
		return FText::FromString(FString(Carried.Num() > 1 ? TEXT("[A] [D] Change item      ") : TEXT(""))
			+ (Examinable->HasWritingOnBack() ? TEXT("[Mouse] Turn over") : TEXT("[Mouse] Turn")) + TEXT("      [Wheel] Closer      [Tab] Close"));
	}
	if (Examinable->HasWritingOnBack())
	{
		return FText::FromString(Examinable->IsTakeable()
			? TEXT("[E] Take      [Mouse] Turn over      [Wheel] Closer")
			: TEXT("[E] Put back      [Mouse] Turn over      [Wheel] Closer"));
	}
	return FText::FromString(Examinable->IsTakeable()
		? TEXT("[E] Take      [Mouse] Turn      [Wheel] Closer")
		: TEXT("[E] Put back      [Mouse] Turn      [Wheel] Closer"));
}
