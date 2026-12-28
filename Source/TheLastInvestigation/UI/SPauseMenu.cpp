#include "SPauseMenu.h"
#include "MenuStyle.h"
#include "MenuWidgets.h"
#include "SControlsPage.h"
#include "SOptionsMenu.h"
#include "../Gameplay/ExploreMode.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Pause"

void SPauseMenu::Construct(const FArguments& InArgs)
{
	Resume = InArgs._OnResume;

	const auto OnLeft = [](const TSharedRef<SWidget>& Page)
	{
		return MenuWidgets::SoftPanel(SNew(SBox).WidthOverride(680.f)[Page], FMargin(90.f, 120.f, 200.f, 120.f), 0.72f);
	};
	const auto InMiddle = [](const TSharedRef<SWidget>& Page)
	{
		return MenuWidgets::SoftPanel(SNew(SBox).WidthOverride(680.f)[Page], FMargin(380.f, 140.f), 0.8f);
	};
	const FSimpleDelegate ToRoot = FSimpleDelegate::CreateSP(this, &SPauseMenu::ShowPage, Root);

	ChildSlot
	[
		// In the order of EPage.
		SAssignNew(Pages, SWidgetSwitcher)
		+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)[OnLeft(MakeRoot(InArgs))]
		+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[InMiddle(SNew(SOptionsMenu).OnBack(ToRoot))]
		+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[InMiddle(SNew(SControlsPage).OnBack(ToRoot))]
		+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)[OnLeft(MakeQuestion(InArgs._OnMainMenu))]
		+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)[OnLeft(MakeQuestion(InArgs._OnQuit))]
	];
}

TSharedRef<SWidget> SPauseMenu::MakeRoot(const FArguments& InArgs)
{
	const auto To = [this](EPage Page) { return FSimpleDelegate::CreateSP(this, &SPauseMenu::ShowPage, Page); };
	const FMargin Between(0.f, 12.f, 0.f, 0.f);
	// Exploring the house, there is no progress to lose, so nothing to ask.
	const bool bAsk = !ExploreMode::IsActive();
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 44.f)
		[
			SNew(STextBlock).Text(LOCTEXT("Paused", "Paused")).Font(MenuStyle::Cinzel(40.f, true)).ColorAndOpacity(MenuStyle::TextColor())
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[MenuWidgets::Entry(LOCTEXT("Resume", "Resume"), InArgs._OnResume)]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(Between)[MenuWidgets::Entry(LOCTEXT("Options", "Options"), To(Options))]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(Between)[MenuWidgets::Entry(LOCTEXT("Controls", "Controls"), To(Controls))]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(Between)[MenuWidgets::Entry(LOCTEXT("MainMenu", "Main Menu"), bAsk ? To(LeaveToMenu) : InArgs._OnMainMenu)]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(Between)[MenuWidgets::Entry(LOCTEXT("Quit", "Quit"), bAsk ? To(LeaveGame) : InArgs._OnQuit)];
}

TSharedRef<SWidget> SPauseMenu::MakeQuestion(FSimpleDelegate OnYes)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 36.f)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("Unsaved", "Your progress is not saved.\nLeave anyway?"))
			.Font(MenuStyle::Cinzel(26.f))
			.ColorAndOpacity(MenuStyle::TextColor())
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[MenuWidgets::Entry(LOCTEXT("Stay", "Stay"), FSimpleDelegate::CreateSP(this, &SPauseMenu::ShowPage, Root))]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 12.f, 0.f, 0.f)[MenuWidgets::Entry(LOCTEXT("Leave", "Leave"), OnYes)];
}

void SPauseMenu::ShowPage(EPage Page)
{
	Pages->SetActiveWidgetIndex(Page);
}

FReply SPauseMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		bEscDown |= !InKeyEvent.IsRepeat();
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

FReply SPauseMenu::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		if (bEscDown)
		{
			bEscDown = false;
			if (Pages->GetActiveWidgetIndex() == Root)
			{
				Resume.ExecuteIfBound();
			}
			else
			{
				ShowPage(Root);
			}
		}
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyUp(MyGeometry, InKeyEvent);
}

FReply SPauseMenu::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// A click beside the entries must not hand the keyboard back to the game behind.
	return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
}

#undef LOCTEXT_NAMESPACE
