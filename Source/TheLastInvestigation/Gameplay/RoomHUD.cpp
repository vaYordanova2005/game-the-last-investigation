#include "RoomHUD.h"
#include "../UI/SInteractionPrompt.h"
#include "../UI/SNotebook.h"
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

	Super::EndPlay(EndPlayReason);
}
