#include "SControlsPage.h"
#include "MenuStyle.h"
#include "MenuWidgets.h"
#include "../Gameplay/InvestigationSettings.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Controls"

/** Listens to the keys and the mouse before anything else does, and takes nothing from it. */
class FControlsHeld : public IInputProcessor
{
public:
	bool IsDown(const FKey& Key) const { return Down.Contains(Key); }
	bool IsMouseMoving() const { return FPlatformTime::Seconds() - MovedAt < 0.12; }
	/** 1 for a wheel turned away just now, -1 for one turned back, 0 for one at rest. */
	int32 GetWheel() const { return FPlatformTime::Seconds() - TurnedAt < 0.25 ? Turned : 0; }

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
	{
		// A key let go in another window is never heard of here.
		const bool bActive = SlateApp.IsActive();
		if (bWasActive && !bActive)
		{
			Down.Empty();
		}
		bWasActive = bActive;
	}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
	{
		Down.Add(Event.GetKey());
		return false;
	}
	virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
	{
		Down.Remove(Event.GetKey());
		return false;
	}
	virtual bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent& Event) override
	{
		if (!Event.GetCursorDelta().IsNearlyZero())
		{
			MovedAt = FPlatformTime::Seconds();
		}
		return false;
	}
	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication&, const FPointerEvent& Wheel, const FPointerEvent*) override
	{
		if (Wheel.GetWheelDelta() != 0.f)
		{
			Turned = Wheel.GetWheelDelta() > 0.f ? 1 : -1;
			TurnedAt = FPlatformTime::Seconds();
		}
		return false;
	}
	virtual const TCHAR* GetDebugName() const override { return TEXT("ControlsPage"); }

private:
	TSet<FKey> Down;
	double MovedAt = -1.0;
	double TurnedAt = -1.0;
	int32 Turned = 0;
	bool bWasActive = false;
};

namespace
{
	constexpr float ControlsKeySize = 36.f;
	constexpr float ControlsKeyGap = 5.f;

	FLinearColor ControlsLine() { return MenuStyle::TextColor() * FLinearColor(0.55f, 0.55f, 0.55f, 1.f); }

	float ControlsEase(float Now, bool bOn, float Step) { return FMath::FInterpTo(Now, bOn ? 1.f : 0.f, FMath::Min(Step, 0.05f), bOn ? 30.f : 10.f); }

