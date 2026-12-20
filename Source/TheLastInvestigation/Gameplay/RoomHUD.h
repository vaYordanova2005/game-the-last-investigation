#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RoomHUD.generated.h"

class SInteractionPrompt;
class SNotebook;
class SCodeEntry;
class SCodeKeypad;
class SWidget;

/** Hosts the interaction prompt, the notebook, the code screen and the thought line (Slate widgets), following the same viewport-widget pattern as the main menu. */
UCLASS()
class ARoomHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	TSharedPtr<SInteractionPrompt> PromptWidget;
	TSharedPtr<SNotebook> NotebookWidget;
	TSharedPtr<SCodeEntry> CodeEntryWidget;
	TSharedPtr<SCodeKeypad> KeypadWidget;
	/** The detective's thought, over the prompt (ADetectiveCharacter::Think). */
	TSharedPtr<SWidget> ThoughtWidget;
};
