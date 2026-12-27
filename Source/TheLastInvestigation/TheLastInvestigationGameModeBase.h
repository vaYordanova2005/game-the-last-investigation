#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Styling/SlateBrush.h"
#include "TheLastInvestigationGameModeBase.generated.h"

class SMainMenu;
class SOpeningFilm;
class UAudioComponent;
class UFileMediaSource;
class UMediaPlayer;
class UMediaSoundComponent;
class UMediaTexture;

/** The main menu's level: the menu, the film of the house behind it, what is heard, and the opening scene after New Game. */
UCLASS()
class ATheLastInvestigationGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATheLastInvestigationGameModeBase();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void HandleLeaving();
	void HandleNewGameClicked();
	void HandleExploreClicked();
	void HandleQuitClicked();
	void OpenFilm();
	/** The opening scene (Content/Movies/opening.mp4): opened while the menu goes dark, played, and then the house. */
	void PrepareOpening();
	void PlayOpening();
	UFUNCTION() void EnterHouse();
	UFUNCTION() void HandleOpeningFailed(FString Url);
	/** Seconds into it, or below zero until it has a picture. */
	float GetOpeningTime() const;
	void TickOpening();
	/** The rain, the wind and the music, and what Options makes of them. */
	void StartSounds();
	void SetVolumes();
	UAudioComponent* StartLoop(const TCHAR* Name);

	TSharedPtr<SMainMenu> MainMenuWidget;

	UPROPERTY(Transient) TObjectPtr<UMediaPlayer> FilmPlayer;
	UPROPERTY(Transient) TObjectPtr<UMediaTexture> FilmTexture;
	UPROPERTY(Transient) TObjectPtr<UFileMediaSource> FilmSource;
	UPROPERTY(Transient) FSlateBrush FilmBrush;

	TSharedPtr<SOpeningFilm> OpeningWidget;
	UPROPERTY(Transient) TObjectPtr<UMediaPlayer> OpeningPlayer;
	UPROPERTY(Transient) TObjectPtr<UMediaTexture> OpeningTexture;
	UPROPERTY(Transient) TObjectPtr<UFileMediaSource> OpeningSource;
	UPROPERTY(Transient) TObjectPtr<UMediaSoundComponent> OpeningSound;
	UPROPERTY(Transient) FSlateBrush OpeningBrush;
	/** Seconds it has been waited for without a picture. */
	float OpeningWaited = 0.f;
	/** -MenuShot=opening: the next of its stills. */
	int32 OpeningShots = -1;
	bool bEntering = false;

	/** Where the film was last frame, in seconds: a strike it has passed since is one to be heard. */
	/** The engine's volume for a window that is not in front, while it is held at one; else negative. */
	float QuietBehind = -1.f;
	float FilmTime = 0.f;

	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Rain;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Wind;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
	bool bLeaving = false;
};
