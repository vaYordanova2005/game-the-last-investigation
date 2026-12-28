#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

/** What the main menu, the pause menu and Options are made of. A placeholder's look, like MenuStyle. */
namespace MenuWidgets
{
	/**
	 * One line of text to be clicked; under the mouse or the keyboard it brightens and, if bSlides, moves
	 * a little aside. The edge round it is lit white only where the mouse is nearest, brighter when pressed.
	 */
	TSharedRef<SWidget> Entry(const TAttribute<FText>& Label, FSimpleDelegate OnClicked, float FontSize = 20.f, const TAttribute<bool>& Enabled = true, const FMargin& Padding = FMargin(4.f, 2.f), bool bSlides = true);

	/** Over a group of lines on a page. */
	TSharedRef<SWidget> Heading(const FText& Text);

	/** One line of a page: what it is, and what it is done with beside it. */
	TSharedRef<SWidget> Row(const FText& Label, const TSharedRef<SWidget>& Control, float Height = 42.f);

	/** Something dark to read against: full behind Content, and gone by the end of Fade on every side. */
	TSharedRef<SWidget> SoftPanel(const TSharedRef<SWidget>& Content, const FMargin& Fade, float Opacity);
}
