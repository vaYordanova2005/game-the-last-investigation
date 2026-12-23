#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ExaminableInterface.generated.h"

class ADetectiveCharacter;

UINTERFACE(MinimalAPI)
class UExaminableInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Something small the detective can lift up in front of his eyes, turn over and look at closely
 * (ADetectiveCharacter::BeginExamine). Every visible primitive of the actor is what is held; a
 * hidden one (a hit volume) is left out of its size.
 */
class IExaminableInterface
{
	GENERATED_BODY()

public:
	/** True if E keeps it (a key, a loose photograph) instead of putting it back. */
	virtual bool IsTakeable() const = 0;

	/** Called once it has been taken; the actor is hidden from then on, and is what the inventory shows. */
	virtual void OnTaken(ADetectiveCharacter* Detective) = 0;

	/** What the inventory calls it, and the line under the name (only things he can take). */
	virtual FText GetItemName() const { return FText::GetEmpty(); }
	virtual FText GetItemLine() const { return FText::GetEmpty(); }

	/** The key this is, or none: once its lock is open it leaves the inventory (ADetectiveCharacter::UseUpKey). */
	virtual FName GetItemKey() const { return NAME_None; }

	/** True if there is something to read on its back: the controls line says it can be turned over. */
	virtual bool HasWritingOnBack() const { return false; }

	/** A key (HouseKeys) the detective gets for having looked at it and put it back (the case file, 12-20), or none. */
	virtual FName GetKeyOnExamine() const { return NAME_None; }
};
