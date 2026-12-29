#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DetectiveCharacter.generated.h"

class UCameraComponent;
class USceneComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UDetectiveLanternComponent;
class UInteractionComponent;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

/** One thing he carries: the very actor that was picked up, hidden until the inventory shows it. */
USTRUCT()
struct FCarriedItem
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<AActor> Item;

	FText Name;
	FText Line;
	/** The key it is, or none. */
	FName KeyId;
};

/** First-person player character: the detective, lantern in hand, waking up in the locked room. */
UCLASS()
class ADetectiveCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ADetectiveCharacter();

	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;

	/** Set once the room key has been picked up; the door checks this. Same as HasKey(TEXT("RoomKey")). */
	UPROPERTY(BlueprintReadOnly, Category = "Investigation")
	bool bHasRoomKey = false;

	/** Keys are carried unseen: no inventory screen, only whether he has one. */
	bool HasKey(FName KeyId) const;
	void AddKey(FName KeyId);

	/**
	 * Lifts Item (an IExaminableInterface actor) up in front of the camera: the mouse turns it, the
	 * wheel brings it closer, E puts it back where it was, or keeps it if it is takeable (a key, a
	 * loose print). One key for all of it, the user's call. He does not walk while he holds it.
	 */
	void BeginExamine(AActor* Item);
	bool IsExamining() const { return ExamineItem.IsValid(); }
	/** The control line while something is held; empty otherwise. */
	FText GetExaminePrompt() const;
	/** A standing hint when nothing else is prompted (the lantern's L, until it has been lit once). */
	FText GetHintPrompt() const;

	/**
	 * The opening: he comes to on the floor under the hanged man, looking up at him, the eyes open
	 * in a few blinks, and then he gets up, to an elbow and then to his feet, and the lantern comes
	 * up into the frame with the hand. No input until he stands. The pawn is already where he will
	 * stand; only the camera lies on the floor. StartAt starts the sequence that far in, bHold
	 * stops it there (-RoomShotWake, for stills of it).
	 */
	void BeginWakeUp(float StartAt = 0.f, bool bHold = false);
	bool IsWakingUp() const { return bWaking; }

	/** The finale has him: no input, no prompts. For good; the level is loaded again after it. */
	void HoldForScene() { bInScene = true; }
	bool IsInScene() const { return bInScene; }
	/** HoldForScene, and he is only the camera (AFinaleSceneActor): he does not walk or collide, his hand is hidden, and the lantern is the scene's to place. */
	void BeginScene();
	/** The eye, the way it looks, and the lens. */
	void PoseForScene(const FVector& Eye, const FRotator& Look, float Fov);
	/** The mouse turns the camera though the scene holds everything else (-FinaleDirector). */
	bool bSceneLook = false;
	/** The lantern in a scene: its flame and lights without the one at the eye, burning at Candelas. */
	void SetSceneLanternLit(bool bLit, float Candelas);
	/** For the trailer's camera (ATrailerCameraActor): the hand and the lantern in frame or not, burning or gone out. */
	void HoldLanternForFilm(bool bHeld, bool bLit);
	/** How much of its light it gives, 0 to 1. */
	void SetLanternLevel(float Level);
	UStaticMeshComponent* GetLanternMesh() const { return LanternMesh; }
	/** The light it throws into the room: hidden while it is out. */
	const UPointLightComponent* GetLanternLight() const { return LanternLight; }

	/**
	 * Sets the lantern down, gone out, on the edge of the bed (AMasterBedroomActor::LanternRestSpot),
	 * hides the hand and leaves an ALanternPickupActor there for E. The waking does it.
	 */
	void PutLanternDown();
	/** Takes the lantern back into the hand; the arm comes up into the frame with it. */
	void PickUpLantern();
	bool IsCarryingLantern() const { return bCarryingLantern; }
	bool IsLanternLit() const { return bCarryingLantern && bLanternLit; }
	/** The lantern, if it is burning, goes out by itself and catches again after Seconds. */
	void BlinkLantern(float Seconds);
	/** It goes out and stays out until he lights it (L), and the hint says so again. */
	void PutOutLantern();

	/**
	 * The inventory (Tab, 12-23): the keys and photographs he has taken. The
	 * chosen one is held up in front of the eye as when it was found (the mouse turns it, the wheel
	 * brings it closer); A/D or the arrows choose another; Tab or Esc closes it. He does not move or
	 * look while it is open. SInventory draws the names.
	 */
	const TArray<FCarriedItem>& GetCarried() const { return Carried; }
	/** Goes up whenever what he carries changes. */
	int32 GetCarriedRevision() const { return CarriedRevision; }
	int32 GetInventoryIndex() const { return InventoryIndex; }
	bool IsInventoryOpen() const { return bInventoryOpen; }
	void OpenInventory();
	void CloseInventory();
	/** The next one (or the one before), round and round. */
	void StepInventory(int32 Steps);
	/** Puts Item, just taken, among what he carries: hidden, and shown by the inventory. */
	void Carry(AActor* Item);
	/** Its lock is open: the key stays in it and leaves the inventory. HasKey stays true. */
	void UseUpKey(FName KeyId);
	/** For stills (-RoomShotInventory=<n>): takes everything that can be taken and opens on the nth, turned over if bBack. */
	void ShowInventoryForShot(int32 Index, bool bBack);

	/** Lily's face over the whole screen for Seconds (AHorrorDirectorActor; ARoomHUD draws it). */
	void ShowScareFace(float Seconds);
	bool IsScareFaceShown() const;
	/** Seconds since it came up. */
	float GetScareFaceAge() const;
	/** The name of the thing just taken and the key that shows it, for a few seconds; empty otherwise. */
	FText GetTakenLine() const;

	/**
	 * The code screen (SCodeEntry): Target is an ICodeEntryInterface actor (a code lock, later the
	 * TV's remote). The wheel, W/S or dragging the mouse up and down turns the dial picked; A/D or
	 * dragging across picks it; E tries the code; Tab or Esc steps back. He does not move or look
	 * while it is open. A right code closes it; a wrong one shakes the dials and leaves it open.
	 */
	void BeginCodeEntry(AActor* Target);
	bool IsCodeEntryOpen() const { return CodeTarget.IsValid(); }
	/** What the code screen is open on (a code lock, the television's remote), or null. */
	AActor* GetCodeEntryTarget() const { return CodeTarget.Get(); }
	const TArray<int32>& GetCodeEntryDigits() const { return CodeDigits; }
	int32 GetCodeEntrySlot() const { return CodeSlot; }
	/** 1 the moment a wrong code is tried, falling to 0: the dials shake with it. */
	float GetCodeEntryShake() const { return CodeShake; }
	/** The control line while the code screen is open. */
	FText GetCodeEntryPrompt() const;
	/** Opens the code screen on the code lock (or remote) nearest the eye: for stills of it (-RoomShotCode). */
	void OpenNearestCodeEntry(bool bAndTry = false);

	/**
	 * The code screen on an electronic keypad (ICodeEntryInterface::IsKeypad, the study door): the
	 * digits are typed (number keys, or the key picked with the mouse/WASD and pressed with the left
	 * button), Backspace erases, E or Enter tries. SCodeKeypad draws it instead of the wheels.
	 */
	bool IsKeypadOpen() const { return IsCodeEntryOpen() && bCodeKeypad; }
	/** The key the mouse/WASD has picked: 0-8 are 1-9, 9 erase, 10 is 0, 11 enter. */
	int32 GetKeypadPick() const { return KeypadPick; }
	/** The key last pressed and how lit it still is (1 when pressed, falling to 0). */
	int32 GetKeypadLastKey() const { return KeypadLastKey; }
	float GetKeypadPressGlow() const { return KeypadPressGlow; }
	/** 1 the moment the right code is entered, falling to 0, when the screen closes. */
	float GetCodeEntryAccept() const { return CodeAccept; }
	/** The keypad's keys in screen order (3 across, 4 down). */
	static constexpr int32 KeypadKeys = 12;
	static constexpr int32 KeypadEraseKey = 9;
	static constexpr int32 KeypadEnterKey = 11;

	/**
	 * The detective thinks a line (DetectiveThoughts), once ever per thought: shown on screen, and
	 * spoken once the line has a recording. Nothing happens for NAME_None or a thought already had,
	 * unless bEvenIfHad (the clocks' third line comes back on every clock after the third).
	 */
	void Think(FName ThoughtId, bool bEvenIfHad = false);
	/** The thought on screen now, or empty; and how visible it is (fades in and out). */
	FText GetThoughtLine() const;
	float GetThoughtOpacity() const;

