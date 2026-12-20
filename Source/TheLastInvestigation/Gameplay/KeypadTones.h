#pragma once

#include "CoreMinimal.h"

/**
 * The study door's keypad (12-20) speaks in beeps: a short blip per key, two low buzzes for a wrong
 * code, a rising pair for the right one. No sound asset exists in the project, so each beep is made
 * on the spot as a few milliseconds of PCM in a USoundWaveProcedural and played in 2D (it is his own
 * finger on the keys).
 */
namespace KeypadTones
{
	enum class ETone : uint8
	{
		Press,
		Wrong,
		Right,
	};

	void Play(const UObject* WorldContext, ETone Tone);
}
