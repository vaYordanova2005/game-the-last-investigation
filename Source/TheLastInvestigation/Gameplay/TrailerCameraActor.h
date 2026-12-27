#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrailerCameraActor.generated.h"

class ADetectiveCharacter;
class AHorrorDirectorActor;
class AStormWindowActor;
class UStaticMeshComponent;

/**
 * Films the house for the trailer (Tools/trailer_shots.txt, Tools/make_trailer_film.py), one shot after another,
 * frame by frame: the detective is carried along each shot's way as if he walked it, with the lantern in his
 * hand or without it, and things are set off at their moments. Only with
 *
 *   -TrailerShots=<file>   what to film; the frames go to Saved/Trailer/<shot>/f####.jpg, then it quits.
 *                          Run with -usefixedtimestep -fps=24 -NoWake -nosound.
 *   -TrailerOnly=<a,b>     only these of them.
 *   -TrailerDraft          only every fourth frame.
 *
 * A line of the file, its parts between bars:
 *   name | seconds | lantern | fov | x y z yaw pitch | x y z yaw pitch | shake | events
 * The two places are the eye's, in the world. Lantern: 0 none, 1 burning, 2 gone out, 3 dying through the
 * shot. Shake: 1 a man walking slowly, 0 none. Events: "seconds:what:number:number...", before 0 while the
 * shot settles; Do() has them all.
 */
UCLASS()
class ATrailerCameraActor : public AActor
{
	GENERATED_BODY()

public:
	ATrailerCameraActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	static bool IsAsked();

private:
	struct FEvent
	{
		float At = 0.f;
		FString What;
		TArray<float> Args;
		bool bDone = false;
	};
	struct FShot
	{
		FString Name;
		float Seconds = 1.f;
		int32 Lantern = 1;
		float Fov = 90.f;
		FVector From = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
		FRotator LookFrom = FRotator::ZeroRotator;
		FRotator LookTo = FRotator::ZeroRotator;
		float Shake = 1.f;
		TArray<FEvent> Events;
	};

	bool ReadShots(const FString& File);
	void Begin(const FShot& Shot);
	/** Puts the eye where it is at Time of the shot. */
	void Pose(const FShot& Shot, float Time, float DeltaTime);
	void Do(const FEvent& Event);
	/** What falls and what walks. */
	void Move(float DeltaTime);

	TArray<FShot> Shots;
	int32 Now = INDEX_NONE;
	/** Frames of this shot so far: below zero while it settles. */
	int32 Frame = 0;
	bool bDraft = false;
	FVector LastSpot = FVector::ZeroVector;

	UPROPERTY(Transient) TObjectPtr<ADetectiveCharacter> Detective;
	UPROPERTY(Transient) TObjectPtr<AHorrorDirectorActor> Horror;
	UPROPERTY(Transient) TObjectPtr<AStormWindowActor> Storm;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Picture;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Passer;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Figure;
	FTransform PictureFrom;
	float PictureTime = -1.f;
	float PictureFloor = 0.f;
	float PasserTime = -1.f;
	FVector PasserFrom = FVector::ZeroVector;
};
