#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "CodeEntryInterface.h"
#include "CodeLockActor.generated.h"

class USceneComponent;
class UBoxComponent;

DECLARE_MULTICAST_DELEGATE(FOnCodeLockEvent);

/**
 * A lock that opens to a four-digit code: the darkroom's padlock, the study's safe. E on it opens
 * the code screen (ADetectiveCharacter::BeginCodeEntry, SCodeEntry); the first time, the detective
 * thinks its line, if it has one (DetectiveThoughts). The right code fires OnOpened and the lock
 * stops being something to press E on; a wrong one fires OnWrongCode and rattles the body.
 *
 * What it opens is the owner's business: it binds OnOpened to unlock a door or swing a leaf. What
 * it looks like is the owner's too: it builds the lock's meshes under GetBody() (what drops off a
 * padlock that has been opened) and, for a padlock on a hasp, the flap under GetHasp() (folded
 * back once the padlock is off).
 *
 * Frame: +X out of the face it is on, towards whoever stands at it; +Z up. A padlock's Body has
 * its origin where the shackle passes through the staple, the lock hanging below it.
 *
 * Configure before FinishSpawning (deferred spawn), like the rooms' own actors.
 */
UCLASS()
class ACodeLockActor : public AActor, public IInteractableInterface, public ICodeEntryInterface
{
	GENERATED_BODY()

public:
	ACodeLockActor();

	struct FSetup
	{
		/** The right code, one digit per dial. */
		TArray<int32> Code;
		/** Another way of writing it that is right as well, or none. */
		TArray<int32> CodeToo;
		/** Where the dials stand when the game starts. */
		TArray<int32> StartDigits;
		/** The detective's thought the first time he tries it (DetectiveThoughts), or none. */
		FName Thought = NAME_None;
		/** And once he has got it wrong, or tries it again: a plainer one, every time he comes back to it. */
		FName ThoughtAgain = NAME_None;
		/** The functional prompt; no other words (the 09-30 rule). */
		FText Prompt;
		/** What the interaction trace finds, in the lock's frame. */
		FVector HitCentre = FVector::ZeroVector;
		FVector HitExtent = FVector(6.f);
		/** Opened, the body comes off and falls to the floor (a padlock); otherwise it stays (a safe's dial). */
		bool bBodyDrops = false;
		/** Opened, the hasp folds back about its own origin by this much yaw (after the body has dropped). */
		float HaspFoldYaw = 0.f;
		/** An electronic keypad (the study door): typed, not turned; nothing kept between tries. */
		bool bKeypad = false;
	};

	void Configure(const FSetup& InSetup);

	static ACodeLockActor* SpawnAt(AActor* Owner, const FTransform& World, const FSetup& Args);

	USceneComponent* GetBody() const { return Body; }
	USceneComponent* GetHasp() const { return Hasp; }
	bool IsOpened() const { return bOpened; }

	/** The code is right: what the lock opens. */
	FOnCodeLockEvent OnOpened;
	/** A wrong code was tried. */
	FOnCodeLockEvent OnWrongCode;

	/** Holds on to something OnOpened will want (a material to put on), for as long as the lock is there. */
	void Keep(UObject* Thing) { Kept.Add(Thing); }

	virtual void Tick(float DeltaTime) override;

	// IInteractableInterface
	virtual void Interact(AActor* Interactor) override;
	virtual FText GetInteractPrompt(const AActor* Interactor) const override;

	// ICodeEntryInterface
	virtual int32 GetCodeLength() const override { return Setup.Code.Num(); }
	virtual bool IsKeypad() const override { return Setup.bKeypad; }
	virtual TArray<int32> GetCodeDigits() const override { return Digits; }
	virtual void SetCodeDigits(const TArray<int32>& InDigits) override;
	virtual bool SubmitCode(const TArray<int32>& InDigits, ADetectiveCharacter* By) override;

	/** Opens it as if the right code had been entered: for -OpenDoors. */
	void ForceOpen();

private:
	void Open();
	void UpdateDrop(float DeltaTime);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> Kept;

	UPROPERTY(VisibleAnywhere, Category = "Lock")
	TObjectPtr<USceneComponent> Root;

	/** The lock itself: rattles on a wrong code; on a padlock, what drops off once it is open. */
	UPROPERTY(VisibleAnywhere, Category = "Lock")
	TObjectPtr<USceneComponent> Body;

	/** A padlock's hasp flap, hinged at its origin: folds back once the padlock is off. */
	UPROPERTY(VisibleAnywhere, Category = "Lock")
	TObjectPtr<USceneComponent> Hasp;

	UPROPERTY(VisibleAnywhere, Category = "Lock")
	TObjectPtr<UBoxComponent> HitVolume;

	FSetup Setup;
	TArray<int32> Digits;
	bool bOpened = false;
	/** He has been at it before. */
	bool bTried = false;
	/** A wrong code: the body shakes against the shackle, counted down in seconds. */
	float Rattle = 0.f;

	// The padlock coming off: the shackle springs, it drops, knocks on the floor and lies there.
	float OpenTime = -1.f;
	FVector DropStart = FVector::ZeroVector;
	FRotator DropStartRotation = FRotator::ZeroRotator;
	FRotator DropEndRotation = FRotator::ZeroRotator;
	float DropFloorZ = 0.f;
	bool bLanded = false;
	float DropDrift = 0.f;
	FVector BodyRestLocation = FVector::ZeroVector;
};
