#include "TheLastInvestigationGameModeBase.h"
#include "Framework/Application/SlateApplication.h"
#include "UI/SMainMenu.h"
#include "UI/SOpeningFilm.h"
#include "Gameplay/InvestigationSettings.h"
#include "Gameplay/ExploreMode.h"
#include "Components/AudioComponent.h"
#include "Engine/GameViewportClient.h"
#include "FileMediaSource.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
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
	/** Made by Tools/make_opening_film.py (-- film game). */
	const TCHAR* const OpeningFilmPath = TEXT("Movies/opening.mp4");
	/** The house is loaded from here, in seconds: the blow has died away and only black is left (IMPACT + 2.2 in make_opening_sound.py). */
	constexpr float OpeningOver = 23.87f;
	/** A film that has shown nothing by now is not going to. */
	constexpr float OpeningPatience = 8.f;

	/** When the flash is, in seconds, and how long its thunder takes to arrive. */
	struct FMenuStrike { float At; float Behind; const TCHAR* Thunder; float Volume; };
	const FMenuStrike MenuStrikes[] = { { 5.f, 1.6f, TEXT("menu_thunder_1"), 0.9f }, { 17.f, 0.9f, TEXT("menu_thunder_2"), 0.8f }, { 26.f, 2.2f, TEXT("menu_thunder_3"), 0.8f } };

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
		.HouseOpen(UInvestigationSettings::Get().IsHouseOpen())
		.OnLeaving(FSimpleDelegate::CreateUObject(this, &ATheLastInvestigationGameModeBase::HandleLeaving))
		.OnNewGameLeaving(FSimpleDelegate::CreateUObject(this, &ATheLastInvestigationGameModeBase::PrepareOpening))
		.OnExploreClicked(FSimpleDelegate::CreateUObject(this, &ATheLastInvestigationGameModeBase::HandleExploreClicked))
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

	// -MenuShot=<main|options|controls>: a still of the menu after ten seconds, and out (RoomShot is Room01's).
	// -MenuShot=controls+W+E holds those keys down for it (any names of FKey; MouseWheelAxis turns the wheel).
	// -MenuShot=explore presses Explore the House (with -FinaleSeen, or it is not there).
	// -MenuShot=start presses New Game instead of taking one; =opening does too, and takes three of the opening scene.
	FString Shot;
	if (FParse::Value(FCommandLine::Get(), TEXT("-MenuShot="), Shot))
	{
		TArray<FString> Keys;
		Shot.ParseIntoArray(Keys, TEXT("+"));
		Shot = Keys.IsEmpty() ? FString() : Keys[0];
		MainMenuWidget->ShowPage(Shot == TEXT("options") ? SMainMenu::Options : Shot == TEXT("controls") ? SMainMenu::Controls : SMainMenu::Root);
		FTimerHandle ShotTimer;
		GetWorldTimerManager().SetTimer(ShotTimer, FTimerDelegate::CreateWeakLambda(this, [this, Shot, Keys]()
		{
			if (Shot == TEXT("explore"))
			{
				MainMenuWidget->StartExploring();
				return;
			}
			if (Shot == TEXT("start") || Shot == TEXT("opening"))
			{
				OpeningShots = Shot == TEXT("opening") ? 0 : -1;
				MainMenuWidget->StartNewGame();
				return;
			}
			FSlateApplication& Slate = FSlateApplication::Get();
			for (int32 i = 1; i < Keys.Num(); ++i)
			{
				const FKey Key(*Keys[i]);
				if (Key == EKeys::MouseWheelAxis)
				{
					const FVector2D At = Slate.GetCursorPos();
					Slate.ProcessMouseWheelOrGestureEvent(FPointerEvent(0, At, At, TSet<FKey>(), Key, 1.f, FModifierKeysState()), nullptr);
				}
				else
				{
					Slate.ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
				}
			}
			FTimerHandle StillTimer;
			GetWorldTimerManager().SetTimer(StillTimer, FTimerDelegate::CreateLambda([]() { FScreenshotRequest::RequestScreenshot(/*bShowUI*/ true); }), 0.2f, false);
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
	TickOpening();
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
	if (OpeningWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(OpeningWidget.ToSharedRef());
	}
	OpeningWidget.Reset();
	if (OpeningPlayer)
	{
		OpeningPlayer->Close();
	}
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

void ATheLastInvestigationGameModeBase::PrepareOpening()
{
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / OpeningFilmPath);
	if (!IFileManager::Get().FileExists(*Path))
	{
		UE_LOG(LogTemp, Warning, TEXT("Opening: no film at %s (Tools/make_opening_film.py); straight to the house"), *Path);
		return;
	}
	OpeningPlayer = NewObject<UMediaPlayer>(this, TEXT("OpeningPlayer"));
	OpeningPlayer->PlayOnOpen = false;
	OpeningPlayer->SetLooping(false);
	OpeningPlayer->OnEndReached.AddDynamic(this, &ATheLastInvestigationGameModeBase::EnterHouse);
	OpeningPlayer->OnMediaOpenFailed.AddDynamic(this, &ATheLastInvestigationGameModeBase::HandleOpeningFailed);
	OpeningTexture = NewObject<UMediaTexture>(this, TEXT("OpeningTexture"));
	OpeningTexture->NewStyleOutput = true;
	OpeningTexture->AutoClear = true;
	OpeningTexture->ClearColor = FLinearColor::Black;
	OpeningTexture->SetMediaPlayer(OpeningPlayer);
	OpeningTexture->UpdateResource();
	OpeningBrush.SetResourceObject(OpeningTexture);
	OpeningBrush.ImageSize = FVector2f(1280.f, 720.f);
	OpeningBrush.DrawAs = ESlateBrushDrawType::Image;
	OpeningSound = NewObject<UMediaSoundComponent>(this, TEXT("OpeningSound"));
	OpeningSound->bAllowSpatialization = false;
	OpeningSound->SetMediaPlayer(OpeningPlayer);
	OpeningSound->RegisterComponent();
	OpeningSound->Start();
	OpeningSource = NewObject<UFileMediaSource>(this, TEXT("OpeningSource"));
	OpeningSource->SetFilePath(Path);
	OpeningPlayer->OpenSource(OpeningSource);
}

void ATheLastInvestigationGameModeBase::PlayOpening()
{
	if (FilmPlayer)
	{
		FilmPlayer->Close();
	}
	SAssignNew(OpeningWidget, SOpeningFilm)
		.Film(&OpeningBrush)
		.FilmTime(TAttribute<float>::CreateWeakLambda(this, [this]() { return GetOpeningTime(); }))
		.OnSkipped(FSimpleDelegate::CreateUObject(this, &ATheLastInvestigationGameModeBase::EnterHouse));
	GEngine->GameViewport->AddViewportWidgetContent(OpeningWidget.ToSharedRef(), 10);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(OpeningWidget);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->SetShowMouseCursor(false);
	}
}

float ATheLastInvestigationGameModeBase::GetOpeningTime() const
{
	return OpeningPlayer && OpeningPlayer->IsPlaying() ? static_cast<float>(OpeningPlayer->GetTime().GetTotalSeconds()) : -1.f;
}

void ATheLastInvestigationGameModeBase::TickOpening()
{
	if (!OpeningWidget.IsValid() || bEntering)
	{
		return;
	}
	if (OpeningPlayer->IsReady() && !OpeningPlayer->IsPlaying() && OpeningPlayer->GetTime() == FTimespan::Zero())
	{
		OpeningPlayer->Play();
	}
	const float Now = GetOpeningTime();
	OpeningWaited = Now > 0.f ? 0.f : OpeningWaited + GetWorld()->GetDeltaSeconds();
	OpeningSound->SetVolumeMultiplier(1.f - OpeningWidget->GetDark());
	const float ShotsAt[] = { 9.5f, 17.f, 20.6f };
	if (OpeningShots >= 0 && OpeningShots < UE_ARRAY_COUNT(ShotsAt) && Now >= ShotsAt[OpeningShots])
	{
		++OpeningShots;
		FScreenshotRequest::RequestScreenshot(/*bShowUI*/ true);
	}
	if (Now >= OpeningOver || OpeningWaited > OpeningPatience)
	{
		EnterHouse();
	}
}

void ATheLastInvestigationGameModeBase::HandleOpeningFailed(FString Url)
{
	UE_LOG(LogTemp, Warning, TEXT("Opening: could not open %s; straight to the house"), *Url);
	OpeningPlayer = nullptr;
	if (OpeningWidget.IsValid())
	{
		EnterHouse();
	}
}

void ATheLastInvestigationGameModeBase::EnterHouse()
{
	if (!bEntering)
	{
		bEntering = true;
		UE_LOG(LogTemp, Log, TEXT("Opening: over at %.1f s, into the house"), GetOpeningTime());
		UGameplayStatics::OpenLevel(this, FName(TEXT("Room01")));
	}
}

void ATheLastInvestigationGameModeBase::HandleNewGameClicked()
{
	if (OpeningPlayer)
	{
		PlayOpening();
	}
	else
	{
		EnterHouse();
	}
}

void ATheLastInvestigationGameModeBase::HandleExploreClicked()
{
	UE_LOG(LogTemp, Log, TEXT("Menu: exploring the house"));
	UGameplayStatics::OpenLevel(this, FName(TEXT("Room01")), true, ExploreMode::Option());
}

void ATheLastInvestigationGameModeBase::HandleQuitClicked()
{
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		UKismetSystemLibrary::QuitGame(GetWorld(), PC, EQuitPreference::Quit, false);
	}
}
