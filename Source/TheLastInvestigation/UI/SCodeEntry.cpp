#include "SCodeEntry.h"
#include "MenuStyle.h"
#include "../Gameplay/DetectiveCharacter.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float CodeWheelWidth = 96.f;
	constexpr float CodeWheelHeight = 230.f;
	constexpr float CodeWheelGap = 18.f;

	/** The wheels' metal: blackened brass, a shade lighter at the rims. */
	FLinearColor CodeWheelFace() { return FLinearColor(0.028f, 0.024f, 0.019f, 0.96f); }
	FLinearColor CodeWheelRim() { return FLinearColor(0.11f, 0.09f, 0.06f, 0.96f); }
	/** The numbers: off-white like every other word on screen, the neighbours faint. */
	FLinearColor CodeDigitColour(float Alpha) { const FLinearColor C = MenuStyle::TextColor(); return FLinearColor(C.R, C.G, C.B, Alpha); }

	TSharedRef<SWidget> CodeBar(float W, float H, const FLinearColor& Colour)
	{
		return SNew(SBox).WidthOverride(W).HeightOverride(H)
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Colour)
			];
	}
}

void SCodeEntry::Construct(const FArguments& InArgs)
{
	Character = InArgs._Character;
	SetVisibility(EVisibility::HitTestInvisible);

	TWeakObjectPtr<ADetectiveCharacter> Weak = Character;
	auto DigitAt = [Weak](int32 Wheel, int32 Offset) -> FText
	{
		const ADetectiveCharacter* C = Weak.Get();
		if (!C || !C->GetCodeEntryDigits().IsValidIndex(Wheel))
		{
			return FText::GetEmpty();
		}
		return FText::AsNumber(((C->GetCodeEntryDigits()[Wheel] + Offset) % 10 + 10) % 10);
	};

	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Wheel = 0; Wheel < MaxWheels; ++Wheel)
	{
		auto IsPicked = [Weak, Wheel]()
		{
			const ADetectiveCharacter* C = Weak.Get();
			return C && C->GetCodeEntrySlot() == Wheel;
		};
		// The mark over and under the wheel being turned.
		auto Mark = []()
		{
			return CodeBar(CodeWheelWidth * 0.5f, 3.f, CodeDigitColour(0.8f));
		};

		Row->AddSlot()
		.AutoWidth()
		.Padding(FMargin(CodeWheelGap * 0.5f, 0.f))
		[
			SNew(SBox)
			.Visibility_Lambda([Weak, Wheel]()
			{
				const ADetectiveCharacter* C = Weak.Get();
				return C && C->GetCodeEntryDigits().IsValidIndex(Wheel) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 0.f, 0.f, 10.f))
				[
					SNew(SBox).Visibility_Lambda([IsPicked]() { return IsPicked() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
					[
						Mark()
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(CodeWheelRim())
					.Padding(FMargin(3.f, 0.f))
					[
						SNew(SBox)
						.WidthOverride(CodeWheelWidth)
						.HeightOverride(CodeWheelHeight)
						[
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
							.BorderBackgroundColor(CodeWheelFace())
							.Padding(0.f)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().FillHeight(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
								[
									SNew(STextBlock).Text_Lambda([DigitAt, Wheel]() { return DigitAt(Wheel, 1); })
									.Font(MenuStyle::Cinzel(30.f)).ColorAndOpacity(CodeDigitColour(0.22f))
								]
								+ SVerticalBox::Slot().AutoHeight()
								[
									CodeBar(CodeWheelWidth, 1.f, CodeWheelRim())
								]
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 10.f))
								[
									SNew(STextBlock).Text_Lambda([DigitAt, Wheel]() { return DigitAt(Wheel, 0); })
									.Font(MenuStyle::Cinzel(58.f, true))
									.ColorAndOpacity_Lambda([IsPicked]() { return FSlateColor(CodeDigitColour(IsPicked() ? 0.95f : 0.62f)); })
								]
								+ SVerticalBox::Slot().AutoHeight()
								[
									CodeBar(CodeWheelWidth, 1.f, CodeWheelRim())
								]
								+ SVerticalBox::Slot().FillHeight(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
								[
									SNew(STextBlock).Text_Lambda([DigitAt, Wheel]() { return DigitAt(Wheel, -1); })
									.Font(MenuStyle::Cinzel(30.f)).ColorAndOpacity(CodeDigitColour(0.22f))
								]
							]
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 10.f, 0.f, 0.f))
				[
					SNew(SBox).Visibility_Lambda([IsPicked]() { return IsPicked() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
					[
						Mark()
					]
				]
			]
		];
	}

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.62f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Visibility_Lambda([Weak]()
		{
			const ADetectiveCharacter* C = Weak.Get();
			// A keypad (the study door) has its own screen, SCodeKeypad.
			return C && C->IsCodeEntryOpen() && !C->IsKeypadOpen() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SBox)
			.RenderTransform_Lambda([Weak]()
			{
				// A wrong code: the row jerks side to side and settles, like the lock it stands for.
				const ADetectiveCharacter* C = Weak.Get();
				const float Shake = C ? C->GetCodeEntryShake() : 0.f;
				const float Offset = FMath::Sin(static_cast<float>(FPlatformTime::Seconds()) * 55.f) * 12.f * Shake * Shake;
				return FSlateRenderTransform(FVector2D(Offset, 0.f));
			})
			[
				Row
			]
		]
	];
}
