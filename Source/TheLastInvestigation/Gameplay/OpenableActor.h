#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "OpenableActor.generated.h"

class USceneComponent;
class UBoxComponent;

UENUM()
enum class EOpenMotion : uint8
{
	/** A door or a lid: the leaf turns about the actor's origin (its hinge) by OpenAmount degrees of yaw. */
	Swing,
	/** A drawer: the leaf slides out along the actor's local +Y by OpenAmount centimetres. */
	Slide,
	/**
	 * A lid: the leaf turns about the actor's local X (its hinge line) by OpenAmount degrees, lifting
	 * its +Y edge. A lid is authored hinge along X, the lid reaching out along +Y from it.
	 */
	Lift,
};

/**
 * A drawer, a cupboard door, a lid: a leaf that opens and shuts on E, optionally locked until the
 * detective holds a named key. The room that owns it builds the leaf's meshes and whatever is
 * inside under GetLeaf(), so they move with it; things put inside it (clues, keys) are attached to
 * the leaf too.
 *
 * Configure before FinishSpawning (deferred spawn), like the rooms' own actors.
 */
UCLASS()
class AOpenableActor : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	AOpenableActor();

	struct FSetup
	{
		EOpenMotion Motion = EOpenMotion::Slide;
		/** Degrees of yaw (Swing; negative opens the other way) or centimetres (Slide). */
		float OpenAmount = 28.f;
		/** Seconds for a full open or close. */
		float Duration = 0.55f;
		/** 0 shut, 1 fully open: where it stands when the game starts. Above 0 counts as open. */
		float StartOpen = 0.f;
		/** NAME_None: never locked. Otherwise locked until the detective holds this key (ADetectiveCharacter::HasKey). */
		FName RequiredKey = NAME_None;
		/** Locked until Unlock() is called: a leaf held by a code lock (ACodeLockActor) rather than a key. */
		bool bLocked = false;
		/** What the detective thinks (DetectiveThoughts) the first time he tries it locked without its key. */
		FName LockedThought = NAME_None;
		/** What the interaction trace finds, in the leaf's frame: the front of a drawer, the face of a door. */
		FVector HitCentre = FVector::ZeroVector;
		FVector HitExtent = FVector(10.f);
		/** The hit volume also blocks the pawn (a cupboard door the detective should not walk through). */
		bool bBlocksPawn = false;
	};

	void Configure(const FSetup& InSetup);

	/**
	 * Deferred-spawns one at World (its hinge, or a drawer's closed position, +Y the way it opens),
	 * configured, owned by Owner. The caller builds its meshes under GetLeaf().
	 */
	static AOpenableActor* SpawnAt(AActor* Owner, const FTransform& World, const FSetup& Args);

	/**
	 * A slide-out drawer whose hit volume is its front: Width x Height, the front's face FrontY
	 * along the leaf's +Y from the origin, its bottom at FrontZ0.
	 */
	static FSetup DrawerSetup(float Slide, float Width, float Height, float FrontY, float FrontZ0, float StartOpen = 0.f);

	USceneComponent* GetLeaf() const { return Leaf; }
	bool IsOpen() const { return bOpen; }
	/** True for what lies inside it: put there with AddContents, or attached to its leaf. */
	bool Holds(const AActor* Thing) const;

	/** Unlocks it and, if bOpenNow, swings it open: what a code lock does when its code is right. */
	void Unlock(bool bOpenNow);
	/** The rattle of a locked leaf tried: what a code lock does on a wrong code. */
	void RattleAgainstLock();

	/**
	 * Something lying inside (a key in a box): it cannot be found by the interaction trace while the
	 * leaf is shut, so E on the lid is never taken for E on what is under it.
	 */
	void AddContents(AActor* Inside);

	virtual void Tick(float DeltaTime) override;
	virtual void Interact(AActor* Interactor) override;
	virtual FText GetInteractPrompt(const AActor* Interactor) const override;

private:
	void ApplyAlpha();
	void UpdateContents();
	/** The slide or the creak as it sets off; the knock when it is shut comes from Tick. */
	void SoundMove();
	FVector SoundSpot() const;
	bool bMoving = false;

	TArray<TWeakObjectPtr<AActor>> Contents;

	UPROPERTY(VisibleAnywhere, Category = "Openable")
	TObjectPtr<USceneComponent> Hinge;

	/** Everything that moves: the leaf's meshes, the hit volume, whatever is inside. */
	UPROPERTY(VisibleAnywhere, Category = "Openable")
	TObjectPtr<USceneComponent> Leaf;

	UPROPERTY(VisibleAnywhere, Category = "Openable")
	TObjectPtr<UBoxComponent> HitVolume;

	FSetup Setup;
	bool bOpen = false;
	bool bLocked = false;
	/** Where the leaf is between shut (0) and open (1), and where it is going. */
	float Alpha = 0.f;
	/** A locked leaf tried: a short rattle against the lock, counted down in seconds. */
	float Rattle = 0.f;
};
