#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * A film over everything, and out of it by holding E. The opening scene (Content/Movies/opening.mp4,
 * Tools/make_opening_film.py, which the menu's game mode plays) has its lines written over it; the finale's
 * (finale.mp4, AFinaleSceneActor) comes up over the game's own picture, which stays until the film has one.
 */
class SOpeningFilm : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOpeningFilm) : _Film(nullptr), _bLines(true), _bOverGame(false) {}
		SLATE_ARGUMENT(const FSlateBrush*, Film)
		/** Where the film is, in seconds; below zero while it has no picture yet. */
		SLATE_ATTRIBUTE(float, FilmTime)
		/** The opening's lines are written over it. */
		SLATE_ARGUMENT(bool, bLines)
		/** What is behind it shows until its first picture; otherwise it is black from the start. */
		SLATE_ARGUMENT(bool, bOverGame)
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
	bool bLines = true;
	/** Black behind the film, and after it. */
	bool bCovered = true;
	bool bHolding = false;
	bool bSkipping = false;
	float Held = 0.f;
	float Dark = 0.f;
	/** Seconds the hint stays up: it comes with any key, not by itself. */
	float HintLeft = 0.f;
};
