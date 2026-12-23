#include "TheLastInvestigationGameModeBase.h"
#include "UI/SMainMenu.h"
#include "Gameplay/InvestigationSettings.h"
#include "Components/AudioComponent.h"
#include "Engine/GameViewportClient.h"
#include "FileMediaSource.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
	/** Made by Tools/make_menu_film.py; where the lightning is in it comes from there (STRIKES). */
	const TCHAR* const MenuFilmPath = TEXT("Movies/menu.mp4");
	/** When the flash is, in seconds, and how long its thunder takes to arrive. */
	struct FMenuStrike { float At; float Behind; const TCHAR* Thunder; float Volume; };
	const FMenuStrike MenuStrikes[] = { { 5.f, 1.6f, TEXT("thunder_far_1"), 0.9f }, { 17.f, 0.9f, TEXT("thunder_near_1"), 0.8f }, { 26.f, 2.2f, TEXT("thunder_far_2"), 0.8f } };

	constexpr float MenuRainVolume = 0.30f;
	constexpr float MenuWindVolume = 0.16f;
	constexpr float MenuMusicVolume = 0.75f;
	/** The music comes in here: after its first notes of the music box, which are not to be what the menu opens with. */
	constexpr float MenuMusicFrom = 20.f;

	USoundBase* MenuSound(const TCHAR* Name)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sounds/%s.%s"), Name, Name));
	}
}

ATheLastInvestigationGameModeBase::ATheLastInvestigationGameModeBase()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ATheLastInvestigationGameModeBase::BeginPlay()
{
	Super::BeginPlay();

	if (!GEngine || !GEngine->GameViewport)
	{
		return;
	}
	UInvestigationSettings::Get().ApplyGraphics();
	UInvestigationSettings::Get().ApplyGame();
	OpenFilm();
	StartSounds();

	SAssignNew(MainMenuWidget, SMainMenu)
		.Film(&FilmBrush)
		.FilmReady(TAttribute<bool>::CreateWeakLambda(this, [this]() { return FilmPlayer && FilmPlayer->IsPlaying() && FilmPlayer->GetTime() > FTimespan::Zero(); }))
		.OnLeaving(FSimpleDelegate::CreateUObject(this, &ATheLastInvestigationGameModeBase::HandleLeaving))
		.OnNewGameClicked(FSimpleDelegate::CreateUObject(this, &ATheLastInvestigationGameModeBase::HandleNewGameClicked))
		.OnQuitClicked(FSimpleDelegate::CreateUObject(this, &ATheLastInvestigationGameModeBase::HandleQuitClicked));

	GEngine->GameViewport->AddViewportWidgetContent(MainMenuWidget.ToSharedRef());

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(MainMenuWidget);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->SetShowMouseCursor(true);
	}

	// -MenuShot=<main|options>: a still of the menu after ten seconds, and out (RoomShot is Room01's).
	// -MenuShot=start presses New Game instead of taking one.
	FString Shot;
	if (FParse::Value(FCommandLine::Get(), TEXT("-MenuShot="), Shot))
	{
		MainMenuWidget->ShowOptions(Shot == TEXT("options"));
		FTimerHandle ShotTimer;
		GetWorldTimerManager().SetTimer(ShotTimer, FTimerDelegate::CreateWeakLambda(this, [this, Shot]()
		{
			if (Shot == TEXT("start"))
			{
				MainMenuWidget->StartNewGame();
				return;
			}
			FScreenshotRequest::RequestScreenshot(/*bShowUI*/ true);
			FTimerHandle QuitTimer;
			GetWorldTimerManager().SetTimer(QuitTimer, FTimerDelegate::CreateWeakLambda(this, []() { FPlatformMisc::RequestExit(false); }), 3.f, false);
		}), 10.f, false);
	}
}

void ATheLastInvestigationGameModeBase::OpenFilm()
{
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / MenuFilmPath);
	if (!IFileManager::Get().FileExists(*Path))
	{
		UE_LOG(LogTemp, Warning, TEXT("Menu: no film at %s (Tools/make_menu_film.py); black instead"), *Path);
		return;
	}
	FilmPlayer = NewObject<UMediaPlayer>(this, TEXT("MenuFilmPlayer"));
	FilmPlayer->PlayOnOpen = true;
	FilmPlayer->SetLooping(true);
	FilmTexture = NewObject<UMediaTexture>(this, TEXT("MenuFilmTexture"));
	FilmTexture->NewStyleOutput = true;
	FilmTexture->AutoClear = true;
	FilmTexture->ClearColor = FLinearColor::Black;
	FilmTexture->SetMediaPlayer(FilmPlayer);
	FilmTexture->UpdateResource();
	FilmBrush.SetResourceObject(FilmTexture);
	FilmBrush.ImageSize = FVector2f(1920.f, 1080.f);
	FilmBrush.DrawAs = ESlateBrushDrawType::Image;
	FilmSource = NewObject<UFileMediaSource>(this, TEXT("MenuFilmSource"));
	FilmSource->SetFilePath(Path);
	FilmPlayer->OpenSource(FilmSource);
}

