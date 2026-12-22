#include "NotebookEntries.h"

#define LOCTEXT_NAMESPACE "Notebook"

namespace NotebookEntries
{
	const TArray<FNotebookEntry>& All()
	{
		// Texts and names approved by the user (12-09); each page is about the very photograph that
		// opens it, and its drawing is made from that photograph. After Silent Hill f's journal (the
		// user's reference): a page about each person, in the first person of the man of the house, and
		// only happy memories, as the story has it: nothing he finds says why. He speaks of them as living.
		static const TArray<FNotebookEntry> Entries = {
			{
				// The wedding print in the dresser (make_bedroom_art.py: kiss, wedding_kiss).
				WeddingPhoto,
				LOCTEXT("EleanorTitle", "Eleanor"),
				LOCTEXT("EleanorBody",
					"The first time I saw Eleanor she was laughing at me. I had walked into the wrong lecture and sat "
					"through all of it rather than get up, and she was the only one in the room who noticed.\n\n"
					"We were married on the 14th of June. I was so nervous I dropped the ring, and the whole church "
					"watched it roll under the front pew. She said that was how she knew it would last: it came back.\n\n"
					"She has never asked much of me. Only that, whatever happens, I come home."),
				TEXT("notebook_eleanor")
			},
			{
				// The print in her drawer (make_bedroom_art.py: family_china).
				TripPhoto,
				LOCTEXT("LilyTitle", "Lily"),
				LOCTEXT("LilyBody",
					"Lily was born in a storm, three weeks early, and she has been in a hurry ever since.\n\n"
					"The summer she turned eleven we took her to China. She chose the red dress herself and would not "
					"take it off for three days, and she made us dress up too, so that the photograph would match. She "
					"laughed so much while it was taken that we had to take it twice.\n\n"
					"She is playing the violin at her school concert in October. I have promised to be there, "
					"in the front row."),
				TEXT("notebook_lily")
			},
			{
				// The print he develops in the darkroom (make_darkroom_art.py: family_car). It is the car
				// the detective drives in the opening, which has to show the same grey one.
				CarPhoto,
				LOCTEXT("CarTitle", "Us"),
				LOCTEXT("CarBody",
					"We stopped at the first lay-by on the way home, because Lily said a new car has to have its "
					"photograph taken, like a new baby.\n\n"
					"She calls it the Whale, because it is big and grey. Before we were home she had hung a little "
					"yellow duck from the mirror, so that I would not be lonely when I drive without them.\n\n"
					"Eleanor made me promise never to hurry in it, least of all in the rain. I told her it was the "
					"safest car on the road."),
				TEXT("notebook_car")
			},
		};
		return Entries;
	}

	const FNotebookEntry* Find(FName Id)
	{
		return All().FindByPredicate([Id](const FNotebookEntry& Entry) { return Entry.Id == Id; });
	}
}

#undef LOCTEXT_NAMESPACE
