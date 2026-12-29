#include "DetectiveThoughts.h"

const TArray<FDetectiveThought>& DetectiveThoughts::All()
{
	// USER-APPROVED lines (12-09). The safe names the clocks once he has got it wrong or come back to it: on
	// their own nobody would think of them (the user, 12-29).
	static const TArray<FDetectiveThought> Thoughts = {
		{ WakeWhere, NSLOCTEXT("Thoughts", "WakeWhere", "Where am I...") },
		{ WakeWhat, NSLOCTEXT("Thoughts", "WakeWhat", "What happened here...") },
		{ DarkroomPadlock, NSLOCTEXT("Thoughts", "DarkroomPadlock", "Four digits. A date, maybe.") },
		{ StudySafe, NSLOCTEXT("Thoughts", "StudySafe", "Four digits again. A time, maybe.") },
		{ StudySafeAgain, NSLOCTEXT("Thoughts", "StudySafeAgain", "Every clock in this house has stopped. But when?"), nullptr, 5.f },
		// Lily's music box, tried before the small key with the note on its bow (approved wording, 12-09).
		{ MusicBoxLocked, NSLOCTEXT("Thoughts", "MusicBoxLocked", "Locked. It needs a special key.") },
		// The darkroom (12-19). No step-by-step lines (the user: the card on the wall says how); only a
		// sheet out from under the lamp (the user, 12-22), a black sheet, the finished print, and the code once it hangs.
		{ DarkroomExposed, NSLOCTEXT("Thoughts", "DarkroomExposed", "Done. What's next?") },
		{ DarkroomRuined, NSLOCTEXT("Thoughts", "DarkroomRuined", "Black. Wrong order. I need a fresh sheet.") },
		{ DarkroomDone, NSLOCTEXT("Thoughts", "DarkroomDone", "Done. I should hang it to dry.") },
		{ DarkroomHung, NSLOCTEXT("Thoughts", "DarkroomHung", "Numbers burned into the corner. I should remember them."), nullptr, 5.f },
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
