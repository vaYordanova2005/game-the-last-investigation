#pragma once

#include "CoreMinimal.h"

/**
 * A short line the detective thinks on a thing that needs something (the user's rule, 12-09): shown
 * on screen once, the first time. Text for now; each line has a slot for its recording, so the
 * voice can be added later without touching what shows it (ADetectiveCharacter::Think).
 */
struct FDetectiveThought
{
	FName Id;
	FText Line;
	/** The recording, as a soft object path (/Game/Audio/Thoughts/...), or null until it is recorded. */
	const TCHAR* Voice = nullptr;
	/** Seconds on screen when there is no recording; with one, its length decides. */
	float Seconds = 4.f;
};

namespace DetectiveThoughts
{
	const TArray<FDetectiveThought>& All();

	/** The thought with this id, or null. */
	const FDetectiveThought* Find(FName Id);

	// The waking: his eyes open, and he is on his feet in front of the hanged man.
	inline const FName WakeWhere(TEXT("WakeWhere"));
	inline const FName WakeWhat(TEXT("WakeWhat"));
	// The ids the things that carry them are given.
	inline const FName DarkroomPadlock(TEXT("DarkroomPadlock"));
	inline const FName StudySafe(TEXT("StudySafe"));
	inline const FName StudySafeAgain(TEXT("StudySafeAgain"));
	inline const FName MusicBoxLocked(TEXT("MusicBoxLocked"));
	// The darkroom's developing puzzle (12-19): a sheet exposed (12-22), one gone black, the print finished, the print hung.
	inline const FName DarkroomExposed(TEXT("DarkroomExposed"));
	inline const FName DarkroomRuined(TEXT("DarkroomRuined"));
	inline const FName DarkroomDone(TEXT("DarkroomDone"));
	inline const FName DarkroomHung(TEXT("DarkroomHung"));
	// The stopped clocks, by how many he has looked at (ADetectiveCharacter::UpdateClockGlance).
	inline const FName ClockFirst(TEXT("ClockFirst"));
	inline const FName ClockSecond(TEXT("ClockSecond"));
	inline const FName ClockEvery(TEXT("ClockEvery"));
}
