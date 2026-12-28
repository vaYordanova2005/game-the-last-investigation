#pragma once

#include "CoreMinimal.h"

/**
 * "Explore the House" in the main menu, once the game has been finished (UInvestigationSettings::bFinaleSeen):
 * the old house with the story over. Every door stands open and nothing is locked, nothing has to be done and nothing happens by itself:
 * no hanged man, no figures, no thoughts, the television dark, the print already dry on its line. He starts in
 * the entrance hall with the lantern burning, everything small can be looked at and is put back, and the front
 * door leads out into the grounds and in again.
 */
namespace ExploreMode
{
	/** The level option, and the dev flag (-Explore). */
	const TCHAR* Option();
	/** Whether the house being loaded is this one. */
	bool IsActive();
	/** By ARoomGameModeBase::InitGame, before anything is built. */
	void SetActive(bool bExploring);
}
