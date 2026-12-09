#include "SNotebook.h"
#include "MenuStyle.h"
#include "../Gameplay/DetectiveCharacter.h"
#include "../Gameplay/NotebookEntries.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Notebook"

namespace
{
	// The baked spread's size and its paper (Tools/make_notebook_art.py: W, H, PAPER).
	constexpr float NotebookSpreadW = 1600.f;
	constexpr float NotebookSpreadH = 1000.f;
	constexpr float NotebookPaperLeft = 70.f;
	constexpr float NotebookPaperTop = 52.f;
	constexpr float NotebookPaperRight = 1530.f;
	constexpr float NotebookPaperBottom = 942.f;
	/** How far the words keep from a page's edges and from the gutter. */
	constexpr float NotebookMargin = 62.f;
	// The drawing's box (make_notebook_art.py: ART_W, ART_H), centred on the left page.
	constexpr float NotebookArtW = 640.f;
	constexpr float NotebookArtH = 800.f;

	FLinearColor NotebookInk(float Alpha = 1.f) { return FLinearColor(0.03f, 0.027f, 0.024f, Alpha); }
	FLinearColor NotebookPencil() { return FLinearColor(0.08f, 0.075f, 0.07f, 0.85f); }
	/** The red of the corner marks: the one colour on the page. */
	FLinearColor NotebookRed() { return FLinearColor(0.42f, 0.035f, 0.025f, 0.95f); }

	/** One red corner mark: an L of two bars, opening towards the text (top-left or bottom-right). */
	TSharedRef<SWidget> NotebookCorner(bool bTopLeft)
	{
		const float Long = 30.f;
		const float Thick = 4.f;
		auto Bar = [](float W, float H)
		{
			return SNew(SBox).WidthOverride(W).HeightOverride(H)
				[
					SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(NotebookRed())
				];
		};
		return SNew(SOverlay)
			+ SOverlay::Slot().HAlign(bTopLeft ? HAlign_Left : HAlign_Right).VAlign(bTopLeft ? VAlign_Top : VAlign_Bottom)
			[
				Bar(Long, Thick)
			]
			+ SOverlay::Slot().HAlign(bTopLeft ? HAlign_Left : HAlign_Right).VAlign(bTopLeft ? VAlign_Top : VAlign_Bottom)
			[
				Bar(Thick, Long)
			];
	}
}

const FSlateBrush* SNotebook::DrawingFor(const TCHAR* Name)
{
	if (!Name)
	{
		return nullptr;
	}
	TSharedPtr<FDrawing>& Drawing = Drawings.FindOrAdd(Name);
	if (!Drawing.IsValid())
	{
		Drawing = MakeShared<FDrawing>();
		Drawing->Texture.Reset(FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("UI") / (FString(Name) + TEXT(".png"))));
		Drawing->Brush.DrawAs = ESlateBrushDrawType::Image;
		Drawing->Brush.ImageSize = FVector2D(NotebookArtW, NotebookArtH);
		if (Drawing->Texture.IsValid())
		{
			Drawing->Brush.SetResourceObject(Drawing->Texture.Get());
		}
	}
	return Drawing->Texture.IsValid() ? &Drawing->Brush : nullptr;
}

