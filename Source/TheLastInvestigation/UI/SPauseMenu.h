#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * The pause (Esc): Resume, Options, Main Menu, Quit, down the left of the screen, with the room left
 * uncovered beside it so that the brightness can be judged. Nothing is saved in the game yet, so the last
 * two ask first. ARoomHUD owns it and does the pausing.
 */
class SPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPauseMenu) {}
		SLATE_EVENT(FSimpleDelegate, OnResume)
		SLATE_EVENT(FSimpleDelegate, OnMainMenu)
		SLATE_EVENT(FSimpleDelegate, OnQuit)
	SLATE_END_ARGS()

	enum EPage : int32 { Root, Options, LeaveToMenu, LeaveGame };

	void Construct(const FArguments& InArgs);
	void ShowPage(EPage Page);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
	TSharedRef<SWidget> MakeRoot(const FArguments& InArgs);
	TSharedRef<SWidget> MakeQuestion(FSimpleDelegate OnYes);

	TSharedPtr<class SWidgetSwitcher> Pages;
	FSimpleDelegate Resume;
	/** Esc went down in here: only then does letting it go step back (the press that opened this did not). */
	bool bEscDown = false;
};
