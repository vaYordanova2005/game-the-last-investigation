#include "SCodeKeypad.h"
#include "MenuStyle.h"
#include "../Gameplay/DetectiveCharacter.h"
#include "../Gameplay/CodeEntryInterface.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float KeypadKeySize = 92.f;
	constexpr float KeypadKeyGap = 14.f;

	/** The plate: black lacquer like the study door, a dull gilt rim (the study's gilt, dusty). */
	FLinearColor KeypadPlate() { return FLinearColor(0.012f, 0.011f, 0.010f, 0.97f); }
	FLinearColor KeypadRim() { return FLinearColor(0.20f, 0.15f, 0.07f, 0.97f); }
	FLinearColor KeypadKeyFace(float Lit) { return FLinearColor::LerpUsingHSV(FLinearColor(0.035f, 0.033f, 0.030f, 1.f), FLinearColor(0.16f, 0.13f, 0.08f, 1.f), Lit); }
	/** The backlight behind the keys' figures, nearly dead: a faint warm amber. */
	FLinearColor KeypadFigure(float Lit) { return FLinearColor(0.42f + 0.5f * Lit, 0.34f + 0.45f * Lit, 0.20f + 0.35f * Lit, 0.85f); }

	TSharedRef<SWidget> KeypadFill(const TAttribute<FSlateColor>& Colour, const TSharedRef<SWidget>& Content, const FMargin& Padding = FMargin(0.f))
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Colour)
			.Padding(Padding)
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Fill)
			[
				Content
			];
	}

	FText KeypadLabel(int32 Key)
	{
		if (Key == ADetectiveCharacter::KeypadEraseKey)
		{
			return FText::FromString(TEXT("<"));
		}
		if (Key == ADetectiveCharacter::KeypadEnterKey)
		{
			return FText::FromString(TEXT("OK"));
		}
		return FText::AsNumber(Key == 10 ? 0 : Key + 1);
	}
}

void SCodeKeypad::Construct(const FArguments& InArgs)
{
	Character = InArgs._Character;
	SetVisibility(EVisibility::HitTestInvisible);
	TWeakObjectPtr<ADetectiveCharacter> Weak = Character;

	TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(KeypadKeyGap * 0.5f));
	for (int32 Key = 0; Key < ADetectiveCharacter::KeypadKeys; ++Key)
	{
		auto Lit = [Weak, Key]()
		{
			const ADetectiveCharacter* C = Weak.Get();
			return C && C->GetKeypadLastKey() == Key ? C->GetKeypadPressGlow() : 0.f;
		};
		auto Picked = [Weak, Key]()
		{
			const ADetectiveCharacter* C = Weak.Get();
			return C && C->GetKeypadPick() == Key;
		};
		Grid->AddSlot(Key % 3, Key / 3)
		[
			SNew(SBox).WidthOverride(KeypadKeySize).HeightOverride(KeypadKeySize * 0.78f)
			[
				// The ring round the picked key, then the key's own edge, then its face.
				KeypadFill(TAttribute<FSlateColor>::CreateLambda([Picked]()
				{
					return FSlateColor(Picked() ? FLinearColor(0.55f, 0.42f, 0.18f, 1.f) : FLinearColor(0.f, 0.f, 0.f, 0.f));
				}),
				KeypadFill(FSlateColor(FLinearColor(0.07f, 0.06f, 0.05f, 1.f)),
					KeypadFill(TAttribute<FSlateColor>::CreateLambda([Lit]() { return FSlateColor(KeypadKeyFace(Lit())); }),
						SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(KeypadLabel(Key))
							.Font(MenuStyle::Cinzel(Key == ADetectiveCharacter::KeypadEnterKey ? 26.f : 36.f, true))
							.ColorAndOpacity_Lambda([Lit]() { return FSlateColor(KeypadFigure(Lit())); })
						]),
					FMargin(2.f)),
				FMargin(3.f))
			]
		];
	}

	// The display: a dot for every digit typed, a dash for every one still to come.
	auto DisplayText = [Weak]() -> FText
	{
		const ADetectiveCharacter* C = Weak.Get();
		if (!C)
		{
			return FText::GetEmpty();
		}
		const ICodeEntryInterface* Entry = Cast<ICodeEntryInterface>(C->GetCodeEntryTarget());
		const int32 Length = Entry ? Entry->GetCodeLength() : 4;
		FString Text;
		for (int32 i = 0; i < Length; ++i)
		{
			if (i > 0)
			{
				Text += TEXT("  ");
			}
			Text += i < C->GetCodeEntryDigits().Num() ? TEXT("*") : TEXT("-");
		}
		return FText::FromString(Text);
	};
	auto DisplayGlass = [Weak]()
	{
		const ADetectiveCharacter* C = Weak.Get();
		const float Wrong = C ? C->GetCodeEntryShake() : 0.f;
		const float Right = C ? C->GetCodeEntryAccept() : 0.f;
		// A dead backlight, nearly black green; red on a wrong code, green on the right one.
		FLinearColor Glass(0.012f, 0.02f, 0.016f, 1.f);
		Glass = FMath::Lerp(Glass, FLinearColor(0.32f, 0.02f, 0.015f, 1.f), FMath::Min(Wrong * 1.6f, 1.f));
		Glass = FMath::Lerp(Glass, FLinearColor(0.03f, 0.26f, 0.07f, 1.f), FMath::Min(Right * 2.f, 1.f));
		return FSlateColor(Glass);
	};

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
			return C && C->IsKeypadOpen() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SBox)
			.RenderTransform_Lambda([Weak]()
			{
				// A wrong code: a small jolt, the plate is screwed to a door.
				const ADetectiveCharacter* C = Weak.Get();
				const float Shake = C ? C->GetCodeEntryShake() : 0.f;
				const float Offset = FMath::Sin(static_cast<float>(FPlatformTime::Seconds()) * 60.f) * 5.f * Shake * Shake;
				return FSlateRenderTransform(FVector2D(Offset, 0.f));
			})
			[
				KeypadFill(FSlateColor(KeypadRim()),
					KeypadFill(FSlateColor(KeypadPlate()),
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(KeypadKeyGap * 0.5f, 6.f, KeypadKeyGap * 0.5f, 22.f))
						[
							SNew(SBox).HeightOverride(84.f)
							[
								KeypadFill(FSlateColor(FLinearColor(0.05f, 0.045f, 0.04f, 1.f)),
									KeypadFill(TAttribute<FSlateColor>::CreateLambda(DisplayGlass),
										SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
										[
											SNew(STextBlock)
											.Text_Lambda(DisplayText)
											.Font(MenuStyle::Cinzel(44.f, true))
											.ColorAndOpacity_Lambda([Weak]()
											{
												const ADetectiveCharacter* C = Weak.Get();
												const bool bLit = C && (C->GetCodeEntryShake() > 0.f || C->GetCodeEntryAccept() > 0.f);
												return FSlateColor(bLit ? FLinearColor(0.95f, 0.93f, 0.86f, 0.95f) : FLinearColor(0.36f, 0.48f, 0.38f, 0.8f));
											})
										]),
									FMargin(3.f))
							]
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							Grid
						],
						FMargin(26.f, 26.f, 26.f, 30.f)),
					FMargin(4.f))
			]
		]
	];
}
