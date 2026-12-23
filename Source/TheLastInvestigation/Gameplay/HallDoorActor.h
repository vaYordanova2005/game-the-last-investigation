#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "HallDoorActor.generated.h"

class FRoomBuilder;
class UMaterialInterface;

class UStaticMeshComponent;
class USceneComponent;

/** How one of the corridor's doors is left, handed over by the corridor that spawns it. */
struct FHallDoorSetup
{
	float Width = 100.f;
	float Height = 212.f;
	/** Degrees the leaf already stands open into its room. Zero is shut. */
	float AjarYaw = 0.f;
	/**
	 * How far the leaf swings when pushed. Zero — or anything short of AjarYaw — and it never
	 * gives: it knocks against whatever is holding it and settles back, as every door upstairs does.
	 */
	float OpenYaw = 0.f;
	/**
	 * Held shut by a lock until Unlock() (the darkroom's padlock, ACodeLockActor): it rattles when
	 * pushed and says nothing, and opens to OpenYaw like any other once it is unlocked.
	 */
	bool bLocked = false;
	/**
	 * Locked until the detective holds this key (ADetectiveCharacter::HasKey): the cellar door, the
	 * study's. Tried without it, it rattles and says nothing; with it, E unlocks it and swings it open.
	 */
	FName RequiredKey = NAME_None;
	/** Seed for the rot, splits and fittings, so every door on the landing is a different door. */
	int32 Seed = 1;
	/** Multiplies the wood tint: some doors kept more of their finish than others. */
	FLinearColor WoodTint = FLinearColor(0.255f, 0.279f, 0.295f);
	/** Four panels or six. Two patterns on one landing is what a house that grew over time has. */
	bool bSixPanel = false;
	/** A fist-sized hole rotted through the bottom panel. */
	bool bRotHole = false;
	/**
	 * A cellar door: ledged oak boards instead of panels, three iron straps across both faces
	 * studded with nails, strap hinges, and a ring pull on a lock plate instead of a knob.
	 */
	bool bIronBound = false;
	/**
	 * A leaf generated in Blender instead of the joinery built here (the study's black door): the
	 * model's origin on the hinge, the leaf along +Y, its corridor face to +X, as this actor's. Its
	 * slots are dressed by name from LeafSlots; Width and Height still size the collision.
	 */
	const TCHAR* LeafModel = nullptr;
	TArray<TPair<FName, UMaterialInterface*>> LeafSlots;
};

/**
 * A bedroom door on the upstairs corridor, and the side doors off the entrance hall. Upstairs none
 * of them open: the locked ones are locked, and the ones standing ajar will not go any further,
 * because the corridor is a place to be walked down, not a set of rooms. What is behind an ajar
 * door is a black gap a hand wide, which is worth more than any room that could be built behind it.
 * A door with an OpenYaw is the exception, and has a room behind it.
 *
 * Convention: the actor's local +X is the corridor side of the leaf. The leaf is built out along
 * local +Y from the hinge, and a positive swing turns it away from the corridor, into its room.
 */
UCLASS()
class AHallDoorActor : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	AHallDoorActor();

	/** Must be called before BeginPlay, i.e. on a deferred spawn. */
	void Configure(const FHallDoorSetup& InSetup);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void Interact(AActor* Interactor) override;
	virtual FText GetInteractPrompt(const AActor* Interactor) const override;

	/** Lets a locked door open: E then swings it to OpenYaw. */
	void Unlock();
	/** Swings an open leaf shut in a fifth of a second. It is not locked: E opens it again. */
	void Slam();
	/** Pushed all the way open. */
	bool IsOpen() const { return bOpened && SwingTime < 0.f && SlamTime < 0.f; }
	FName GetRequiredKey() const { return Setup.RequiredKey; }
	/** The knock of a locked door tried. */
	void RattleAgainstLock();
	/** What turns with the leaf: anything fixed to it (a hasp) is attached here. */
	USceneComponent* GetSwing() const { return Swing; }
	/** The leaf's half thickness: its corridor face is at local X = +LeafHalf. */
	static constexpr float LeafHalf = 2.25f;

private:
	/** Whether Interactor carries this door's RequiredKey. */
	bool HoldsKey(const AActor* Interactor) const;
	void BuildLeaf();
	/** Where the handle is now, for what is heard of it. */
	FVector HandleSpot() const;
	/** The house doors' joinery: stiles, rails, and four or six fields, on both faces. */
	void BuildPanels(FRoomBuilder& Build, UMaterialInterface* FrameMat, UMaterialInterface* PanelMat);
	/** The cellar door's: boards, ledges and a brace, iron straps and a ring pull (bIronBound). */
	void BuildIronBound(FRoomBuilder& Build, UMaterialInterface* WoodMat, UMaterialInterface* FrameMat, UMaterialInterface* RustMat);

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<USceneComponent> HingeRoot;

	/** What turns. Never the root — see ADoorActor::Swing for why. */
	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<USceneComponent> Swing;

	FHallDoorSetup Setup;
	FRandomStream Random;

	/** A tried door gives a little and settles back: the only answer most of these doors give. */
	float RattleTime = -1.f;

	/** Seconds into the swing open, or negative when the leaf is not moving. */
	float SwingTime = -1.f;
	bool bOpened = false;
	/** Seconds into a slam, or negative; and the yaw it began at. */
	float SlamTime = -1.f;
	float SlamFrom = 0.f;
};
