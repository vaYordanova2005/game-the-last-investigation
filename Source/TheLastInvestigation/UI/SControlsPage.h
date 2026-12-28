#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * Controls, from the main menu and from the pause: which key does what, laid out as Options is, with the
 * keys and the mouse drawn. A key lights and goes down here when it is pressed. Nothing can be changed.
 */
class SControlsPage : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SControlsPage) {}
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SControlsPage() override;

private:
	/** What is held down at the moment. */
	TSharedPtr<class FControlsHeld> Held;
};
