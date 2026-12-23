#include "SOptionsMenu.h"
#include "MenuStyle.h"
#include "MenuWidgets.h"
#include "../Gameplay/InvestigationSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "UnrealClient.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Options"

namespace
{
	constexpr float OptionsLabelWidth = 290.f;
	constexpr float OptionsControlWidth = 380.f;

	FText OptionsPercent(float Value)
	{
		return FText::Format(LOCTEXT("Percent", "{0}%"), FMath::RoundToInt(Value * 100.f));
	}

	/** The mouse's speed on its slider: a quarter to four times, itself in the middle. */
	float OptionsMousePosition(float Sensitivity)
	{
		return FMath::Loge(Sensitivity / 0.25f) / FMath::Loge(16.f);
	}

	/** A plain line with a handle big enough to take hold of. */
	const FSliderStyle& OptionsSliderStyle()
	{
		static const FSliderStyle Style = []
		{
			FSlateBrush Handle = *FCoreStyle::Get().GetBrush("WhiteBrush");
			Handle.ImageSize = FVector2f(10.f, 24.f);
			const FSlateBrush Line = *FCoreStyle::Get().GetBrush("WhiteBrush");
			return FSliderStyle().SetNormalBarImage(Line).SetHoveredBarImage(Line).SetDisabledBarImage(Line)
				.SetNormalThumbImage(Handle).SetHoveredThumbImage(Handle).SetDisabledThumbImage(Handle).SetBarThickness(3.f);
		}();
		return Style;
	}

	FIntPoint OptionsWindowSize()
	{
		return GSystemResolution.ResX > 0 ? FIntPoint(GSystemResolution.ResX, GSystemResolution.ResY) : FIntPoint(1280, 720);
	}
}

void SOptionsMenu::Construct(const FArguments& InArgs)
{
	UInvestigationSettings* S = &UInvestigationSettings::Get();
	const auto OnOff = [](bool bOn) { return bOn ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off"); };
	const FMargin Below(0.f, 26.f, 0.f, 0.f);

	ChildSlot
	[
		SNew(SVerticalBox)

		+ SVerticalBox::Slot().AutoHeight()[Heading(LOCTEXT("Sound", "Sound"))]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("Master", "Volume"), Slider([S] { return S->MasterVolume; }, [S](float V) { S->MasterVolume = V; },
				[S] { return OptionsPercent(S->MasterVolume); }, TEXT("item_key_1")))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("Storm", "Rain and thunder"), Slider([S] { return S->StormVolume; }, [S](float V) { S->StormVolume = V; },
				[S] { return OptionsPercent(S->StormVolume); }, TEXT("thunder_far_1")))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("Horror", "Horror sounds"), Slider([S] { return S->HorrorVolume; }, [S](float V) { S->HorrorVolume = V; },
				[S] { return OptionsPercent(S->HorrorVolume); }, TEXT("horror_book")))
		]

		+ SVerticalBox::Slot().AutoHeight().Padding(Below)[Heading(LOCTEXT("Picture", "Picture"))]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("Brightness", "Brightness"), Slider([S] { return S->Brightness; }, [S](float V) { S->Brightness = V; },
				[S] { return OptionsPercent(S->Brightness); }))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("Graphics", "Graphics"), Choice([S]
			{
				const FText Names[] = { LOCTEXT("Low", "Low"), LOCTEXT("Medium", "Medium"), LOCTEXT("High", "High") };
				return Names[static_cast<int32>(S->GetGraphicsLevel())];
			},
			[S](int32 Step)
			{
				S->GraphicsLevel = FMath::Clamp(static_cast<int32>(S->GetGraphicsLevel()) + Step, 0, 2);
				S->ApplyGraphics();
			}))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("Display", "Display"), Choice(
				[] { return UInvestigationSettings::IsFullscreen() ? LOCTEXT("Fullscreen", "Full screen") : LOCTEXT("Windowed", "Window"); },
				[S](int32)
				{
					const TArray<FIntPoint> Sizes = UInvestigationSettings::GetWindowSizes();
					S->ApplyDisplay(!UInvestigationSettings::IsFullscreen(), Sizes.Last());
				}))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("WindowSize", "Window size"), Choice([]
			{
				const FIntPoint Now = OptionsWindowSize();
				return FText::FromString(FString::Printf(TEXT("%d x %d"), Now.X, Now.Y));
			},
			[S](int32 Step)
			{
				// The next one up or down from what it is, whatever that is.
				const TArray<FIntPoint> Sizes = UInvestigationSettings::GetWindowSizes();
				const int32 Now = OptionsWindowSize().X;
				const int32 Next = Step > 0 ? Sizes.IndexOfByPredicate([Now](const FIntPoint& Size) { return Size.X > Now; })
					: Sizes.FindLastByPredicate([Now](const FIntPoint& Size) { return Size.X < Now; });
				if (Next != INDEX_NONE)
				{
					S->ApplyDisplay(false, Sizes[Next]);
				}
			},
			[] { return !UInvestigationSettings::IsFullscreen(); }))
		]

		+ SVerticalBox::Slot().AutoHeight().Padding(Below)[Heading(LOCTEXT("Controls", "Controls and text"))]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("Mouse", "Mouse speed"), Slider([S] { return OptionsMousePosition(S->MouseSensitivity); },
				[S](float V) { S->MouseSensitivity = 0.25f * FMath::Pow(16.f, V); },
				[S] { return FText::FromString(FString::Printf(TEXT("%.2f"), S->MouseSensitivity)); }))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("Invert", "Invert mouse"), Choice([S, OnOff] { return OnOff(S->bInvertMouse); }, [S](int32) { S->bInvertMouse = !S->bInvertMouse; }))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("Crouch", "Crouch (C)"), Choice([S] { return S->bHoldToCrouch ? LOCTEXT("Hold", "Hold down") : LOCTEXT("Press", "Press once"); },
				[S](int32) { S->bHoldToCrouch = !S->bHoldToCrouch; }))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Row(LOCTEXT("Thoughts", "Thoughts"), Choice([S] { return S->bLargeThoughts ? LOCTEXT("Large", "Large") : LOCTEXT("Normal", "Normal"); },
				[S](int32) { S->bLargeThoughts = !S->bLargeThoughts; }))
		]

		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 34.f, 0.f, 0.f).HAlign(HAlign_Left)
		[
			MenuWidgets::Entry(LOCTEXT("Back", "Back"), InArgs._OnBack)
		]
	];
}

