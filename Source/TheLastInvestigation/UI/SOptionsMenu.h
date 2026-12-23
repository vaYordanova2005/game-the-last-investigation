#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * Options, from the main menu and from the pause: every line changes UInvestigationSettings and is heard
 * or seen at once. Kept on disk when a slider is let go and when a choice is made.
 */
class SOptionsMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOptionsMenu) {}
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SWidget> Heading(const FText& Text);
	TSharedRef<SWidget> Row(const FText& Label, TSharedRef<SWidget> Control);
	/** Position is 0 to 1; Sample is a sound to play when it is let go, for the volumes. */
	TSharedRef<SWidget> Slider(TFunction<float()> Position, TFunction<void(float)> Set, TFunction<FText()> Value, const TCHAR* Sample = nullptr);
	/** A value between two arrows; Step gets -1 or 1. */
	TSharedRef<SWidget> Choice(TFunction<FText()> Value, TFunction<void(int32)> Step, TFunction<bool()> Enabled = nullptr);
};
