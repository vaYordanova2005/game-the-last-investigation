#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "CodeEntryInterface.h"
#include "FinaleTVActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class URectLightComponent;
class UBoxComponent;
class UMediaPlayer;
class UMediaTexture;
class UMediaSoundComponent;
class UFileMediaSource;
class UTexture2D;
class UMaterialInstanceDynamic;
class ATVRemoteActor;

/** Where the finale's television is (12-20): off, then static, then asking for the code, then static again, then the news. */
enum class EFinaleTVState : uint8
{
	/** Dark glass, as it has been all game. */
	Off,
	/** Switched itself on: snow, the moment the case file was taken. */
	Static,
	/** Snow behind a plain screen asking for four digits (the remote on the coffee table). */
	AskingCode,
	/** The code was right: snow again while the recording is opened behind it (12-22). */
	Tuning,
	/** The news recording (FinaleTV::MoviePath). */
	Playing,
	/** The code was right, in the old house: a strike, black, and the finale's house is loaded (12-25). */
	Leaving,
	/** The recording is over, or could not be played: back to snow, and the game goes on. */
	After,
};

namespace FinaleTV
{
	/**
	 * The recording, relative to the project's Content folder: Content/Movies/news.mp4. Loaded by
	 * path at runtime (not an imported asset), so the user can replace the file with her own video
	 * without touching the code. Content/Movies has to be among the packaged build's non-asset
	 * directories (CLAUDE.md, 12-20).
	 */
	inline const TCHAR* MoviePath = TEXT("Movies/news.mp4");

	/**
	 * The television's code (12-20, the user's number): the case number on the cover of the case
	 * file in the study safe, "CASE No. 3799". Tools/make_study_art.py bakes the cover from the same
	 * figures (CASE_NUMBER); keep the two in step.
	 */
	inline constexpr int32 CaseNumber[4] = { 3, 7, 9, 9 };
}

/**
 * The living room's television over the fireplace, as the finale's start (12-20). The set itself
 * (bezel, black glass, its cable) is the room's primitives (ALivingRoomActor::BuildTelevision); this
 * actor is what lights up in front of the glass. Off until the detective has looked at the case file in
 * the study safe (HouseKeys::CaseFile), wherever he is then; it then comes on by itself to snow, and
 * after a few seconds asks for a code over the snow. The remote on the coffee table (ATVRemoteActor)
 * opens the shared code screen; the right code is the case number on the file's cover
 * (FinaleTV::CaseNumber): a few seconds of snow, then FinaleTV::MoviePath with Unreal's media player,
 * sound and all. When the recording ends it goes back to snow and nothing else happens: what follows the video
 * is a later step.
 *
 * Frame: the origin is the middle of the screen's face, +X out of the screen into the room, +Z up.
 * Configure before FinishSpawning (deferred spawn).
 *
 * -FinaleTV=on: switched on from the start (snow, then the code). -FinaleTV=playing: the recording
 * plays from the start, looping, for a -RoomShot. -FinaleTV=once: the same, but once through, so
 * that what comes after it can be seen too.
 */
UCLASS()
class AFinaleTVActor : public AActor
{
	GENERATED_BODY()

public:
	AFinaleTVActor();

	/** The visible glass, in cm. */
	void Configure(const FVector2D& InScreenSize);

	static AFinaleTVActor* SpawnAt(AActor* Owner, const FTransform& World, const FVector2D& ScreenSize);

	EFinaleTVState GetState() const { return State; }
	bool IsAskingForCode() const { return State == EFinaleTVState::AskingCode; }

	/** The remote that drives it: the screen shows that remote's dials while the code screen is open on it. */
	void SetRemote(ATVRemoteActor* InRemote) { Remote = InRemote; }

	/** The detective has keyed four digits on the remote and pressed it at the set: true if they were the code. */
	bool SubmitCode(const TArray<int32>& Digits);

	/** The finale's own set (AFinaleSceneActor): on, a little snow, and the recording, once. */
	void PlayReport();
	/** On, with the recording over: snow. For a scene started after it (-Finale=<seconds>). */
	void ShowSnow();
	/** Breaks off the recording, if it is on: snow. */
	void SkipReport();

	/** Comes on by itself (the case file has been taken). */
	void TurnOn();