	void ControlsBox(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& At, const FVector2f& Size, const FSlateBrush& Brush, const FLinearColor& Tint)
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(At)), &Brush, ESlateDrawEffect::None, Tint * Brush.TintColor.GetSpecifiedColor());
	}

	/** One key of a keyboard: a cap on a darker foot, which fills with light and sinks when it is pressed. */
	class SControlsKey : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SControlsKey) : _Width(ControlsKeySize) {}
			SLATE_ARGUMENT(FKey, Key)
			SLATE_ARGUMENT(FText, Name)
			SLATE_ARGUMENT(float, Width)
			SLATE_ARGUMENT(TSharedPtr<FControlsHeld>, Held)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Key = InArgs._Key;
			Name = InArgs._Name;
			Width = InArgs._Width;
			Held = InArgs._Held;
			SetVisibility(EVisibility::HitTestInvisible);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Width, ControlsKeySize); }

		virtual void Tick(const FGeometry&, const double, const float Step) override { Lit = ControlsEase(Lit, Held->IsDown(Key), Step); }

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			static const FSlateRoundedBoxBrush Foot(FLinearColor(0.012f, 0.012f, 0.012f), 6.f, ControlsLine() * FLinearColor(0.5f, 0.5f, 0.5f, 1.f), 1.f);
			static const FSlateRoundedBoxBrush Cap(FLinearColor(0.035f, 0.034f, 0.032f), 6.f, ControlsLine(), 1.2f);
			static const FSlateRoundedBoxBrush Light(MenuStyle::TextColor(), 6.f);
			const FLinearColor Tint = Style.GetColorAndOpacityTint();
			const FVector2f CapSize(Width, ControlsKeySize - 4.f);
			const FVector2f At(0.f, 3.f * Lit);
			ControlsBox(Out, Layer, Geometry, FVector2f(0.f, 4.f), CapSize, Foot, Tint);
			ControlsBox(Out, Layer + 1, Geometry, At, CapSize, Cap, Tint);
			ControlsBox(Out, Layer + 2, Geometry, At, CapSize, Light, Tint * FLinearColor(1.f, 1.f, 1.f, Lit));

			const FSlateFontInfo Font = MenuStyle::Cinzel(14.f, /*bBold*/ true);
			const FVector2f TextSize(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Name, Font));
			FSlateDrawElement::MakeText(Out, Layer + 3, Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(At + (CapSize - TextSize) * 0.5f)),
				Name, Font, ESlateDrawEffect::None, Tint * FMath::Lerp(MenuStyle::TextColor(), MenuStyle::Panel(), Lit));
			return Layer + 3;
		}

	private:
		FKey Key;
		FText Name;
		float Width = ControlsKeySize;
		TSharedPtr<FControlsHeld> Held;
		float Lit = 0.f;
	};

	/** The mouse, with arrows for how it is used: to its sides for moving it, up and down for its wheel. */
	class SControlsMouse : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SControlsMouse) : _Wheel(false) {}
			SLATE_ARGUMENT(bool, Wheel)
			SLATE_ARGUMENT(TSharedPtr<FControlsHeld>, Held)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			bWheel = InArgs._Wheel;
			Held = InArgs._Held;
			SetVisibility(EVisibility::HitTestInvisible);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(76.f, 38.f); }

		virtual void Tick(const FGeometry&, const double, const float Step) override
		{
			First = ControlsEase(First, bWheel ? Held->GetWheel() > 0 : Held->IsMouseMoving(), Step);
			Second = ControlsEase(Second, bWheel ? Held->GetWheel() < 0 : Held->IsMouseMoving(), Step);
		}

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			static const FSlateRoundedBoxBrush Body(FLinearColor(0.035f, 0.034f, 0.032f), 12.5f, ControlsLine(), 1.2f);
			static const FSlateRoundedBoxBrush Light(MenuStyle::TextColor(), 12.5f);
			static const FSlateRoundedBoxBrush Wheel(FLinearColor::White, 2.f);
			const FLinearColor Tint = Style.GetColorAndOpacityTint();
			const FVector2f Size(25.f, 38.f);
			const FVector2f At((FVector2f(Geometry.GetLocalSize()) - Size) * 0.5f);
			const FVector2f Middle = At + Size * 0.5f;
			const float Lit = FMath::Max(First, Second);
			const auto Line = [&](TArray<FVector2f> Points, const FLinearColor& Colour, float Thickness)
			{
				FSlateDrawElement::MakeLines(Out, Layer + 2, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Tint * Colour, true, Thickness);
			};
			const auto Arrow = [&](const FVector2f& Tip, const FVector2f& Way, float On)
			{
				const FVector2f Back = Tip - Way * 6.f;
				const FVector2f Side(Way.Y * 7.f, Way.X * 7.f);
				Line({ Back + Side, Tip, Back - Side }, FMath::Lerp(ControlsLine(), MenuStyle::TextHover(), On), 2.f + 0.8f * On);
			};

			ControlsBox(Out, Layer, Geometry, At, Size, Body, Tint);
			if (!bWheel)
			{
				ControlsBox(Out, Layer + 1, Geometry, At, Size, Light, Tint * FLinearColor(1.f, 1.f, 1.f, Lit));
			}
			const FLinearColor Inside = bWheel ? ControlsLine() : FMath::Lerp(ControlsLine(), MenuStyle::Panel(), Lit);
			const float Seam = At.Y + 15.f;
			Line({ FVector2f(At.X + 1.f, Seam), FVector2f(At.X + Size.X - 1.f, Seam) }, Inside, 1.f);
			Line({ FVector2f(Middle.X, At.Y + 1.f), FVector2f(Middle.X, Seam) }, Inside, 1.f);
			const FVector2f WheelSize = bWheel ? FVector2f(5.f, 11.f) : FVector2f(4.f, 8.f);
			ControlsBox(Out, Layer + 3, Geometry, FVector2f(Middle.X - WheelSize.X * 0.5f, At.Y + 8.f - WheelSize.Y * 0.5f), WheelSize, Wheel,
				Tint * (bWheel ? FMath::Lerp(MenuStyle::TextColor(), MenuStyle::TextHover(), Lit) : Inside));

			if (bWheel)
			{
				Arrow(FVector2f(Middle.X + 26.f, Middle.Y - 11.f), FVector2f(0.f, -1.f), First);
				Arrow(FVector2f(Middle.X + 26.f, Middle.Y + 11.f), FVector2f(0.f, 1.f), Second);
			}
			else
			{
				Arrow(FVector2f(Middle.X - 28.f, Middle.Y), FVector2f(-1.f, 0.f), First);
				Arrow(FVector2f(Middle.X + 28.f, Middle.Y), FVector2f(1.f, 0.f), Second);
			}
			return Layer + 3;
		}

	private:
		bool bWheel = false;
		TSharedPtr<FControlsHeld> Held;
		float First = 0.f;
		float Second = 0.f;
	};

	/** Things side by side, a key's gap apart. */
	TSharedRef<SWidget> ControlsInRow(const TArray<TSharedRef<SWidget>>& Things, float Gap = ControlsKeyGap)
	{
		const TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);
		for (int32 i = 0; i < Things.Num(); ++i)
		{
			Box->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, i + 1 < Things.Num() ? Gap : 0.f, 0.f)[Things[i]];
		}
		return Box;
	}

	TSharedRef<SWidget> ControlsWord(const TAttribute<FText>& Text)
	{
		// With nothing to say it takes no room either, nor does the gap after it.
		return SNew(STextBlock).Text(Text).Font(MenuStyle::Cinzel(15.f)).ColorAndOpacity(MenuStyle::TextColor())
			.Visibility_Lambda([Text] { return Text.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; });
	}
}

