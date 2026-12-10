#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ADetectiveCharacter;

/**
 * The code screen (ADetectiveCharacter::BeginCodeEntry): the room dimmed and a row of number
 * wheels in the middle, the one being turned marked above and below, the digits either side of
 * each wheel's window showing faintly. A wrong code shakes the row. A readout only: the character
 * turns the wheels, and the target (ICodeEntryInterface) says whether the code is right, so the
 * same screen serves the padlock, the safe and later the TV's remote.
 */
class SCodeEntry : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCodeEntry) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADetectiveCharacter>, Character)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** The most wheels the screen lays out; a target asks for fewer and the rest are collapsed. */
	static constexpr int32 MaxWheels = 6;

private:
	TWeakObjectPtr<ADetectiveCharacter> Character;
};
