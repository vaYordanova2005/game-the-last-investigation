#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FinaleManActor.h"
#include "Styling/SlateBrush.h"
#include "FinaleSceneActor.generated.h"

class ADetectiveCharacter;
class ADoorActor;
class AFinaleTVActor;
class AMasterBedroomActor;
class AStormWindowActor;

/**
 * The finale, one cutscene: from the right code on the television to the end the player touches
 * nothing. The right code strikes the old house black (AFinaleTVActor::LeaveForFinale) and Room01 is
 * loaded again as the whole, lit house (RoomRestore, the level's "Finale" option), where the game mode
 * spawns this.
 *
 * The report is watched here, live: a man (AFinaleManActor) on the sofa, seen from behind, and the set.
 * It ends in a strike of lightning, and with it the finished film comes up over the game
 * (Content/Movies/finale.mp4, Tools/make_finale_whole.py -- game; USER-APPROVED): the snow, the stairs, the
 * lantern, the body, the mirror, and the last shot. After its last black, the main menu.
 *
 * The walk the film was partly shot from is still here: the switches below play it in the game instead, and
 * so does a missing film. Nobody knows yet that he is the detective, so no camera in it may see his face.
 * It is a function of one clock (SceneTime, 0 at the strike), so any moment of it can be shown on its own:
 *   -Finale            the finale from the report on, with no puzzles before it.
 *   -FinaleMovie       with -Finale: straight past the report to the film.
 *   -FinaleMovieShots  with -Finale: that, and stills of the film as it is seen in the game, then quits when the menu would come.
 *   -Finale=<seconds>  from that far into the scene; with -RoomShot, a still held there.
 *   -FinaleFilm=<s>    a still every so many seconds into Saved/FinaleFilm/, then quits at the end.
 *   -FinaleDirector    she flies the camera round him while it plays, and says when to film and when to
 *                      cut (TickDirector); what the camera did goes into Saved/FinaleTakes.txt.
 *   -FinaleCheck       logs what he would bump into on his way.
 */
UCLASS()
class AFinaleSceneActor : public AActor
{
	GENERATED_BODY()

public:
	AFinaleSceneActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** The level option (and command-line switch) that loads Room01 as the finale. */
	static const TCHAR* Option() { return TEXT("Finale"); }

private:
	/**
	 * A way walked, and where each foot comes down on it. Distances are along the floor in plan. Q
	 * counts footfalls: at Q = n he is over the nth, which he stands on from n - 0.55 to n + 0.65; the
	 * odd ones are the left foot's.
	 */
	struct FWalk
	{
		TArray<FVector> Points;
		TArray<float> Along;
		TArray<float> Falls;
		TArray<float> Heights;
		float Length() const { return Along.Last(); }
		int32 Last() const { return Falls.Num() - 1; }
		FVector PointAt(float Distance) const;
		/** The way he is going there, as a yaw, taken over half a pace. */
		float YawAt(float Distance) const;
		float DistanceAt(float Q) const;
		float QAt(float Distance) const;
		FVector FallAt(int32 Fall) const;
	};
	/** A stretch of a walk shown without a break: from Q0 to Q1 at an even count of steps, eased at an end he starts or stops at. */
	struct FLeg
	{
		float From = 0.f;
		float To = 0.f;
		float Q0 = 0.f;
		float Q1 = 0.f;
		bool bStarts = false;
		bool bStops = false;
		float QAt(float Time) const;
	};
	struct FFlight
	{
		/** The pitch line's foot, a going in front of the first riser, and the way up. */
		FVector Foot;
		float Dir;
	};
	struct FShot
	{
		float From;
		FVector Eye;
		FVector At;
		float Fov;
	};

	static FWalk MakeWalk(const TArray<FVector>& Corners, const TArray<FFlight>& Flights);
	/** Finds the house once it is up; false until then. */
	bool FindHouse();
	/** Lays out every time and place in the scene, off the rooms' own numbers. */
	void Plan();
	void BuildRope();
	AFinaleManActor::FPose SitAt(float Time) const;
	AFinaleManActor::FPose StandAt(const FVector& At, float Yaw) const;
	AFinaleManActor::FPose WalkAt(const FWalk& Walk, float Q) const;
	/** From one standing pose to another, one foot after the other. */
	static AFinaleManActor::FPose StepAcross(const AFinaleManActor::FPose& From, const AFinaleManActor::FPose& To, float Alpha);
	AFinaleManActor::FPose PoseAt(float Time) const;
	/** The lantern's bail in his hand, by his thigh. */
	static FVector CarriedAt(const AFinaleManActor::FPose& Pose);
	void Show(float Time);
	/** What happens once, when the clock passes it: sounds, the door. */
	void Cues(float From, float To);
	void Fade(float Black) const;
	UFUNCTION() void Finish();

