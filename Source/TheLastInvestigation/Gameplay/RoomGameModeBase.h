#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RoomGameModeBase.generated.h"

class AInvestigationRoomActor;

/** GameMode for Room01 — the opening scene. Spawns the greybox room itself so the level asset only needs a PlayerStart. */
UCLASS()
class ARoomGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARoomGameModeBase();

	/** Decides which house is built, before any of it is: the level option "Finale" (or -Finale) is the whole one. */
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Honours -RoomShot=<seconds>: waits, screenshots, quits. Art iteration without the Editor. */
	void ScheduleHeadlessScreenshot();
	/**
	 * -RoomFilm=<frames> with -RoomShot: from the shot's camera, every frame of so many into
	 * Saved/RoomFilm/, for the main menu's film (Tools/make_menu_film.py has the whole command). Run
	 * it with -UseFixedTimeStep -FPS=24, so that the film's time does not depend on how fast it draws.
	 */
	void FilmFrame(int32 Frame, int32 Frames);
	void ClearFilmView();
	/**
	 * -RoomTour=<file>: one still after another in one run, into Saved/Tour/<name>.png, then quits. A
	 * line of the file is "name x y z yaw pitch": the eye, in the world. For looking the whole house
	 * over, and for holding a packaged build against the editor's (Tools/house_tour.txt).
	 */
	void ScheduleTour();
	void TourStop(TArray<FString> Stops, int32 Stop);

	/**
	 * -MenuCamera: a free camera outside, for choosing where the main menu's film is taken from, with the
	 * menu's words over the picture. WASD and Q/E fly, Shift is faster, the wheel is the lens, T takes
	 * away the trees in front, F is a strike; Enter keeps it in Saved/MenuCamera.txt, which -RoomFilm
	 * then films from.
	 */
	void StartMenuCamera();
	void TickMenuCamera(float DeltaTime);
	/** Puts the camera where the file says; false if there is none. */
	bool GoToMenuCamera();
	static void HideDetective(APawn& Pawn);
	bool bMenuCamera = false;
	bool bTreesCleared = false;
	float MenuCameraFov = 90.f;
	double MenuCameraKeptAt = -100.0;
	TSharedPtr<class SWidget> MenuCameraWidget;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	/** This Room01 is the finale's (AFinaleSceneActor). */
	bool bFinale = false;

	/** Spawns the room if it isn't up yet; safe to call more than once. */
	void EnsureRoomSpawned();

	UPROPERTY(Transient)
	TObjectPtr<AInvestigationRoomActor> RoomActor;
};