TSharedRef<SWidget> SOptionsMenu::Heading(const FText& Text)
{
	return SNew(STextBlock)
		.Text(Text)
		.Font(MenuStyle::Cinzel(24.f, /*bBold*/ true))
		.ColorAndOpacity(MenuStyle::TextColor())
		.Margin(FMargin(0.f, 0.f, 0.f, 8.f));
}

TSharedRef<SWidget> SOptionsMenu::Row(const FText& Label, TSharedRef<SWidget> Control)
{
	return SNew(SBox)
		.HeightOverride(42.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(OptionsLabelWidth)
				[
					SNew(STextBlock).Text(Label).Font(MenuStyle::Cinzel(17.f)).ColorAndOpacity(MenuStyle::TextColor())
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(OptionsControlWidth)[Control]
			]
		];
}

TSharedRef<SWidget> SOptionsMenu::Slider(TFunction<float()> Position, TFunction<void(float)> Set, TFunction<FText()> Value, const TCHAR* Sample)
{
	const auto LetGo = [Sample]()
	{
		UInvestigationSettings& Settings = UInvestigationSettings::Get();
		Settings.SaveSettings();
		if (!Sample || !GEngine || !GEngine->GameViewport)
		{
			return;
		}
		if (USoundBase* Wave = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sounds/%s.%s"), Sample, Sample)))
		{
			const FString Name(Sample);
			const float Gain = Name.StartsWith(TEXT("thunder")) ? Settings.GetStormGain() : Name.StartsWith(TEXT("horror")) ? Settings.GetHorrorGain() : 1.f;
			// As a UI sound: the house is paused behind this.
			UGameplayStatics::PlaySound2D(GEngine->GameViewport->GetWorld(), Wave, 0.7f * Gain, 1.f, 0.f, nullptr, nullptr, /*bIsUISound*/ true);
		}
	};
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(SSlider)
			.Value_Lambda([Position] { return Position(); })
			.StepSize(0.05f)
			.MouseUsesStep(true)
			.Style(&OptionsSliderStyle())
			.SliderBarColor(FLinearColor(0.22f, 0.215f, 0.20f))
			.SliderHandleColor(MenuStyle::TextColor())
			.OnValueChanged_Lambda([Set](float V)
			{
				Set(V);
				UInvestigationSettings::Get().ApplyGame();
			})
			.OnMouseCaptureEnd_Lambda(LetGo)
			.OnControllerCaptureEnd_Lambda(LetGo)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18.f, 0.f, 0.f, 0.f)
		[
			SNew(SBox).WidthOverride(70.f).HAlign(HAlign_Right)
			[
				SNew(STextBlock).Text_Lambda([Value] { return Value(); }).Font(MenuStyle::Cinzel(16.f)).ColorAndOpacity(MenuStyle::TextColor())
			]
		];
}

TSharedRef<SWidget> SOptionsMenu::Choice(TFunction<FText()> Value, TFunction<void(int32)> Step, TFunction<bool()> Enabled)
{
	const TAttribute<bool> IsOn = TAttribute<bool>::CreateLambda([Enabled] { return !Enabled || Enabled(); });
	const auto Arrow = [&](const TCHAR* Sign, int32 By)
	{
		return MenuWidgets::Entry(FText::FromString(Sign), FSimpleDelegate::CreateLambda([Step, By]
		{
			Step(By);
			UInvestigationSettings::Get().ApplyGame();
			UInvestigationSettings::Get().SaveSettings();
		}), 18.f, IsOn, FMargin(16.f, 5.f), /*bSlides*/ false);
	};
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(TEXT("<"), -1)]
		+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text_Lambda([Value] { return Value(); })
			.Font(MenuStyle::Cinzel(17.f))
			.ColorAndOpacity_Lambda([IsOn] { return FSlateColor(IsOn.Get() ? MenuStyle::TextColor() : MenuStyle::TextDisabled()); })
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(TEXT(">"), 1)];
}

#undef LOCTEXT_NAMESPACE
