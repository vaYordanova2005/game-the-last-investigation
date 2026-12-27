#include "RoomHUD.h"
#include "../UI/SInteractionPrompt.h"
#include "../UI/SInventory.h"
#include "../UI/SCodeEntry.h"
#include "../UI/SCodeKeypad.h"
#include "../UI/MenuStyle.h"
#include "../UI/SPauseMenu.h"
#include "InvestigationSettings.h"
#include "FinaleTVActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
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
				if (Character->IsInScene())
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
				if (Character->IsInventoryOpen())
				{
					return NSLOCTEXT("Detective", "InventoryClose", "[Tab] Close");
				}
				const FText Toast = Character->GetTakenLine();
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

	SAssignNew(InventoryWidget, SInventory).Character(WeakCharacter);
	GEngine->GameViewport->AddViewportWidgetContent(InventoryWidget.ToSharedRef(), 1);

	// Under the prompt in z, so the controls line stays readable over the dimmed room.
	SAssignNew(CodeEntryWidget, SCodeEntry).Character(WeakCharacter);
	GEngine->GameViewport->AddViewportWidgetContent(CodeEntryWidget.ToSharedRef(), -1);
	SAssignNew(KeypadWidget, SCodeKeypad).Character(WeakCharacter);
	GEngine->GameViewport->AddViewportWidgetContent(KeypadWidget.ToSharedRef(), -1);

	// His thought, in a hand, a line over where the prompt sits, on a dark plate like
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
				const bool bShown = Character && !Character->GetThoughtLine().IsEmpty()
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
				return Character ? Character->GetThoughtLine() : FText::GetEmpty();
			})
			.Font_Lambda([] { return MenuStyle::HandFont(UInvestigationSettings::Get().bLargeThoughts ? 58.f : 40.f); })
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

	// Loaded now, not when it is wanted: a face that comes a tenth of a second after its sound
	// frightens nobody. Rendered by Tools/make_scare_face.py.
	FaceTexture = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / TEXT("UI") / TEXT("scare_lily.png"));
	if (FaceTexture)
	{
		FaceBrush.DrawAs = ESlateBrushDrawType::Image;
		FaceBrush.ImageSize = FVector2D(1920.f, 1080.f);
		FaceBrush.SetResourceObject(FaceTexture);
		FaceWidget = SNew(SBorder)
			.Visibility_Lambda([WeakCharacter]()
			{
				const ADetectiveCharacter* Character = WeakCharacter.Get();
				return Character && Character->IsScareFaceShown() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor::Black)
			.Padding(0.f)
			.Clipping(EWidgetClipping::ClipToBounds)
			[
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFill)
				.RenderTransformPivot(FVector2D(0.5f, 0.42f))
				.RenderTransform_Lambda([WeakCharacter]() -> TOptional<FSlateRenderTransform>
				{
					// It lunges, and then keeps coming; it shakes, less and less.
					const ADetectiveCharacter* Character = WeakCharacter.Get();
					const float Age = Character ? Character->GetScareFaceAge() : 0.f;
					const float Scale = 1.05f + 0.22f * (1.f - FMath::Exp(-Age * 16.f)) + 0.10f * FMath::Min(Age, 1.f);
					const float Shake = 16.f * FMath::Exp(-Age * 3.5f);
					return FSlateRenderTransform(FScale2D(Scale), FVector2D(Shake * FMath::Sin(Age * 97.f), Shake * FMath::Cos(Age * 83.f)));
				})
				[
					SNew(SImage).Image(&FaceBrush)
				]
			];
		GEngine->GameViewport->AddViewportWidgetContent(FaceWidget.ToSharedRef(), 100);
	}
}

void ARoomHUD::OpenPauseMenu(int32 Page, bool bPauseWorld)
{
	APlayerController* PC = GetOwningPlayerController();
	if (PauseWidget.IsValid() || !PC || !GEngine || !GEngine->GameViewport)
	{
		return;
	}
	SAssignNew(PauseWidget, SPauseMenu)
		.OnResume(FSimpleDelegate::CreateUObject(this, &ARoomHUD::ClosePauseMenu))
		.OnMainMenu(FSimpleDelegate::CreateUObject(this, &ARoomHUD::LeaveToMainMenu))
		.OnQuit(FSimpleDelegate::CreateUObject(this, &ARoomHUD::QuitGame));
	PauseWidget->ShowPage(static_cast<SPauseMenu::EPage>(Page));
	GEngine->GameViewport->AddViewportWidgetContent(PauseWidget.ToSharedRef(), 50);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(PauseWidget);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->FlushPressedKeys();
	PC->SetInputMode(InputMode);
	PC->SetShowMouseCursor(true);
	if (bPauseWorld)
	{
		UGameplayStatics::SetGamePaused(this, true);
		// A recording runs on its own clock and has to be told.
		for (TActorIterator<AFinaleTVActor> It(GetWorld()); It; ++It)
		{
			It->HoldRecording(true);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Pause: open"));
}

void ARoomHUD::ClosePauseMenu()
{
	if (!PauseWidget.IsValid())
	{
		return;
	}
	UInvestigationSettings::Get().SaveSettings();
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(PauseWidget.ToSharedRef());
	}
	PauseWidget.Reset();
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
	UGameplayStatics::SetGamePaused(this, false);
	for (TActorIterator<AFinaleTVActor> It(GetWorld()); It; ++It)
	{
		It->HoldRecording(false);
	}
	UE_LOG(LogTemp, Log, TEXT("Pause: closed"));
}

void ARoomHUD::LeaveToMainMenu()
{
	ClosePauseMenu();
	UGameplayStatics::OpenLevel(this, FName(TEXT("MainMenu")));
}

void ARoomHUD::QuitGame()
{
	UInvestigationSettings::Get().SaveSettings();
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
}

void ARoomHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PromptWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(PromptWidget.ToSharedRef());
	}
	PromptWidget.Reset();
	for (TSharedPtr<SWidget> Widget : { StaticCastSharedPtr<SWidget>(CodeEntryWidget), StaticCastSharedPtr<SWidget>(KeypadWidget), StaticCastSharedPtr<SWidget>(InventoryWidget), StaticCastSharedPtr<SWidget>(PauseWidget), ThoughtWidget, FaceWidget })
	{
		if (Widget.IsValid() && GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
	}
	CodeEntryWidget.Reset();
	KeypadWidget.Reset();
	InventoryWidget.Reset();
	ThoughtWidget.Reset();
	PauseWidget.Reset();
	FaceWidget.Reset();

	Super::EndPlay(EndPlayReason);
}
