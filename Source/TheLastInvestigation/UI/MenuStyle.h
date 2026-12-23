#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"

// Placeholder UI style: plain black and off-white until the menu gets its own
// design. Shared by the main menu and the in-game interaction prompt.
namespace MenuStyle
{
	// ── colors (sRGB) ──
	FLinearColor Background(); // the menu's backdrop
	FLinearColor Panel();      // the prompt's plate, alpha applied by the caller
	FLinearColor TextColor();
	FLinearColor TextHover();
	FLinearColor TextDisabled();

	// ── fonts ──
	/** The two lines of the title: thin capitals set wide apart. */
	FSlateFontInfo TitleSmall();
	FSlateFontInfo TitleLarge();
	FSlateFontInfo ButtonFont();
	/** Cinzel at any size, Regular or Bold. */
	FSlateFontInfo Cinzel(float Size, bool bBold = false);
	/** Caveat (SIL OFL), a hand: his thoughts, and the lines in the inventory. */
	FSlateFontInfo HandFont(float Size);
}
