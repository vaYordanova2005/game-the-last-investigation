#include "DetectiveThoughts.h"

const TArray<FDetectiveThought>& DetectiveThoughts::All()
{
	// USER-APPROVED lines (12-09). The safe's deliberately says nothing about the clocks: they carry
	// that hint themselves.
	static const TArray<FDetectiveThought> Thoughts = {
		{ DarkroomPadlock, NSLOCTEXT("Thoughts", "DarkroomPadlock", "Four digits. A date, maybe.") },
		{ StudySafe, NSLOCTEXT("Thoughts", "StudySafe", "Four digits again.") },
		// Lily's music box, tried before the small key with the note on its bow (approved wording, 12-09).
		{ MusicBoxLocked, NSLOCTEXT("Thoughts", "MusicBoxLocked", "Locked. It needs a special key.") },
		// The darkroom (12-19, the user's ask: the thoughts say what is wanted next).
		{ DarkroomPaper, NSLOCTEXT("Thoughts", "DarkroomPaper", "Photographic paper. It goes under the enlarger first.") },
		{ DarkroomExposed, NSLOCTEXT("Thoughts", "DarkroomExposed", "The picture is in the paper now. The trays next, in the right order.") },
		{ DarkroomRuined, NSLOCTEXT("Thoughts", "DarkroomRuined", "Black. Wrong order. I need a fresh sheet.") },
		// Out of the fixer, hung on the line to dry: the code is the thing to keep.
		{ DarkroomDone, NSLOCTEXT("Thoughts", "DarkroomDone", "Done. Numbers burned into the corner. I should remember them."), nullptr, 5.f },
		// The stopped clocks: every one in the house says half past three, the safe's code (12-11).
		// The first he looks at, the second, then the third and every one after.
		{ ClockFirst, NSLOCTEXT("Thoughts", "ClockFirst", "Stopped at half past three.") },
		{ ClockSecond, NSLOCTEXT("Thoughts", "ClockSecond", "Half past three. Again.") },
		{ ClockEvery, NSLOCTEXT("Thoughts", "ClockEvery", "Every clock in this house says the same thing.") },
	};
	return Thoughts;
}

const FDetectiveThought* DetectiveThoughts::Find(FName Id)
{
	return All().FindByPredicate([Id](const FDetectiveThought& Thought) { return Thought.Id == Id; });
}
