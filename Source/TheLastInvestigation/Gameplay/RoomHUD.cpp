#include "RoomHUD.h"
#include "../UI/SInteractionPrompt.h"
#include "../UI/SNotebook.h"
#include "../UI/SCodeEntry.h"
#include "../UI/SCodeKeypad.h"
#include "../UI/MenuStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "DetectiveCharacter.h"
#include "InteractionComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameViewportClient.h"

void ARoomHUD::BeginPlay()
{
	Super::BeginPlay();

	if (!GEngine || !GEngine->GameViewport)
	{
		return;
	}

	TWeakObjectPtr<ADetectiveCharacter> WeakCharacter = Cast<ADetectiveCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));

	SAssignNew(PromptWidget, SInteractionPrompt)
		.PromptText_Lambda([WeakCharacter]() -> FText
		{
			if (const ADetectiveCharacter* Character = WeakCharacter.Get())
			{
				if (Character->IsNotebookOpen())
				{
					return FText::GetEmpty();
				}
				if (Character->IsCodeEntryOpen())
				{
					return Character->GetCodeEntryPrompt();
				}
				if (Character->IsExamining())
				{
					return Character->GetExaminePrompt();
				}
				const FText Toast = Character->GetNotebookToast();
				if (!Toast.IsEmpty())
				{
					return Toast;
				}
				if (const UInteractionComponent* Interaction = Character->FindComponentByClass<UInteractionComponent>())
				{
					const FText Prompt = Interaction->GetCurrentPromptText();
					if (!Prompt.IsEmpty())
					{
						return Prompt;
					}
				}
				return Character->GetHintPrompt();
			}
			return FText::GetEmpty();
		});

	GEngine->GameViewport->AddViewportWidgetContent(PromptWidget.ToSharedRef());

	SAssignNew(NotebookWidget, SNotebook).Character(WeakCharacter);
	GEngine->GameViewport->AddViewportWidgetContent(NotebookWidget.ToSharedRef(), 10);

	// Under the prompt in z, so the controls line stays readable over the dimmed room.
	SAssignNew(CodeEntryWidget, SCodeEntry).Character(WeakCharacter);
	GEngine->GameViewport->AddViewportWidgetContent(CodeEntryWidget.ToSharedRef(), -1);
	SAssignNew(KeypadWidget, SCodeKeypad).Character(WeakCharacter);
	GEngine->GameViewport->AddViewportWidgetContent(KeypadWidget.ToSharedRef(), -1);

	// His thought, in the notebook's hand, a line over where the prompt sits, on a dark plate like
	// the prompt's (12-19, the user: the bare line was lost against a lit wall). The plate fades with
	// the line and is not there at all between thoughts.
	ThoughtWidget = SNew(SBox)
		.Visibility(EVisibility::HitTestInvisible)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 0.f, 150.f))
		[
			SNew(SBorder)
			.Visibility_Lambda([WeakCharacter]()
			{
				const ADetectiveCharacter* Character = WeakCharacter.Get();
				const bool bShown = Character && !Character->IsNotebookOpen() && !Character->GetThoughtLine().IsEmpty()
					&& Character->GetThoughtOpacity() > 0.01f;
				return bShown ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([WeakCharacter]()
			{
				const ADetectiveCharacter* Character = WeakCharacter.Get();
				const FLinearColor P = MenuStyle::Panel();
				return FSlateColor(FLinearColor(P.R, P.G, P.B, 0.78f * (Character ? Character->GetThoughtOpacity() : 0.f)));
			})
			.Padding(FMargin(26.f, 8.f, 26.f, 12.f))
			[
			SNew(STextBlock)
			.Text_Lambda([WeakCharacter]()
			{
				const ADetectiveCharacter* Character = WeakCharacter.Get();
				return Character && !Character->IsNotebookOpen() ? Character->GetThoughtLine() : FText::GetEmpty();
			})
			.Font(MenuStyle::HandFont(40.f))
			.ShadowOffset(FVector2D(1.5f, 1.5f))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f))
			.ColorAndOpacity_Lambda([WeakCharacter]()
			{
				const ADetectiveCharacter* Character = WeakCharacter.Get();
				const FLinearColor C = MenuStyle::TextColor();
				return FSlateColor(FLinearColor(C.R, C.G, C.B, Character ? Character->GetThoughtOpacity() : 0.f));
			})
			]
		];
	GEngine->GameViewport->AddViewportWidgetContent(ThoughtWidget.ToSharedRef(), 5);
}

void ARoomHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PromptWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(PromptWidget.ToSharedRef());
	}
	PromptWidget.Reset();
	if (NotebookWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(NotebookWidget.ToSharedRef());
	}
	NotebookWidget.Reset();
	for (TSharedPtr<SWidget> Widget : { StaticCastSharedPtr<SWidget>(CodeEntryWidget), StaticCastSharedPtr<SWidget>(KeypadWidget), ThoughtWidget })
	{
		if (Widget.IsValid() && GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
	}
	CodeEntryWidget.Reset();
	KeypadWidget.Reset();
	ThoughtWidget.Reset();

	Super::EndPlay(EndPlayReason);
}
