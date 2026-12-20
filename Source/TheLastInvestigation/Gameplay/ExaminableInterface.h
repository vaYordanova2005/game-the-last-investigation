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

	/** Called once it has been taken, just before the actor is destroyed. */
	virtual void OnTaken(ADetectiveCharacter* Detective) = 0;

	/** The notebook page its words open once it has been looked at (NotebookEntries), or none. */
	virtual FName GetNotebookEntry() const { return NAME_None; }

	/** A key (HouseKeys) the detective gets for having looked at it and put it back (the case file, 12-20), or none. */
	virtual FName GetKeyOnExamine() const { return NAME_None; }
};
