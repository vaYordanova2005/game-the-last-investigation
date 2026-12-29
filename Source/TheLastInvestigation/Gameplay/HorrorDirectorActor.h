#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorrorDirectorActor.generated.h"

class ACellarActor;
class ADarkroomActor;
class ADetectiveCharacter;
class AHallDoorActor;
class ALibraryActor;
class AStormWindowActor;
class AStudyActor;
class UHorrorStirComponent;
class FRoomBuilder;
class UAudioComponent;
class UPointLightComponent;
class USoundBase;
class USceneComponent;
class UStaticMeshComponent;

/** Where the moments happen, in the frame of the upstairs (the corridor hands it over). */
struct FHorrorSetup
{
	/** The corridor's floor plan. */
	FBox2D Corridor = FBox2D(ForceInit);
	/** Lily's room's floor plan. */
	FBox2D Nursery = FBox2D(ForceInit);
	/** The middle of the shut music box on her bookcase: where the melody comes from. */
	FVector MusicBox = FVector::ZeroVector;
	/** The middle of the study's door in the corridor's north wall, and the corridor's ceiling. */
	float StudyDoorX = 0.f;
	float CorridorHeight = 305.f;
	/** The storm that owns the lightning. */
	TWeakObjectPtr<AStormWindowActor> Storm;
};

/**
 * The house's horror moments, each of them once (the decision log, 2026-12-22, has the whole plan).
 *
 *  1. The woman. The first time he is out in the corridor she stands down it, a
 *     black shape against the stained glass: no light reaches her, and she is gone before he can come near.
 *  2. The girl. The first time he is in Lily's room a music box plays, from the box that is locked.
 *     When his back is to the corner she is in it, facing the wall; if he never turns it, the lantern
 *     goes out for a breath and she is there. The melody plays until the moment he sees her. Two
 *     seconds later, or when he looks away or comes near, she is gone.
 *  3. The library. The first time he comes up to its arch a book comes off the west shelves in there by
 *     itself, and when he has gone in and looks that way the ladder rolls down the room.
 *  4. The cellar. The first time he goes down, the door at the head of the stair slams and the
 *     lantern goes out, and stays out until he lights it.
 *  5. The darkroom. He has hung the print: the woman is right behind him. If he does not turn round,
 *     the lights go out for a breath and she is in front of him. She screams as he sees her, and goes
 *     with the lights.
 *  6. The study. He has put the case file back: a club chair drags itself round to face him, and when
 *     he looks at the door something black goes past it in the corridor, towards the stairs.
 *  7. The hanged one. Out in the corridor with the case file read, looking to the stairs: a strike, and for as long as
 *     it lasts somebody hangs in the archway. Dark, and a rope creaks; there is nothing there.
 *
 *  8-12. The quiet ones (UHorrorStirComponent, described by the rooms they are in): the duck turns to
 *     him, a kitchen chair pulls out, the cello sounds a note, a bottle rolls to his feet, the washer's
 *     door slams.
 *
 * 14. The steps. Up from the cellar after the darkroom, walking: somebody comes running up behind him, hard,
 *     and stops right at his back. If he turns round they stop there and then.
 * 15. The laughs. A child, twice in the whole game: far off upstairs, when he is down in the hall with the
 *     cellar's key; and right behind him down there again, after the hanged one. Nobody is ever there.
 *
 * 13. The face. The first time he closes the inventory after that, Lily's face, gone black, fills the
 *     screen for a second.
 *
 * Not there in the finale's restored house. -HorrorShot=<woman|girl> holds one of them in place for a
 * -RoomShot; -HorrorShot=face plays the third by itself (the inventory opened and shut) and leaves it up;
 * -HorrorShot=<passing|hanged> holds the sixth's or the seventh's shape in place;
 * -HorrorShot=<library|cellar|study> sets the third, fourth or sixth off by itself (started there with -StartX/Y/Z),
 * -HorrorShot=darkroom (with -DarkroomPrint=done) keeps the fifth's figure once she is there;
 * -HorrorShot=leave (started by the study's safe) has the case file looked at and walks him out to the stairs by
 * himself, for the sixth and the seventh as a player meets them (-HorrorLeaveAfter, -HorrorLeavePitch);
 * -HorrorShot=quiet sets off the quiet one of the room he starts in, wherever he looks;
 * -HorrorShot=turn (the same start) turns him round by itself once she is behind him;
 * -HorrorShot=<laugh|steps|giggle> sets off the first laugh, the steps (he walks by himself) or the second;
 * -HorrorShot=inventory starts with the other two over, for trying the third by hand.
 */
