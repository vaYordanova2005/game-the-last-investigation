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
	};
	return Thoughts;
}

const FDetectiveThought* DetectiveThoughts::Find(FName Id)
{
	return All().FindByPredicate([Id](const FDetectiveThought& Thought) { return Thought.Id == Id; });
}
