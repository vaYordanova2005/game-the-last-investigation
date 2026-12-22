#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorrorDirectorActor.generated.h"

class ADetectiveCharacter;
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
};

/**
 * The house's horror moments, each of them once (the decision log, 2026-12-22, has the whole plan).
 *
 *  1. The woman. The first time he is out in the corridor she stands down it, a
 *     black shape against the stained glass: no light reaches her, and she is gone before he can come near.
 *  2. The girl. The first time he is in Lily's room a music box plays, from the box that is locked.
 *     When his back is to the corner she is in it, facing the wall; if he never turns it, the lantern
 *     goes out for a breath and she is there. The melody plays until the moment he sees her. Two seconds later, or when he looks away or comes near, she is gone.
 *
 * 13. The face. The first time he closes the notebook after that, Lily's face, gone black, fills the
 *     screen for a second.
 *
 * Not there in the finale's restored house. -HorrorShot=<woman|girl> holds one of them in place for a
 * -RoomShot; -HorrorShot=face plays the third by itself (the notebook opened and shut) and leaves it up;
 * -HorrorShot=notebook starts with the other two over, for trying the third by hand.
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
	/** The girl's moment is over: the notebook may show her face from here on. */
	bool IsGirlGone() const { return Girl.Phase == EPhase::Done; }

	/** One of the two figures under Parent, dressed. Every slot in Silhouette if it is given. */
	static UStaticMeshComponent* BuildFigure(FRoomBuilder& Build, bool bGirl, const FVector& Location, float Yaw,
		UMaterialInterface* Silhouette = nullptr);

private:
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

	/** Loaded before it is needed: it has to start on the frame the face does. */
	UPROPERTY(Transient) TObjectPtr<USoundBase> FaceSound;
	bool bNotebookWasOpen = false;
	bool bFaceShown = false;
	bool bFaceForShot = false;
};
