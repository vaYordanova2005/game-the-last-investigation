#pragma once

#include "CoreMinimal.h"

/**
 * One spread of the notebook, after Silent Hill f's journal (the user's reference, 12-09): a page
 * about one person, in the first person, with an ink drawing of them on the facing page. Unlocked
 * by examining or taking the thing that brings them to mind (IExaminableInterface::GetNotebookEntry).
 */
struct FNotebookEntry
{
	FName Id;
	/** The person the page is about. */
	FText Title;
	/** The page itself. Line breaks are kept. */
	FText Body;
	/** The drawing on the left page: Content/UI/<name>.png (Tools/make_notebook_art.py), or empty. */
	const TCHAR* Illustration = nullptr;
};

namespace NotebookEntries
{
	/** Every page there is, in no particular order (the notebook shows them in the order found). */
	const TArray<FNotebookEntry>& All();

	/** The page with this id, or null. */
	const FNotebookEntry* Find(FName Id);

	// The ids the rooms hand to the things that carry them.
	inline const FName TripPhoto(TEXT("TripPhoto"));
	inline const FName WeddingPhoto(TEXT("WeddingPhoto"));
	inline const FName CarPhoto(TEXT("CarPhoto"));
}