UAudioComponent* ATheLastInvestigationGameModeBase::StartLoop(const TCHAR* Name)
{
	USoundBase* Wave = MenuSound(Name);
	if (!Wave)
	{
		UE_LOG(LogTemp, Warning, TEXT("Menu: no sound %s (run build_art.py -ArtStage=sounds)"), Name);
		return nullptr;
	}
	return UGameplayStatics::SpawnSound2D(this, Wave);
}

void ATheLastInvestigationGameModeBase::StartSounds()
{
	// Windows may open the game behind another window, and the engine is silent there: heard all the
	// same until it has once been in front, and from then on as usual.
	QuietBehind = FApp::GetUnfocusedVolumeMultiplier();
	FApp::SetUnfocusedVolumeMultiplier(1.f);
	Rain = StartLoop(TEXT("house_rain"));
	Wind = StartLoop(TEXT("house_wind"));
	Music = StartLoop(TEXT("menu_music"));
	SetVolumes();
	for (UAudioComponent* Loop : { Rain.Get(), Wind.Get(), Music.Get() })
	{
		if (Loop)
		{
			Loop->FadeIn(1.5f, 1.f, Loop == Music ? MenuMusicFrom : 0.f);
		}
	}
	UInvestigationSettings::Get().OnChanged.AddUObject(this, &ATheLastInvestigationGameModeBase::SetVolumes);
}

void ATheLastInvestigationGameModeBase::SetVolumes()
{
	const float Storm = UInvestigationSettings::Get().GetStormGain();
	if (Rain)
	{
		Rain->SetVolumeMultiplier(MenuRainVolume * Storm);
	}
	if (Wind)
	{
		Wind->SetVolumeMultiplier(MenuWindVolume * Storm);
	}
	if (Music)
	{
		Music->SetVolumeMultiplier(MenuMusicVolume);
	}
}

void ATheLastInvestigationGameModeBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (QuietBehind >= 0.f && FApp::HasFocus())
	{
		FApp::SetUnfocusedVolumeMultiplier(QuietBehind);
		QuietBehind = -1.f;
	}
	if (!FilmPlayer || !FilmPlayer->IsPlaying() || bLeaving)
	{
		return;
	}
	const float Now = static_cast<float>(FilmPlayer->GetTime().GetTotalSeconds());
	for (const FMenuStrike& Strike : MenuStrikes)
	{
		const float Heard = Strike.At + Strike.Behind;
		if (FilmTime < Heard && Now >= Heard && Now - FilmTime < 1.f)
		{
			if (USoundBase* Thunder = MenuSound(Strike.Thunder))
			{
				UGameplayStatics::PlaySound2D(this, Thunder, Strike.Volume * UInvestigationSettings::Get().GetStormGain());
			}
		}
	}
	FilmTime = Now;
}

void ATheLastInvestigationGameModeBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UInvestigationSettings::Get().OnChanged.RemoveAll(this);
	if (QuietBehind >= 0.f)
	{
		FApp::SetUnfocusedVolumeMultiplier(QuietBehind);
	}
	if (MainMenuWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(MainMenuWidget.ToSharedRef());
	}
	MainMenuWidget.Reset();
	if (FilmPlayer)
	{
		FilmPlayer->Close();
	}

	Super::EndPlay(EndPlayReason);
}

void ATheLastInvestigationGameModeBase::HandleLeaving()
{
	bLeaving = true;
	for (UAudioComponent* Loop : { Rain.Get(), Wind.Get(), Music.Get() })
	{
		if (Loop)
		{
			Loop->FadeOut(SMainMenu::LeaveSeconds, 0.f);
		}
	}
}

void ATheLastInvestigationGameModeBase::HandleNewGameClicked()
{
	UGameplayStatics::OpenLevel(this, FName(TEXT("Room01")));
}

void ATheLastInvestigationGameModeBase::HandleQuitClicked()
{
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		UKismetSystemLibrary::QuitGame(GetWorld(), PC, EQuitPreference::Quit, false);
	}
}
