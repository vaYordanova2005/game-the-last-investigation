#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CodeEntryInterface.generated.h"

class ADetectiveCharacter;

UINTERFACE(MinimalAPI)
class UCodeEntryInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Anything the detective enters a code into (ADetectiveCharacter::BeginCodeEntry): the darkroom's
 * padlock and the study's safe (ACodeLockActor), and later the living room's TV through its
 * remote. The character owns the input and the overlay (SCodeEntry) and only asks the target for
 * its digits and whether a code is right, so another actor can drive the same screen.
 */
class ICodeEntryInterface
{
	GENERATED_BODY()

public:
	/** How many digits: four for everything so far. */
	virtual int32 GetCodeLength() const { return 4; }

	/**
	 * True for an electronic keypad (the study door, 12-20): the digits are typed one after another,
	 * the field starts empty every time, and the screen is a keypad (SCodeKeypad) instead of wheels.
	 */
	virtual bool IsKeypad() const { return false; }

	/** Where the dials stand now: what the last person left them at. */
	virtual TArray<int32> GetCodeDigits() const = 0;

	/** Where the detective left them when he stepped back, so they are there next time. */
	virtual void SetCodeDigits(const TArray<int32>& Digits) = 0;

	/** The detective tries the code. True if it was right (the screen closes); false and it rattles. */
	virtual bool SubmitCode(const TArray<int32>& Digits, ADetectiveCharacter* By) = 0;
};