	/** The film, opened while the house is still black so that the strike does not wait for it. */
	void PrepareFilm();
	void StartFilm();
	void TickFilm(float DeltaTime);
	/** Where it is, in seconds; below zero until its first picture is there to be shown, and once it is over. */
	float GetFilmTime() const;
	UFUNCTION() void HandleFilmFailed(FString Url);
	UPROPERTY(Transient) TObjectPtr<class UMediaPlayer> FilmPlayer;
	UPROPERTY(Transient) TObjectPtr<class UMediaTexture> FilmTexture;
	UPROPERTY(Transient) TObjectPtr<class UFileMediaSource> FilmSource;
	UPROPERTY(Transient) TObjectPtr<class UMediaSoundComponent> FilmSound;
	UPROPERTY(Transient) FSlateBrush FilmBrush;
	TSharedPtr<class SOpeningFilm> FilmWidget;
	/** Seconds it has stood still: after a few of them the menu comes anyway. */
	float FilmWaited = 0.f;
	bool bFilmShown = false;
	/** -FinaleMovieShots: the next of its stills. */
	int32 FilmShots = INDEX_NONE;

	void CheckWay() const;
	void StartDirector();
	void TickDirector(float DeltaTime);
	/** One frame of the take being filmed, after the camera is where it is this frame. */
	void KeepSample();
	void Cut();

	UPROPERTY(Transient) TObjectPtr<ADetectiveCharacter> Detective;
	UPROPERTY(Transient) TObjectPtr<AFinaleManActor> Man;
	UPROPERTY(Transient) TObjectPtr<AFinaleTVActor> TV;
	UPROPERTY(Transient) TObjectPtr<AMasterBedroomActor> Bedroom;
	UPROPERTY(Transient) TObjectPtr<ADoorActor> Door;
	UPROPERTY(Transient) TObjectPtr<AStormWindowActor> Storm;

	FWalk ToHook;
	FWalk ToBed;
	TArray<FLeg> Legs;
	FLeg BedLeg;
	TArray<FShot> Shots;
	int32 ShotNow = INDEX_NONE;

	// The scene's clock at each thing he does.
	float DoorTime = 0.f;
	float Reach = 0.f;
	float Take = 0.f;
	float Carried = 0.f;
	float Lower = 0.f;
	float Rest = 0.f;
	float LetGo = 0.f;
	float LookUp = 0.f;
	float Over = 0.f;

	/** The floor under him as he sits. */
	FVector Seat = FVector::ZeroVector;
	FVector HookRest = FVector::ZeroVector;
	FVector BedSpot = FVector::ZeroVector;
	/** The top of the lantern's bail while it hangs, and once it stands on the bed. */
	FVector HangGrip = FVector::ZeroVector;
	FVector BedGrip = FVector::ZeroVector;
	float HangYaw = 0.f;

	enum class EStage : uint8 { Loading, Report, Film, Scene, Done };
	EStage Stage = EStage::Loading;
	float StageTime = 0.f;
	float SceneTime = 0.f;
	bool bReady = false;
	/** -Finale=<seconds> with -RoomShot: the clock stands still. */
	bool bHold = false;
	/** -Finale=<seconds>: no report first. */
	bool bFromTime = false;
	float FromTime = 0.f;
	float FilmEvery = 0.f;
	/** -FinaleClose: the camera on the hand with the lantern, for checking the grip. */
	bool bClose = false;
	/** -FinaleCloseYaw / -FinaleCloseFar: from how far round to his left, in degrees, and how far off. */
	float CloseYaw = 65.f;
	float CloseFar = 75.f;
	float NextFilm = 0.f;

	// -FinaleDirector.
	bool bDirector = false;
	/** Her own camera; otherwise the scene's. */
	bool bFreeCamera = false;
	bool bDirectorPaused = false;
	bool bFilming = false;
	FVector FreeEye = FVector::ZeroVector;
	FVector FreeSpeed = FVector::ZeroVector;
	float FreeFov = 60.f;
	/** A take: a line for every frame, "<R or S> <time> <x y z> <pitch> <yaw> <fov> <camera, -1 hers>". */
	TArray<TArray<FString>> Takes;
	TSharedPtr<class SWidget> DirectorWidget;
};
