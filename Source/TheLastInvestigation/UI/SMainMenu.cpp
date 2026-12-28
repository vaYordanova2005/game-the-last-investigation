#include "SMainMenu.h"
#include "MenuStyle.h"
#include "MenuWidgets.h"
#include "SControlsPage.h"
#include "SOptionsMenu.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SMainMenu::Construct(const FArguments& InArgs)
{
	FilmReady = InArgs._FilmReady;
	Leaving = InArgs._OnLeaving;
	NewGameLeaving = InArgs._OnNewGameLeaving;
	NewGame = InArgs._OnNewGameClicked;
	Explore = InArgs._OnExploreClicked;
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FMargin Between(0.f, 6.f, 0.f, 0.f);

	ChildSlot
	[
		SNew(SOverlay)

		+ SOverlay::Slot()
		[
			SNew(SImage).Image(White).ColorAndOpacity(MenuStyle::Background())
		]

		+ SOverlay::Slot()
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
			[
				SNew(SImage)
				.Image(InArgs._Film)
				.Visibility_Lambda([this] { return FilmShown > 0.f ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
				.ColorAndOpacity_Lambda([this] { return FSlateColor(FLinearColor(1.f, 1.f, 1.f, FMath::SmoothStep(0.f, 2.5f, FilmShown))); })
			]
		]

		+ SOverlay::Slot()
		[
			// In the order of EPage.
			SAssignNew(Pages, SWidgetSwitcher)

			// The title and the entries down the left, on the dark of the wood: the house stands clear of them.
			+ SWidgetSwitcher::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Center)
			[
				Rising(0.6f, MenuWidgets::SoftPanel(
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
					[
						Rising(1.2f, SNew(STextBlock)
							.Text(NSLOCTEXT("MainMenu", "TitleTop", "THE LAST"))
							.Font(MenuStyle::TitleSmall())
							.ColorAndOpacity(MenuStyle::TextColor()))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 2.f, 0.f, 0.f)
					[
						Rising(1.8f, SNew(STextBlock)
							.Text(NSLOCTEXT("MainMenu", "TitleBottom", "INVESTIGATION"))
							.Font(MenuStyle::TitleLarge())
							.ColorAndOpacity(MenuStyle::TextColor()))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, UnderTitle, 0.f, 0.f)
					[
						Rising(3.0f, MenuWidgets::Entry(NSLOCTEXT("MainMenu", "NewGame", "New Game"), FSimpleDelegate::CreateSP(this, &SMainMenu::StartNewGame), 24.f, true, FMargin(4.f, 4.f)))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(InArgs._HouseOpen ? Between : FMargin(0.f))
					[
						InArgs._HouseOpen
							? Rising(3.15f, MenuWidgets::Entry(NSLOCTEXT("MainMenu", "Explore", "Explore the House"), FSimpleDelegate::CreateSP(this, &SMainMenu::StartExploring), 24.f, true, FMargin(4.f, 4.f)))
							: SNullWidget::NullWidget
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(Between)
					[
						Rising(3.3f, MenuWidgets::Entry(NSLOCTEXT("MainMenu", "Options", "Options"), FSimpleDelegate::CreateSP(this, &SMainMenu::ShowPage, Options), 24.f, true, FMargin(4.f, 4.f)))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(Between)
					[
						Rising(3.45f, MenuWidgets::Entry(NSLOCTEXT("MainMenu", "Controls", "Controls"), FSimpleDelegate::CreateSP(this, &SMainMenu::ShowPage, Controls), 24.f, true, FMargin(4.f, 4.f)))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(Between)
					[
						Rising(3.6f, MenuWidgets::Entry(NSLOCTEXT("MainMenu", "Quit", "Quit"), InArgs._OnQuitClicked, 24.f, true, FMargin(4.f, 4.f)))
					],
					FMargin(FromLeft, 150.f, 200.f, 150.f), 0.4f))
			]

			+ SWidgetSwitcher::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				MenuWidgets::SoftPanel(
					SNew(SBox).WidthOverride(680.f)
					[
						SNew(SOptionsMenu).OnBack(FSimpleDelegate::CreateSP(this, &SMainMenu::ShowPage, Root))
					],
					FMargin(380.f, 140.f), 0.8f)
			]

			+ SWidgetSwitcher::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				MenuWidgets::SoftPanel(
					SNew(SBox).WidthOverride(680.f)
					[
						SNew(SControlsPage).OnBack(FSimpleDelegate::CreateSP(this, &SMainMenu::ShowPage, Root))
					],
					FMargin(380.f, 140.f), 0.8f)
			]
		]

		// Small and pale in the far corner, out of the way of the title and the house.
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(0.f, 0.f, 28.f, 20.f)
		[
			SNew(SBox)
			.Visibility(EVisibility::HitTestInvisible)
			[
				Rising(3.9f, SNew(STextBlock)
					.Text(NSLOCTEXT("MainMenu", "Copyright", "\u00A9 2026 Vanessa Yordanova. All rights reserved."))
					.Font(MenuStyle::Cinzel(9.f))
					.ColorAndOpacity(MenuStyle::TextColor().CopyWithNewOpacity(0.5f)))
			]
		]

		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(White)
			// In the way of the mouse only while it is going dark: nothing more can be pressed.
			.Visibility_Lambda([this] { return Left >= 0.f ? EVisibility::Visible : EVisibility::Collapsed; })
			.ColorAndOpacity_Lambda([this] { return FSlateColor(FLinearColor(0.f, 0.f, 0.f, FMath::SmoothStep(0.f, LeaveSeconds, Left))); })
		]
	];
}

float SMainMenu::Appeared(float After, float Long) const
{
	return FMath::SmoothStep(0.f, 1.f, FMath::Clamp((Shown - After) / Long, 0.f, 1.f));
}

TSharedRef<SWidget> SMainMenu::Rising(float After, TSharedRef<SWidget> Content)
{
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("NoBrush"))
		.Padding(0.f)
		.ColorAndOpacity_Lambda([this, After] { return FLinearColor(1.f, 1.f, 1.f, Appeared(After, 1.8f)); })
		.RenderTransform_Lambda([this, After] { return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FVector2f(0.f, 10.f * (1.f - Appeared(After, 1.8f))))); })
		[
			Content
		];
}

void SMainMenu::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	const float Step = FMath::Min(InDeltaTime, 0.05f);
	Shown += Step;
	if (FilmReady.Get(false))
	{
		FilmShown += Step;
	}
	if (Left >= 0.f && Left < LeaveSeconds)
	{
		Left += Step;
		if (Left >= LeaveSeconds)
		{
			Next.ExecuteIfBound();
		}
	}
}

void SMainMenu::Leave(const FSimpleDelegate& Then)
{
	Next = Then;
	Left = 0.f;
	Leaving.ExecuteIfBound();
}

void SMainMenu::StartNewGame()
{
	if (Left < 0.f)
	{
		Leave(NewGame);
		NewGameLeaving.ExecuteIfBound();
	}
}

void SMainMenu::StartExploring()
{
	if (Left < 0.f)
	{
		Leave(Explore);
	}
}

void SMainMenu::ShowPage(EPage Page)
{
	Pages->SetActiveWidgetIndex(Page);
}

FReply SMainMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		ShowPage(Root);
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

FReply SMainMenu::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// Keeps the keyboard, so that Esc still steps back out of Options and Controls.
	return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
}
