#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Styling/SlateBrush.h"
#include "TheLastInvestigationGameModeBase.generated.h"

class SMainMenu;
class UAudioComponent;
class UFileMediaSource;
class UMediaPlayer;
class UMediaTexture;

/** The main menu's level: the menu, the film of the house behind it, and what is heard. */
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
	void HandleQuitClicked();
	void OpenFilm();
	/** The rain, the wind and the music, and what Options makes of them. */
	void StartSounds();
	void SetVolumes();
	UAudioComponent* StartLoop(const TCHAR* Name);

	TSharedPtr<SMainMenu> MainMenuWidget;

	UPROPERTY(Transient) TObjectPtr<UMediaPlayer> FilmPlayer;
	UPROPERTY(Transient) TObjectPtr<UMediaTexture> FilmTexture;
	UPROPERTY(Transient) TObjectPtr<UFileMediaSource> FilmSource;
	UPROPERTY(Transient) FSlateBrush FilmBrush;
	/** Where the film was last frame, in seconds: a strike it has passed since is one to be heard. */
	/** The engine's volume for a window that is not in front, while it is held at one; else negative. */
	float QuietBehind = -1.f;
	float FilmTime = 0.f;

	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Rain;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Wind;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
	bool bLeaving = false;
};