void SControlsPage::Construct(const FArguments& InArgs)
{
	Held = MakeShared<FControlsHeld>();
	FSlateApplication::Get().RegisterInputPreProcessor(Held);

	// The keys are bound in ADetectiveCharacter::BuildInputActions; README.md has the same list.
	const auto Key = [this](const FKey& Is, const FText& Name, float Width = ControlsKeySize) -> TSharedRef<SWidget>
	{
		return SNew(SControlsKey).Key(Is).Name(Name).Width(Width).Held(Held);
	};
	const auto Mouse = [this](bool bWheel) -> TSharedRef<SWidget> { return SNew(SControlsMouse).Wheel(bWheel).Held(Held); };

	const TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
	const auto Heading = [&Page](const FText& Text)
	{
		Page->AddSlot().AutoHeight().Padding(0.f, Page->NumSlots() > 0 ? 26.f : 0.f, 0.f, 0.f)[MenuWidgets::Heading(Text)];
	};
	const auto Row = [&Page](const FText& Does, const TSharedRef<SWidget>& With, float Height = 49.f)
	{
		Page->AddSlot().AutoHeight()[MenuWidgets::Row(Does, SNew(SBox).HAlign(HAlign_Center)[With], Height)];
	};

	Heading(LOCTEXT("Moving", "Moving"));
	Row(LOCTEXT("Walk", "Walk"),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Key(EKeys::W, LOCTEXT("W", "W"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, ControlsKeyGap, 0.f, 0.f)
		[
			ControlsInRow({ Key(EKeys::A, LOCTEXT("A", "A")), Key(EKeys::S, LOCTEXT("S", "S")), Key(EKeys::D, LOCTEXT("D", "D")) })
		], 2.f * ControlsKeySize + 14.f);
	Row(LOCTEXT("Look", "Look round"), Mouse(false));
	Row(LOCTEXT("Crouch", "Crouch"), ControlsInRow({
		// As it is set in Options.
		ControlsWord(TAttribute<FText>::CreateLambda([] { return UInvestigationSettings::Get().bHoldToCrouch ? LOCTEXT("Hold", "Hold") : FText::GetEmpty(); })),
		Key(EKeys::C, LOCTEXT("C", "C")), ControlsWord(LOCTEXT("Or", "or")), Key(EKeys::LeftControl, LOCTEXT("Ctrl", "Ctrl"), 66.f) }, 12.f));

	Heading(LOCTEXT("Searching", "Searching"));
	Row(LOCTEXT("Use", "Open, pick up, use"), Key(EKeys::E, LOCTEXT("E", "E")));
	Row(LOCTEXT("Turn", "Turn what you hold"), Mouse(false));
	Row(LOCTEXT("Closer", "Bring it closer"), Mouse(true));
	Row(LOCTEXT("Lantern", "Lantern on and off"), Key(EKeys::L, LOCTEXT("L", "L")));
	Row(LOCTEXT("Inventory", "Inventory"), Key(EKeys::Tab, LOCTEXT("Tab", "Tab"), 66.f));

	Heading(LOCTEXT("Game", "Game"));
	Row(LOCTEXT("Pause", "Pause, step back"), Key(EKeys::Escape, LOCTEXT("Esc", "Esc"), 66.f));
	Row(LOCTEXT("Skip", "Skip a film"), ControlsInRow({ ControlsWord(LOCTEXT("Hold", "Hold")), Key(EKeys::E, LOCTEXT("E", "E")) }, 12.f));

	Page->AddSlot().AutoHeight().Padding(0.f, 30.f, 0.f, 0.f).HAlign(HAlign_Left)
	[
		MenuWidgets::Entry(LOCTEXT("Back", "Back"), InArgs._OnBack)
	];

	ChildSlot[Page];
}

SControlsPage::~SControlsPage()
{
	if (Held.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Held);
	}
}

#undef LOCTEXT_NAMESPACE