UCLASS()
class AHorrorDirectorActor : public AActor
{
	GENERATED_BODY()

public:
	AHorrorDirectorActor();

	/** Must be called before BeginPlay, i.e. on a deferred spawn. */
	void Configure(const FHorrorSetup& InSetup) { Setup = InSetup; }

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** The woman's moment is over: the shapes the lightning shows down there may be seen again. */
	bool IsWomanGone() const { return Woman.Phase == EPhase::Done; }
	/** The girl's moment is over: the inventory may show her face from here on. */
	bool IsGirlGone() const { return Girl.Phase == EPhase::Done; }
	/** The hanged one is next or up: the lightning shows nothing else down there. */
	bool IsHangingDue() const { return bHangingDue && Hanged.Phase != EPhase::Done; }

	/**
	 * For the trailer's camera (ATrailerCameraActor): from here on nothing happens by itself, and only What is
	 * there: "woman", "girl", "passing", "hanged", or none of them. Gives its figure.
	 */
	UStaticMeshComponent* Stage(const FString& What);

	/** One of the two figures under Parent, dressed. Every slot in Silhouette if it is given. */
	static UStaticMeshComponent* BuildFigure(FRoomBuilder& Build, bool bGirl, const FVector& Location, float Yaw,
		UMaterialInterface* Silhouette = nullptr);

private:
	static UStaticMeshComponent* BuildFigure(FRoomBuilder& Build, const TCHAR* Model, bool bGirl, const FVector& Location, float Yaw,
		UMaterialInterface* Silhouette);

	enum class EPhase : uint8 { Waiting, Playing, Standing, Seen, Done };

	struct FMoment
	{
		EPhase Phase = EPhase::Waiting;
		/** Seconds in this phase. */
		float Time = 0.f;
		/** Seconds he has been looking straight at her, unbroken. */
		float LookedAt = 0.f;
		void Enter(EPhase Next) { Phase = Next; Time = 0.f; LookedAt = 0.f; }
	};

	void TickWoman(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective);
	void ShowWoman(bool bShow);
	/** True once he has really looked at Face: near the middle of the view, nothing between, long enough. */
	bool HasBeenSeen(FMoment& Moment, float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Face,
		const ADetectiveCharacter* Detective) const;
	void TickGirl(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, ADetectiveCharacter* Detective);

	void TickFace(ADetectiveCharacter* Detective);
	void TickLibrary(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective);
	void TickCellar(const FVector& Feet, ADetectiveCharacter* Detective);
	void TickDarkroom(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, ADetectiveCharacter* Detective);
	void TickStudy(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective);
	void TickHanged(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective);
	void TickQuiet(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective);
	void TickSteps(float DeltaTime, const FVector& Look, const FVector& Feet, ADetectiveCharacter* Detective);
	void TickLaughs(float DeltaTime, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective);
	/** Down in the stair hall, on its floor or the foot of its stairs; not in the cellar under it. */
	bool IsDownInHall(const FVector& Feet) const;
	void BuildStudyShapes(FRoomBuilder& Build);
	UPointLightComponent* ColdLight(const TCHAR* Name, const FVector& Location, float Candelas, float Radius);
	bool IsStudyDoorOpen();
	/** A place on the darkroom's floor for her near him, Turn degrees off where he looks: false if there is none. */
	bool PlaceBehind(const FVector& Eye, const FVector& Look, const FVector& Feet, bool bInFront);
	/** The rooms below, built by others: looked for until they are there. */
	void FindRooms();
	/** -HorrorShot=<library|cellar>: does what he would have done to set it off. */
	void SetOffForShot(ADetectiveCharacter* Detective);
	/** -HorrorShot=leave: he walks out of the study and off to the stairs by himself. */
	void WalkOutForShot(float DeltaTime, const FVector& Feet, ADetectiveCharacter* Detective);
	float LeaveTime = 0.f;
	int32 LeaveStep = 0;

