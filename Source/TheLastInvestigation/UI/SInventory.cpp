#include "SInventory.h"
#include "MenuStyle.h"
#include "../Gameplay/DetectiveCharacter.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Inventory"

void SInventory::Construct(const FArguments& InArgs)
{
	Character = InArgs._Character;
	SetVisibility(EVisibility::HitTestInvisible);
	SetCanTick(true);

	TWeakObjectPtr<ADetectiveCharacter> Weak = Character;
	const FLinearColor Plate = MenuStyle::Panel();

	ChildSlot
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Center)
	.Padding(FMargin(90.f, 0.f, 0.f, 60.f))
	[
		SNew(SBorder)
		.Visibility_Lambda([Weak]()
		{
			const ADetectiveCharacter* C = Weak.Get();
			return C && C->IsInventoryOpen() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(Plate.R, Plate.G, Plate.B, 0.8f))
		.Padding(FMargin(34.f, 26.f, 34.f, 30.f))
		[
			SNew(SBox)
			.WidthOverride(400.f)
			[
				SAssignNew(List, SVerticalBox)
			]
		]
	];
}

void SInventory::Rebuild()
{
	const ADetectiveCharacter* C = Character.Get();
	List->ClearChildren();
	const TArray<FCarriedItem>& Items = C->GetCarried();
	if (Items.Num() == 0)
	{
		List->AddSlot().AutoHeight()
		[
			SNew(STextBlock)
			.Font(MenuStyle::Cinzel(20.f))
			.ColorAndOpacity(FSlateColor(MenuStyle::TextDisabled()))
			.Text(LOCTEXT("Empty", "Nothing yet"))
		];
		return;
	}
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const bool bChosen = i == C->GetInventoryIndex();
		List->AddSlot().AutoHeight().Padding(0.f, i ? 10.f : 0.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Fill).Padding(0.f, 3.f, 14.f, 3.f)
			[
				SNew(SBox).WidthOverride(3.f)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(bChosen ? MenuStyle::TextColor() : FLinearColor::Transparent)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(STextBlock)
				.Font(MenuStyle::Cinzel(bChosen ? 23.f : 19.f))
				.ColorAndOpacity(FSlateColor(bChosen ? MenuStyle::TextHover() : MenuStyle::TextDisabled() * 1.6f))
				.AutoWrapText(true)
				.Text(Items[i].Name)
			]
		];
		if (bChosen)
		{
			List->AddSlot().AutoHeight().Padding(17.f, 2.f, 0.f, 6.f)
			[
				SNew(STextBlock)
				.Font(MenuStyle::HandFont(27.f))
				.ColorAndOpacity(FSlateColor(MenuStyle::TextColor()))
				.AutoWrapText(true)
				.Text(Items[i].Line)
			];
		}
	}
}

void SInventory::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	const ADetectiveCharacter* C = Character.Get();
	if (!C || !C->IsInventoryOpen())
	{
		return;
	}
	if (ShownCount != C->GetCarried().Num() || ShownIndex != C->GetInventoryIndex() || ShownRevision != C->GetCarriedRevision())
	{
		ShownCount = C->GetCarried().Num();
		ShownIndex = C->GetInventoryIndex();
		ShownRevision = C->GetCarriedRevision();
		Rebuild();
	}
}

#undef LOCTEXT_NAMESPACE
