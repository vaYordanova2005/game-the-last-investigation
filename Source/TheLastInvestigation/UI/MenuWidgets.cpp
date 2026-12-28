#include "MenuWidgets.h"
#include "MenuStyle.h"
#include "Misc/App.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/CommandLine.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** The edge of an entry, drawn over it: a thin white line that shows only round the mouse. */
	class SMenuEdge : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMenuEdge) {}
			SLATE_ATTRIBUTE(float, Lit)
			SLATE_ATTRIBUTE(bool, Pressed)
			/** How far outside the entry the line runs. */
			SLATE_ARGUMENT(FVector2f, Outset)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Lit = InArgs._Lit;
			Pressed = InArgs._Pressed;
			Outset = InArgs._Outset;
			SetVisibility(EVisibility::HitTestInvisible);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
		{
			const float On = Lit.Get(0.f);
			if (On < 0.01f)
			{
				return Layer;
			}
			const FVector2f Low = -Outset;
			const FVector2f High = FVector2f(Geometry.GetLocalSize()) + Outset;
			// The still of it has no mouse to go by, and must not move the one there is.
			static const bool bForShot = FCString::Stristr(FCommandLine::Get(), TEXT("-MenuShot=hover")) != nullptr;
			FVector2f Mouse = bForShot
				? FVector2f(High.X * 0.85f, High.Y * 0.9f)
				: FVector2f(GetTickSpaceGeometry().AbsoluteToLocal(FSlateApplication::Get().GetCursorPos()));
			Mouse = FVector2f(FMath::Clamp(Mouse.X, Low.X, High.X), FMath::Clamp(Mouse.Y, Low.Y, High.Y));

			const FVector2f Corners[] = { Low, FVector2f(High.X, Low.Y), High, FVector2f(Low.X, High.Y), Low };
			const bool bDown = Pressed.Get(false);
			const float Reach = bDown ? 78.f : 52.f;
			TArray<FVector2f> Points;
			TArray<FLinearColor> Bright, Soft;
			for (int32 Side = 0; Side < 4; ++Side)
			{
				const int32 Steps = FMath::Max(2, FMath::CeilToInt(FVector2f::Distance(Corners[Side], Corners[Side + 1]) / 5.f));
				for (int32 i = Side == 0 ? 0 : 1; i <= Steps; ++i)
				{
					const FVector2f At = FMath::Lerp(Corners[Side], Corners[Side + 1], static_cast<float>(i) / Steps);
					const float Near = On * FMath::Exp(-FVector2f::DistSquared(At, Mouse) / (Reach * Reach));
					Points.Add(At);
					Bright.Add(FLinearColor(1.f, 1.f, 1.f, Near * (bDown ? 1.f : 0.85f)));
					Soft.Add(FLinearColor(1.f, 1.f, 1.f, Near * (bDown ? 0.22f : 0.11f)));
				}
			}
			const FLinearColor Tint = Style.GetColorAndOpacityTint();
			FSlateDrawElement::MakeLines(Out, Layer + 1, Geometry.ToPaintGeometry(), Points, Soft, ESlateDrawEffect::None, Tint, true, 6.f);
			FSlateDrawElement::MakeLines(Out, Layer + 2, Geometry.ToPaintGeometry(), MoveTemp(Points), MoveTemp(Bright), ESlateDrawEffect::None, Tint, true, 1.5f);
			return Layer + 2;
		}

	private:
		TAttribute<float> Lit;
		TAttribute<bool> Pressed;
		FVector2f Outset = FVector2f::ZeroVector;
	};

	/** The dark of SoftPanel, as a sheet of points each with its own opacity. */
	class SMenuShade : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMenuShade) {}
			SLATE_ARGUMENT(FMargin, Fade)
			SLATE_ARGUMENT(float, Opacity)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Fade = InArgs._Fade;
			Opacity = InArgs._Opacity;
			SetVisibility(EVisibility::HitTestInvisible);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
		{
			const FVector2f Size(Geometry.GetLocalSize());
			// Sixteen steps up each fade, and one across what is evenly dark.
			const auto Lines = [](float Long, float Before, float After)
			{
				constexpr int32 Steps = 16;
				TArray<TPair<float, float>> Result;
				for (int32 i = 0; i <= Steps; ++i)
				{
					Result.Emplace(Before * i / Steps, FMath::SmoothStep(0.f, 1.f, static_cast<float>(i) / Steps));
				}
				for (int32 i = Steps; i >= 0; --i)
				{
					Result.Emplace(Long - After * i / Steps, FMath::SmoothStep(0.f, 1.f, static_cast<float>(i) / Steps));
				}
				return Result;
			};
			const TArray<TPair<float, float>> Xs = Lines(Size.X, Fade.Left, Fade.Right);
			const TArray<TPair<float, float>> Ys = Lines(Size.Y, Fade.Top, Fade.Bottom);
			const FSlateRenderTransform& ToScreen = Geometry.ToPaintGeometry().GetAccumulatedRenderTransform();
			const float Alpha = Opacity * Style.GetColorAndOpacityTint().A;

			TArray<FSlateVertex> Vertices;
			TArray<SlateIndex> Indices;
			for (const TPair<float, float>& Y : Ys)
			{
				for (const TPair<float, float>& X : Xs)
				{
					FColor Colour = MenuStyle::Panel().ToFColor(true);
					Colour.A = static_cast<uint8>(FMath::RoundToInt(255.f * Alpha * X.Value * Y.Value));
					Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(ToScreen, FVector2f(X.Key, Y.Key), FVector2f(0.5f, 0.5f), Colour));
				}
			}
			for (int32 Row = 0; Row + 1 < Ys.Num(); ++Row)
			{
				for (int32 Column = 0; Column + 1 < Xs.Num(); ++Column)
				{
					const SlateIndex A = Row * Xs.Num() + Column;
					const SlateIndex B = A + Xs.Num();
					Indices.Append({ A, static_cast<SlateIndex>(A + 1), B, B, static_cast<SlateIndex>(A + 1), static_cast<SlateIndex>(B + 1) });
				}
			}
			const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"));
			FSlateDrawElement::MakeCustomVerts(Out, Layer, White, Vertices, Indices, nullptr, 0, 0);
			return Layer;
		}

	private:
		FMargin Fade;
		float Opacity = 1.f;
	};
}

