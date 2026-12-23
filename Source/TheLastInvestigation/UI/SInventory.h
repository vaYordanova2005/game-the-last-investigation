#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ADetectiveCharacter;
class SVerticalBox;

/**
 * What he carries (Tab): the names down the left, the chosen one lit, with a line about it under the
 * list. The thing itself is not drawn here: the character holds it up in front of the eye, exactly as
 * when it was found. A readout only: the character chooses.
 */
class SInventory : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SInventory) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADetectiveCharacter>, Character)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	TWeakObjectPtr<ADetectiveCharacter> Character;
	TSharedPtr<SVerticalBox> List;
	/** What the list was last built for, so it is only built again when it changes. */
	int32 ShownCount = -1;
	int32 ShownIndex = -1;
	int32 ShownRevision = -1;
	void Rebuild();
};