private:
	void HandleMove(const FInputActionValue& Value);
	void HandleLook(const FInputActionValue& Value);
	void HandleInteract(const FInputActionValue& Value);
	void HandleZoom(const FInputActionValue& Value);
	void HandleCrouch(const FInputActionValue& Value);
	/** The key let go: up again, if Options has him crouch only while it is held. */
	void HandleCrouchEnd(const FInputActionValue& Value);
	/** L: puts the lantern out or lights it again (the flame and both of its lights). */
	void HandleToggleLantern(const FInputActionValue& Value);
	void SetLanternLit(bool bLit);
	void HandleInventory(const FInputActionValue& Value);
	void HandlePrev(const FInputActionValue& Value);
	void HandleNext(const FInputActionValue& Value);
	void HandleCodeUp(const FInputActionValue& Value);
	void HandleCodeDown(const FInputActionValue& Value);
	void HandleCancel(const FInputActionValue& Value);
	void HandleKeypadErase(const FInputActionValue& Value);
	void HandleKeypadPress(const FInputActionValue& Value);
	void HandleKeypadEnter(const FInputActionValue& Value);
	/** Presses a keypad key (see GetKeypadPick for the numbering). */
	void PressKeypadKey(int32 Key);
	/** Steps the picked dial by Steps (wrapping 0-9), or picks another dial by Slots. */
	void TurnCodeDial(int32 Steps);
	void PickCodeDial(int32 Slots);
	void TryCode();
	void EndCodeEntry();
	/** Whatever stops him moving and looking: waking, the inventory, the code screen. */
	bool IsInputHeld() const { return bInScene || bWaking || bInventoryOpen || IsCodeEntryOpen(); }
	void UpdateCrouchCamera(float DeltaTime);
	void UpdateWakeUp(float DeltaTime);
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	/** Moves the held thing towards (or back from) its place in front of the eye. */
	void UpdateExamine(float DeltaTime);
	/** Starts the thing back to where it came from, or keeps it. */
	void EndExamine(bool bTake);
	/** Attaches it back where it was found, restores its lighting, and lets him walk again. */
	void FinishPutBack();

	void BuildInputActions();

	/** The coat sleeve, cuff and hand that carry the lantern, built from primitives under the rig. */
	void BuildLanternArm();

	/** Stride bob and turn lag on the whole arm, so the lamp has weight rather than being welded to the camera. */
	void UpdateLanternSway(float DeltaTime);

	/** The lantern hangs from the fist on its bail and swings as a pendulum when he moves or turns. */
	void UpdateLanternSwing(float DeltaTime);

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	/**
	 * Everything carried in the left hand hangs off this: the lantern, the hand, the sleeve. It
	 * exists so the sway is applied once, to the whole arm, instead of having to be kept in sync
	 * across half a dozen parts.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Lantern")
	TObjectPtr<USceneComponent> LanternRig;

	/**
	 * The lantern itself (Tools/make_lantern.py). Its origin is the top of its bail, which is where
	 * the fist closes on it, so it sits at the hand's grip point and hangs below it.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Lantern")
	TObjectPtr<UStaticMeshComponent> LanternMesh;

	/** His left forearm and hand (Tools/make_detective_hand.py), its origin at the same grip point. */
	UPROPERTY(VisibleAnywhere, Category = "Lantern")
	TObjectPtr<UStaticMeshComponent> HandMesh;

	/** The candle flame inside the globe, its origin at the wick. Guttered by LanternController. */
	UPROPERTY(VisibleAnywhere, Category = "Lantern")
	TObjectPtr<UStaticMeshComponent> FlameMesh;

	UPROPERTY(VisibleAnywhere, Category = "Lantern")
	TObjectPtr<UPointLightComponent> LanternLight;

	/**
	 * The flame's light on the lantern itself and on the hand that holds it, which are on lighting
	 * channel 2 and out of LanternLight's reach. A candle a hand's height under the fist, at the
	 * candelas that light a room, burns the fist, the wax and the globe to white (inverse square):
	 * this one is the same flame at a few candelas, so they read the way the reference has them.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Lantern")
	TObjectPtr<UPointLightComponent> LanternNearLight;

	/**
	 * A little of the lantern's light from where the eye is. LanternLight hangs low and to the left, so
	 * anything he walks up to stands between it and what is on or behind it, and all of that is in one
	 * hard black shadow. Shadowless, on the room's channel only, reaching about two metres and burning
	 * only while the lantern does: up close there is always something to see, far off nothing changes.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Lantern")
	TObjectPtr<UPointLightComponent> EyeFillLight;

	UPROPERTY(VisibleAnywhere, Category = "Lantern")
	TObjectPtr<UDetectiveLanternComponent> LanternController;

	/**
	 * The lantern's light on a thing held up to the eye: the lantern lifted beside the face, above
	 * and to the left. Channel 2 only (the held thing is moved to it), off unless something is held.
	 * The near light under the fist reaches it only from below and behind, which left it black.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Interaction")
	TObjectPtr<UPointLightComponent> ExamineLight;

	/** The softer light from the right on a held thing, channel 1 like ExamineLight. */
	UPROPERTY(VisibleAnywhere, Category = "Interaction")
	TObjectPtr<UPointLightComponent> ExamineFill;

	UPROPERTY(VisibleAnywhere, Category = "Interaction")
	TObjectPtr<UInteractionComponent> InteractionComponent;

	// Built at runtime in the constructor rather than as Content Browser Data Assets —
	// keeps input code-first, matching this project's no-editor-GUI workflow.
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ZoomAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ToggleLanternAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InventoryAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PrevAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CodeUpAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CodeDownAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CancelAction;

	/** The keypad's digit keys, one action per digit (0-9; the row and the number pad). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> KeypadDigitActions;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> KeypadEraseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> KeypadPressAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> KeypadEnterAction;

	// The code screen.
	TWeakObjectPtr<AActor> CodeTarget;
	TArray<int32> CodeDigits;
	int32 CodeSlot = 0;
	float CodeShake = 0.f;
	bool bCodeKeypad = false;
	int32 KeypadPick = 4;
	int32 KeypadLastKey = -1;
	float KeypadPressGlow = 0.f;
	float CodeAccept = 0.f;
	/** Mouse travel gathered towards the next dial step (X picks, Y turns). */
	FVector2D CodeMouse = FVector2D::ZeroVector;

	// Thoughts.
	TSet<FName> ThoughtsHad;
	FText ThoughtText;
	float ThoughtTime = 0.f;
	float ThoughtLength = 0.f;

	UPROPERTY(Transient)
	TArray<FCarriedItem> Carried;
	int32 CarriedRevision = 0;
	bool bInventoryOpen = false;
	int32 InventoryIndex = 0;
	/** The name of the thing just taken, shown with [Tab] for a few seconds. */
	FText TakenName;
	float TakenTime = 0.f;
	/** Holds the chosen thing up; puts the one held away. */
	void HoldCarried();
	void PutAwayCarried();

	bool bLanternLit = true;
	FTimerHandle LanternBlinkTimer;
	/** World times the face came up and goes away at. */
	double ScareFaceStart = -1.0;
	double ScareFaceEnd = -1.0;
	/** Lit at least once since he woke: the L hint is shown until then. */
	bool bLanternEverLit = true;

	bool bInScene = false;
	bool bWaking = false;
	bool bWakeHold = false;
	float WakeTime = 0.f;
	/** The yaw he faces while he gets up: the control yaw when the sequence began. */
	float WakeYaw = 0.f;
	/** How far below its place the lantern rig is held (cm): eased out after he picks it up. */
	float WakeRigDrop = 0.f;
	bool bCarryingLantern = true;
	/** The waking has begun and the lantern is still to be set down (on its first frame, once the floor exists). */
	bool bLanternToFloor = false;

	TSet<FName> HeldKeys;

	// Examine state. The held actor is detached from wherever it lay and placed every frame in the
	// camera's frame; HomeParent/HomeRelative put it back exactly.
	TWeakObjectPtr<AActor> ExamineItem;
	TWeakObjectPtr<USceneComponent> ExamineHomeParent;
	FTransform ExamineHomeRelative;
	/** Where it was in the world when it was picked up, for the lift (a parent may be gone or moved; this is only the start). */
	FTransform ExamineFrom;
	/** The middle of its visible bounds in its own frame, and their radius: what is centred and how far off it is held. */
	FVector ExamineCentre = FVector::ZeroVector;
	float ExamineDistance = 30.f;
	float ExamineRadius = 10.f;
	float ExamineZoom = 1.f;
	/** Its turn in the camera's frame. */
	FQuat ExamineSpin = FQuat::Identity;
	/** 0 where it lay, 1 held in front of the eye. */
	float ExamineLift = 0.f;
	bool bExamineReturning = false;
	bool bExamineTaking = false;
	TArray<TPair<TWeakObjectPtr<UPrimitiveComponent>, FLightingChannels>> ExamineSavedChannels;
	/** The backs given to flat paper while it is held (BeginExamine). */
	TArray<TWeakObjectPtr<UStaticMeshComponent>> ExamineBacks;
	void RemoveExamineBacks();

	/** Things that can be picked up within reach are drawn into custom depth, which M_PickupOutline lines. */
	void UpdatePickupOutlines(float DeltaTime);
	TArray<TWeakObjectPtr<AActor>> Pickables;
	float OutlineClock = 0.f;

	/** A stopped clock looked at squarely for a moment brings a thought (StoppedClockComponent.h). */
	void UpdateClockGlance(float DeltaTime);
	/** The clocks he has read, each once. */
	TSet<TWeakObjectPtr<class UStoppedClockComponent>> ClocksRead;
	TWeakObjectPtr<class UStoppedClockComponent> ClockInView;
	float ClockGaze = 0.f;
	float OutlineScan = 1.f;

	UPROPERTY(VisibleAnywhere, Category = "Interaction")
	TObjectPtr<class UPostProcessComponent> OutlinePost;

	// Sway state. SwayLag is in centimetres of trailing offset, not an angle: the arm is heavy and
	// gets left behind by a fast turn, then swings back.
	float SwayPhase = 0.f;
	FVector SwayLag = FVector::ZeroVector;
	float PreviousControlYaw = 0.f;
	float PreviousControlPitch = 0.f;

	/** False until the turn-lag has seeded itself from a real control rotation. See UpdateLanternSway. */
	bool bSwayPrimed = false;

	// Swing state: how far the lantern's foot hangs off plumb (radians, world X and Y), and how fast.
	FVector2D SwingTilt = FVector2D::ZeroVector;
	FVector2D SwingRate = FVector2D::ZeroVector;
	FVector PreviousGrip = FVector::ZeroVector;
	FVector PreviousGripVelocity = FVector::ZeroVector;
	bool bSwingPrimed = false;

