#include "SOpeningFilm.h"
#include "MenuStyle.h"
#include "../Gameplay/InvestigationSettings.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

struct FOpeningLine
{
	float At;
	float Seconds;
	FText Words;
};

namespace
{
	constexpr float OpeningHoldSeconds = 1.f;
	constexpr float OpeningDarkSeconds = 0.6f;
	constexpr float OpeningHintSeconds = 3.f;

	/** USER-APPROVED. When and for how long: LINES in Tools/make_opening_sound.py, where the voices are laid in. */
	const TArray<FOpeningLine>& OpeningLines()
	{
		static const TArray<FOpeningLine> Lines = {
			{ 6.5f, 2.f, NSLOCTEXT("Opening", "Line1", "Detective, are you at the house yet?") },
			{ 8.8f, 2.1f, NSLOCTEXT("Opening", "Line2", "Almost. Who found him?") },
			{ 11.3f, 3.8f, NSLOCTEXT("Opening", "Line3", "A neighbour. Hanged in his own bedroom. Looks like suicide.") },
			{ 16.5f, 2.f, NSLOCTEXT("Opening", "Line4", "It always does.") },
		};
		return Lines;
	}
}

void SOpeningFilm::Construct(const FArguments& InArgs)
{
	FilmTime = InArgs._FilmTime;
	Skipped = InArgs._OnSkipped;
	bLines = InArgs._bLines;
	bCovered = !InArgs._bOverGame;
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");

	ChildSlot
	[
		SNew(SOverlay)

		+ SOverlay::Slot()
		[
			SNew(SImage).Image(White).ColorAndOpacity(FLinearColor::Black)
			.Visibility_Lambda([this] { return bCovered ? EVisibility::Visible : EVisibility::Hidden; })
		]

		+ SOverlay::Slot()
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
			[
				SNew(SImage)
				.Image(InArgs._Film)
				.Visibility_Lambda([this] { return FilmTime.Get(-1.f) >= 0.f ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
			]
		]

		// The words, as his thoughts are written in the house (ARoomHUD).
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 0.f, 90.f))
		[
			SNew(SBorder)
			.Visibility_Lambda([this] { float Opacity; return GetLine(Opacity) ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
			.BorderImage(White)
			.BorderBackgroundColor_Lambda([this]
			{
				float Opacity = 0.f;
				GetLine(Opacity);
				const FLinearColor P = MenuStyle::Panel();
				return FSlateColor(FLinearColor(P.R, P.G, P.B, 0.78f * Opacity));
			})
			.Padding(FMargin(26.f, 8.f, 26.f, 12.f))
			[
				SNew(STextBlock)
				.Text_Lambda([this] { float Opacity; const FOpeningLine* Line = GetLine(Opacity); return Line ? Line->Words : FText::GetEmpty(); })
				.Font_Lambda([] { return MenuStyle::HandFont(UInvestigationSettings::Get().bLargeThoughts ? 58.f : 40.f); })
				.ColorAndOpacity_Lambda([this]
				{
					float Opacity = 0.f;
					GetLine(Opacity);
					const FLinearColor C = MenuStyle::TextColor();
					return FSlateColor(FLinearColor(C.R, C.G, C.B, Opacity));
				})
			]
		]

		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(White)
			.Visibility(EVisibility::HitTestInvisible)
			.ColorAndOpacity_Lambda([this] { return FSlateColor(FLinearColor(0.f, 0.f, 0.f, Dark)); })
		]

		// Hold E: a line under the words fills as it is held.
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 50.f, 36.f))
		[
			SNew(SVerticalBox)
			.Visibility_Lambda([this] { return HintLeft > 0.f && !bSkipping ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.Text(NSLOCTEXT("Opening", "Skip", "[E] Hold to skip"))
				.Font(MenuStyle::Cinzel(16.f))
				.ColorAndOpacity_Lambda([this]
				{
					const FLinearColor C = MenuStyle::TextColor();
					return FSlateColor(FLinearColor(C.R, C.G, C.B, FMath::Clamp(HintLeft / 0.6f, 0.f, 1.f)));
				})
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 5.f, 0.f, 0.f)
			[
				SNew(SBox).HeightOverride(2.f)
				[
					SNew(SImage)
					.Image(White)
					.ColorAndOpacity(MenuStyle::TextColor())
					.RenderTransformPivot(FVector2D(0.f, 0.5f))
					.RenderTransform_Lambda([this] { return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FScale2D(FMath::Clamp(Held / OpeningHoldSeconds, 0.f, 1.f), 1.f))); })
				]
			]
		]
	];
}

const FOpeningLine* SOpeningFilm::GetLine(float& OutOpacity) const
{
	const float Now = bLines ? FilmTime.Get(-1.f) : -1.f;
	for (const FOpeningLine& Line : OpeningLines())
	{
		if (Now >= Line.At && Now < Line.At + Line.Seconds)
		{
			OutOpacity = FMath::Clamp(FMath::Min((Now - Line.At) / 0.2f, (Line.At + Line.Seconds - Now) / 0.35f), 0.f, 1.f);
			return &Line;
		}
	}
	OutOpacity = 0.f;
	return nullptr;
}

void SOpeningFilm::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	const float Step = FMath::Min(InDeltaTime, 0.05f);
	bCovered |= FilmTime.Get(-1.f) >= 0.f;
	HintLeft = bHolding ? OpeningHintSeconds : FMath::Max(0.f, HintLeft - Step);
	if (!bSkipping)
	{
		Held = bHolding ? Held + Step : FMath::Max(0.f, Held - 3.f * Step);
		bSkipping = Held >= OpeningHoldSeconds;
	}
	else if (Dark < 1.f)
	{
		Dark = FMath::Min(1.f, Dark + Step / OpeningDarkSeconds);
		if (Dark >= 1.f)
		{
			Skipped.ExecuteIfBound();
		}
	}
}

FReply SOpeningFilm::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	HintLeft = OpeningHintSeconds;
	bHolding |= InKeyEvent.GetKey() == EKeys::E;
	return FReply::Handled();
}

FReply SOpeningFilm::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::E)
	{
		bHolding = false;
	}
	return FReply::Handled();
}

FReply SOpeningFilm::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	HintLeft = OpeningHintSeconds;
	return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
}