	/** The game is paused, or goes on: the recording waits with it. */
	void HoldRecording(bool bHold);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;

private:
	/** The right code: he is held where he stands, and the storm takes the house (Tick, EFinaleTVState::Leaving). */
	void LeaveForFinale();
	void TickLeaving(float Before);
	/** Snow, with the recording opening behind it. */
	void Tune();
	/** The recording is open and the snow has had its time: onto the screen with it. */
	void Play();
	void Stop();
	void PaintScreen();
	void UploadScreen();
	void ShowOnScreen(UTexture* Texture);
	void UpdateLight(float DeltaTime);

	UFUNCTION()
	void HandleEndReached();
	UFUNCTION()
	void HandleOpenFailed(FString FailedUrl);

	UPROPERTY(VisibleAnywhere, Category = "TV")
	TObjectPtr<USceneComponent> Root;

	/** A plane over the dark glass, hidden while the set is off. */
	UPROPERTY(VisibleAnywhere, Category = "TV")
	TObjectPtr<UStaticMeshComponent> Screen;

	/** What the screen throws into the room. */
	UPROPERTY(VisibleAnywhere, Category = "TV")
	TObjectPtr<URectLightComponent> ScreenLight;

	UPROPERTY(VisibleAnywhere, Category = "TV")
	TObjectPtr<UMediaSoundComponent> Sound;

	UPROPERTY(Transient)
	TObjectPtr<UMediaPlayer> MediaPlayer;

	UPROPERTY(Transient)
	TObjectPtr<UMediaTexture> MediaTexture;

	UPROPERTY(Transient)
	TObjectPtr<UFileMediaSource> MediaSource;

	/** The snow and the code screen, painted on the CPU (ScreenTexW x ScreenTexH). */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> SnowTexture;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScreenMat;

	TWeakObjectPtr<ATVRemoteActor> Remote;

	FVector2D ScreenSize = FVector2D(165.6f, 90.8f);
	EFinaleTVState State = EFinaleTVState::Off;
	/** Seconds in the current state. */
	float StateTime = 0.f;
	/** Counts down to the next repaint of the snow. */
	float PaintClock = 0.f;
	/** Counts down to the next look at whether the case file has been taken. */
	float PollClock = 0.f;
	/** A wrong code: the screen's boxes go red for this long. */
	float WrongFlash = 0.f;
	/** -FinaleNews=<folder>: the recording as stills (news_0001.jpg on, 24 a second), for a film taken frame by frame (Tools/make_finale_video.py), which a playing file cannot keep step with. */
	void ShowStill();
	FString StillsFolder;
	int32 StillShown = 0;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Still;
	/** -FinaleTV=playing: the recording loops, so a still taken late still has it on the screen. */
	bool bLoopMovie = false;
	/** How bright what is on the screen is now, 0..1: drives the light. */
	float ScreenLevel = 0.f;
	TArray<FColor> Pixels;
	/** The set's own stream: the snow is never the room's (the 09-22 rule). */
	FRandomStream Random;
};

/**
 * The television's remote, lying on the living room's coffee table in plain sight (12-20). A tool,
 * not a puzzle: before the set has come on it is nothing (no prompt); while the set asks for a code,
 * E opens the shared code screen (ADetectiveCharacter::BeginCodeEntry) and the digits go to the set.
 *
 * Frame: origin on the middle of its underside, lying flat, its top end (the infra-red window) at
 * local +Y. The room builds its mesh under GetBody().
 */
UCLASS()
class ATVRemoteActor : public AActor, public IInteractableInterface, public ICodeEntryInterface
{
	GENERATED_BODY()

public:
	ATVRemoteActor();

	USceneComponent* GetBody() const { return Body; }
	void SetTelevision(AFinaleTVActor* InTV) { TV = InTV; }

	// IInteractableInterface
	virtual void Interact(AActor* Interactor) override;
	virtual FText GetInteractPrompt(const AActor* Interactor) const override;

	// ICodeEntryInterface
	virtual TArray<int32> GetCodeDigits() const override { return Digits; }
	virtual void SetCodeDigits(const TArray<int32>& InDigits) override;
	virtual bool SubmitCode(const TArray<int32>& InDigits, ADetectiveCharacter* By) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Remote")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Remote")
	TObjectPtr<USceneComponent> Body;

	/** What the interaction trace finds: a hand's breadth round it, Visibility only (the 11-06 key rule). */
	UPROPERTY(VisibleAnywhere, Category = "Remote")
	TObjectPtr<UBoxComponent> HitVolume;

	TWeakObjectPtr<AFinaleTVActor> TV;
	TArray<int32> Digits = { 0, 0, 0, 0 };
};