public:
	/** The camera over the capsule's centre (cm), standing and crouched alike. */
	static constexpr float EyeHeight = 74.f;
	/** The capsule's half height crouched (90 standing): the eye drops about 40cm. */
	static constexpr float CrouchedHalfHeight = 50.f;
	/** The eye over the boards while he lies there (cm); standing it is about 164. */
	static constexpr float WakeLyingEye = 28.f;
	/** How long the waking takes, from black to standing (s). */
	static constexpr float WakeDuration = 12.3f;
	/** What he thinks as his eyes open, and once he is getting to his feet before the hanged man. */
	static constexpr float WakeWhereAt = 3.0f;
	static constexpr float WakeWhatAt = 10.6f;
	/** Where the fist holds the bail, in the camera's frame (cm): forward, right, up. Low in the
	 *  frame's left third and far enough out to stay small (was 58, -20, -6: it filled the left half). */
	static constexpr float GripForward = 70.f;
	static constexpr float GripRight = -31.f;
	static constexpr float GripUp = -15.f;
	/** The hand's turn about the vertical: the bail's wire runs forward and a little left, the forearm back off the frame's lower-left corner. */
	static constexpr float HandYaw = -45.f;
	/** How the lantern is turned where it stands on the bed, off the bedroom's own yaw. */
	static constexpr float LanternBedYaw = 205.f;
	/** The wick's top under the bail's top: make_lantern.py, FLAME_ROOT (BAIL_TOP - WICK_TOP). */
	static constexpr float LanternFlameRoot = 24.7f;
	/** Bail top to the lantern's middle of mass, for the swing: about the middle of the globe. */
	static constexpr float LanternSwingLength = 22.f;
	/** LanternNearLight: candelas at an even burn, and how far it reaches (past the fist, short of anything else). */
	static constexpr float LanternNearCandelas = 6.f;
	static constexpr float LanternNearRadius = 45.f;
	/** EyeFillLight: how bright at an even burn (-EyeFill=<value> tries another), where it is down to
	 *  nothing (cm), and how it fades on the way there. Not inverse square: that burned what was at the
	 *  lens and still left a shadow a metre and a half off black. The value is lux at the eye; for
	 *  scale, the lantern puts about 180 on a wall 1.2 m from its flame. */
	static constexpr float EyeFillBrightness = 70.f;
	static constexpr float EyeFillRadius = 260.f;
	static constexpr float EyeFillFalloff = 1.5f;
	/** ExamineLight's candelas when fully lifted. */
	static constexpr float ExamineCandelas = 40.f;
	/** ExamineFill's candelas when fully lifted. */
	static constexpr float ExamineFillCandelas = 14.f;
	/** Seconds to lift a thing to the eye or set it down. */
	static constexpr float ExamineLiftTime = 0.35f;
};