	/** Degrees between where he looks and Point, on the level. */
	static float AngleOff(const FVector& Eye, const FVector& Look, const FVector& Point);
	bool HasLineTo(const FVector& Eye, const FVector& Point) const;
	UAudioComponent* PlayAt(const TCHAR* Sound, const FVector& Location, float Volume, float Inner, float Falloff);

	UPROPERTY(VisibleAnywhere, Category = "Horror")
	TObjectPtr<USceneComponent> HorrorRoot;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WomanMesh;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> WomanBacklight;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> GirlMesh;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Melody;

	FHorrorSetup Setup;
	FMoment Woman;
	FMoment Girl;
	FVector WomanSpot = FVector::ZeroVector;
	FVector GirlSpot = FVector::ZeroVector;
	bool bHeldForShot = false;

	UPROPERTY(Transient) TObjectPtr<ALibraryActor> Library;
	UPROPERTY(Transient) TObjectPtr<ACellarActor> Cellar;
	UPROPERTY(Transient) TObjectPtr<AHallDoorActor> CellarDoor;
	UPROPERTY(Transient) TObjectPtr<ADarkroomActor> Darkroom;
	/** The woman again, in the darkroom. */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> DarkWomanMesh;
	FMoment Books;
	FMoment Slam;
	FMoment Dark;
	/** Seconds he has not turned: she only changes her place behind him while he stands still. */
	float DarkStill = 0.f;
	/** Her scream: once, and not before this many seconds of her standing there. */
	bool bDarkScreamed = false;
	float DarkScreamFrom = 0.f;
	FVector DarkLook = FVector::ForwardVector;
	FVector DarkWomanSpot = FVector::ZeroVector;
	UPROPERTY(Transient) TObjectPtr<AStudyActor> Study;
	UPROPERTY(Transient) TObjectPtr<AHallDoorActor> StudyDoor;
	/** What goes past the study's door, and the cold light on the corridor's wall it is seen against. */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PasserMesh;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> PasserLight;
	/** Everything of the hanged one, hung from the corridor's ceiling in front of the archway. */
	UPROPERTY(Transient) TObjectPtr<USceneComponent> HangedRoot;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> HangedLight;
	UPROPERTY(Transient) TArray<TObjectPtr<UHorrorStirComponent>> Quiet;
	/** Seconds since the last quiet one: never two on top of each other. */
	float SinceQuiet = 1000.f;
	/** Seconds since the last sound any of the moments made: the steps and the laughs keep clear of them. */
	float SinceSound = 0.f;
	FMoment Steps;
	/** The one who runs: which way he was going when it began, and seconds to the next foot. */
	FVector StepsWay = FVector::ForwardVector;
	float StepsNext = 0.f;
	FMoment LaughFar;
	FMoment LaughNear;
	FMoment Chair;
	FMoment Hanged;
	int32 HangedStrike = 0;
	/** The case file has been looked at. */
	bool bHangingDue = false;
	bool bChairTurned = false;
	FString ShotStep;
	bool bShotSetOff = false;

	/** Loaded before it is needed: it has to start on the frame the face does. */
	UPROPERTY(Transient) TObjectPtr<USoundBase> FaceSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> ScreamSound;
	bool bInventoryWasOpen = false;
	bool bFaceShown = false;
	bool bFaceForShot = false;
};