TSharedRef<SWidget> MenuWidgets::Heading(const FText& Text)
{
	return SNew(STextBlock)
		.Text(Text)
		.Font(MenuStyle::Cinzel(24.f, /*bBold*/ true))
		.ColorAndOpacity(MenuStyle::TextColor())
		.Margin(FMargin(0.f, 0.f, 0.f, 8.f));
}

TSharedRef<SWidget> MenuWidgets::Row(const FText& Label, const TSharedRef<SWidget>& Control, float Height)
{
	return SNew(SBox)
		.HeightOverride(Height)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(290.f)
				[
					SNew(STextBlock).Text(Label).Font(MenuStyle::Cinzel(17.f)).ColorAndOpacity(MenuStyle::TextColor())
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(380.f)[Control]
			]
		];
}

TSharedRef<SWidget> MenuWidgets::SoftPanel(const TSharedRef<SWidget>& Content, const FMargin& Fade, float Opacity)
{
	return SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SMenuShade).Fade(Fade).Opacity(Opacity)]
		+ SOverlay::Slot().Padding(Fade)[Content];
}

TSharedRef<SWidget> MenuWidgets::Entry(const TAttribute<FText>& Label, FSimpleDelegate OnClicked, float FontSize, const TAttribute<bool>& Enabled, const FMargin& Padding, bool bSlides)
{
	// 0 as it stands, 1 fully under the mouse; eased where it is read, once a frame.
	const TSharedRef<float> Lit = MakeShared<float>(0.f);
	TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(Padding)
		.IsEnabled(Enabled)
		.OnClicked_Lambda([OnClicked]()
		{
			OnClicked.ExecuteIfBound();
			return FReply::Handled();
		});

	TWeakPtr<SButton> WeakButton = Button;
	Button->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([WeakButton, Lit, bSlides]()
	{
		const TSharedPtr<SButton> Pinned = WeakButton.Pin();
		const bool bOn = Pinned.IsValid() && Pinned->IsEnabled() && (Pinned->IsHovered() || Pinned->HasKeyboardFocus() || FCString::Stristr(FCommandLine::Get(), TEXT("-MenuShot=hover")));
		*Lit = FMath::FInterpTo(*Lit, bOn ? 1.f : 0.f, FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.05f), 9.f);
		return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FVector2f(bSlides ? 14.f * *Lit : 0.f, 0.f)));
	}));
	Button->SetContent(SNew(STextBlock)
		.Text(Label)
		.Font(MenuStyle::Cinzel(FontSize))
		.ColorAndOpacity_Lambda([WeakButton, Lit]()
		{
			const TSharedPtr<SButton> Pinned = WeakButton.Pin();
			if (!Pinned.IsValid() || !Pinned->IsEnabled())
			{
				return FSlateColor(MenuStyle::TextDisabled());
			}
			return FSlateColor(FMath::Lerp(MenuStyle::TextColor(), MenuStyle::TextHover(), *Lit));
		}));

	return SNew(SOverlay)
		+ SOverlay::Slot()[Button]
		+ SOverlay::Slot()
		[
			SNew(SMenuEdge)
			.Lit_Lambda([Lit]() { return *Lit; })
			.Pressed_Lambda([WeakButton]() { const TSharedPtr<SButton> Pinned = WeakButton.Pin(); return Pinned.IsValid() && Pinned->IsPressed(); })
			.Outset(FVector2f(FMath::Max(0.f, 14.f - Padding.Left), FMath::Max(0.f, 4.f - Padding.Top)))
		];
}
