#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Styling/SlateBrush.h"
#include "RoomHUD.generated.h"

class SInteractionPrompt;
class SInventory;
class SCodeEntry;
class SCodeKeypad;
class SWidget;
class SPauseMenu;
class UTexture2D;

/** Hosts the interaction prompt, the inventory, the code screen and the thought line (Slate widgets), following the same viewport-widget pattern as the main menu. */
UCLASS()
class ARoomHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Esc: the world stops and the menu is up (Page is an SPauseMenu::EPage; bPauseWorld off is for stills). */
	void OpenPauseMenu(int32 Page = 0, bool bPauseWorld = true);
	void ClosePauseMenu();
	bool IsPauseMenuOpen() const { return PauseWidget.IsValid(); }

private:
	TSharedPtr<SInteractionPrompt> PromptWidget;
	TSharedPtr<SInventory> InventoryWidget;
	TSharedPtr<SCodeEntry> CodeEntryWidget;
	TSharedPtr<SCodeKeypad> KeypadWidget;
	/** The detective's thought, over the prompt (ADetectiveCharacter::Think). */
	TSharedPtr<SWidget> ThoughtWidget;
	void LeaveToMainMenu();
	void QuitGame();
	/** There only while it is up. */
	TSharedPtr<SPauseMenu> PauseWidget;
	/** Lily's face, over everything for a second (ADetectiveCharacter::ShowScareFace). */
	TSharedPtr<SWidget> FaceWidget;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> FaceTexture;
	FSlateBrush FaceBrush;
};