void SNotebook::Construct(const FArguments& InArgs)
{
	Character = InArgs._Character;
	SetVisibility(EVisibility::HitTestInvisible);

	const FString Path = FPaths::ProjectContentDir() / TEXT("UI") / TEXT("notebook_spread.png");
	SpreadTexture.Reset(FImageUtils::ImportFileAsTexture2D(Path));
	SpreadBrush.DrawAs = ESlateBrushDrawType::Image;
	SpreadBrush.ImageSize = FVector2D(NotebookSpreadW, NotebookSpreadH);
	if (SpreadTexture.IsValid())
	{
		SpreadBrush.SetResourceObject(SpreadTexture.Get());
	}

	TWeakObjectPtr<ADetectiveCharacter> Weak = Character;
	auto Entry = [Weak]() -> const FNotebookEntry*
	{
		const ADetectiveCharacter* C = Weak.Get();
		if (!C || C->GetNotebookPages().Num() == 0)
		{
			return nullptr;
		}
		const TArray<FName>& Pages = C->GetNotebookPages();
		return NotebookEntries::Find(Pages[FMath::Clamp(C->GetNotebookPage(), 0, Pages.Num() - 1)]);
	};

	const float PageWidth = (NotebookPaperRight - NotebookPaperLeft) * 0.5f;
	const float PageHeight = NotebookPaperBottom - NotebookPaperTop;
	const float TextWidth = PageWidth - NotebookMargin * 2.f;
	const float RightPageLeft = NotebookSpreadW * 0.5f;

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.78f))
		.Padding(FMargin(60.f, 40.f))
		.Visibility_Lambda([Weak]()
		{
			const ADetectiveCharacter* C = Weak.Get();
			return C && C->IsNotebookOpen() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			[
				SNew(SBox)
				.WidthOverride(NotebookSpreadW)
				.HeightOverride(NotebookSpreadH)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SImage).Image(&SpreadBrush)
					]
					// The left page: the drawing of them.
					+ SOverlay::Slot()
					.HAlign(HAlign_Left)
					.VAlign(VAlign_Top)
					.Padding(FMargin(NotebookPaperLeft + (PageWidth - NotebookArtW) * 0.5f, NotebookPaperTop + (PageHeight - NotebookArtH) * 0.5f, 0.f, 0.f))
					[
						SNew(SBox)
						.WidthOverride(NotebookArtW)
						.HeightOverride(NotebookArtH)
						[
							SNew(SImage)
							.Image_Lambda([this, Entry]() -> const FSlateBrush*
							{
								const FNotebookEntry* E = Entry();
								const FSlateBrush* Brush = E ? DrawingFor(E->Illustration) : nullptr;
								return Brush ? Brush : FCoreStyle::Get().GetBrush("NoBrush");
							})
						]
					]
					// The right page: their name between red corner marks, the page about them, and
					// at its foot the keys and which page this is.
					+ SOverlay::Slot()
					.Padding(FMargin(RightPageLeft + NotebookMargin, NotebookPaperTop + NotebookMargin,
						NotebookSpreadW - NotebookPaperRight + NotebookMargin, NotebookSpreadH - NotebookPaperBottom + NotebookMargin * 0.6f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().FillHeight(1.f)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()
							.Padding(FMargin(-18.f, -14.f, -18.f, 0.f))
							[
								NotebookCorner(true)
							]
							+ SOverlay::Slot()
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(STextBlock)
									.Font(MenuStyle::Cinzel(30.f, true))
									.ColorAndOpacity(NotebookInk())
									.Text_Lambda([Entry]()
									{
										const FNotebookEntry* E = Entry();
										return E ? E->Title : LOCTEXT("Empty", "Nothing written here yet.");
									})
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
								[
									SNew(STextBlock)
									.Font(MenuStyle::HandFont(29.f))
									.ColorAndOpacity(NotebookInk(0.92f))
									.AutoWrapText(true)
									.WrapTextAt(TextWidth)
									.LineHeightPercentage(0.9f)
									.Text_Lambda([Entry]()
									{
										const FNotebookEntry* E = Entry();
										return E ? E->Body : FText::GetEmpty();
									})
								]
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 6.f, -18.f, 0.f)
								[
									SNew(SBox)
									.WidthOverride(30.f)
									.HeightOverride(30.f)
									[
										NotebookCorner(false)
									]
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f)
							[
								SNew(STextBlock)
								.Font(MenuStyle::Cinzel(16.f))
								.ColorAndOpacity(NotebookPencil())
								.Text(LOCTEXT("Controls", "[A] [D]  Turn the page      [Tab]  Close"))
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(STextBlock)
								.Font(MenuStyle::Cinzel(16.f))
								.ColorAndOpacity(NotebookPencil())
								.Text_Lambda([Weak]()
								{
									const ADetectiveCharacter* C = Weak.Get();
									if (!C || C->GetNotebookPages().Num() == 0)
									{
										return FText::GetEmpty();
									}
									return FText::Format(LOCTEXT("PageOf", "{0} / {1}"),
										FText::AsNumber(C->GetNotebookPage() + 1), FText::AsNumber(C->GetNotebookPages().Num()));
								})
							]
						]
					]
				]
			]
		]
	];
}

#undef LOCTEXT_NAMESPACE
