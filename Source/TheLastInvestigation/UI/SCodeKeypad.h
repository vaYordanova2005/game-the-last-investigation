#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ADetectiveCharacter;

/**
 * The code screen for an electronic keypad (the study door, 12-20): the room dimmed and the keypad
 * close up in the middle, a black plate with a gilt rim, a small display over twelve keys (1-9, an
 * erase key, 0, an enter key). The display shows a dot per digit typed, goes red on a wrong code
 * and green on the right one. The key picked with the mouse or WASD has a gilt ring; the key just
 * pressed lights. A readout only: ADetectiveCharacter types, the lock says whether it is right.
 */
class SCodeKeypad : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCodeKeypad) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADetectiveCharacter>, Character)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TWeakObjectPtr<ADetectiveCharacter> Character;
};
