#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * The opening scene over everything: the film (Content/Movies/opening.mp4, Tools/make_opening_film.py,
 * which the menu's game mode plays), its lines written over it, and out of it by holding E.
 */
class SOpeningFilm : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOpeningFilm) : _Film(nullptr) {}
		SLATE_ARGUMENT(const FSlateBrush*, Film)
		/** Where the film is, in seconds; below zero while it has no picture yet. */
		SLATE_ATTRIBUTE(float, FilmTime)
		/** E has been held long enough, and all is dark. */
		SLATE_EVENT(FSimpleDelegate, OnSkipped)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnFocusLost(const FFocusEvent& InFocusEvent) override { bHolding = false; }

	/** How dark it has gone on the way out, 0 to 1: the sound goes with it. */
	float GetDark() const { return Dark; }

private:
	/** The line being spoken, or null, and how far it has faded in. */
	const struct FOpeningLine* GetLine(float& OutOpacity) const;

	TAttribute<float> FilmTime;
	FSimpleDelegate Skipped;
	bool bHolding = false;
	bool bSkipping = false;
	float Held = 0.f;
	float Dark = 0.f;
	/** Seconds the hint stays up: it comes with any key, not by itself. */
	float HintLeft = 0.f;
};
