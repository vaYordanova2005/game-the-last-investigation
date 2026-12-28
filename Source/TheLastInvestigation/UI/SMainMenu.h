#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * The main menu: the house in the storm behind (Content/Movies/menu.mp4, which the game mode plays), the
 * title and the entries together down the left of it. Everything comes up out of black, and
 * New Game goes back into it. Without the film it is the same on black.
 */
class SMainMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMainMenu) : _Film(nullptr), _HouseOpen(false) {}
		/** The film's picture, and whether it has one yet. */
		SLATE_ARGUMENT(const FSlateBrush*, Film)
		SLATE_ATTRIBUTE(bool, FilmReady)
		/** "Explore the House" is there: the game has been finished once. */
		SLATE_ARGUMENT(bool, HouseOpen)
		/** An entry that leaves the menu is pressed (the music can start to go), and then the dark is complete. */
		SLATE_EVENT(FSimpleDelegate, OnLeaving)
		SLATE_EVENT(FSimpleDelegate, OnNewGameLeaving)
		SLATE_EVENT(FSimpleDelegate, OnNewGameClicked)
		SLATE_EVENT(FSimpleDelegate, OnExploreClicked)
		SLATE_EVENT(FSimpleDelegate, OnQuitClicked)
	SLATE_END_ARGS()

	enum EPage : int32 { Root, Options, Controls };

	void Construct(const FArguments& InArgs);
	void ShowPage(EPage Page);
	void StartNewGame();
	void StartExploring();

	static constexpr float LeaveSeconds = 1.6f;
	/** Between the title and the first entry. */
	static constexpr float UnderTitle = 40.f;
	/** From the left of the screen to the words. */
	static constexpr float FromLeft = 110.f;

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
	/** How far something that appears After seconds in, over Long, has come. */
	float Appeared(float After, float Long) const;
	TSharedRef<SWidget> Rising(float After, TSharedRef<SWidget> Content);

	TSharedPtr<class SWidgetSwitcher> Pages;
	TAttribute<bool> FilmReady;
	/** Goes dark, and then Then. */
	void Leave(const FSimpleDelegate& Then);

	FSimpleDelegate Leaving;
	FSimpleDelegate NewGameLeaving;
	FSimpleDelegate NewGame;
	FSimpleDelegate Explore;
	/** What the dark is for, once it is complete. */
	FSimpleDelegate Next;
	/** Seconds it has been up, a slow frame counting as a short one. */
	float Shown = 0.f;
	float FilmShown = 0.f;
	/** Seconds since it was left; below zero until then. */
	float Left = -1.f;
};
