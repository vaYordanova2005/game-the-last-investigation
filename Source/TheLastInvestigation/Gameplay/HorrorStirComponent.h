#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HorrorStirComponent.generated.h"

/** One small thing in a room that moves once, by itself, when he is not looking (or only sounds). */
struct FHorrorStir
{
	/** For the log. */
	FString Name;
	/** The room, in the owner's frame: he has to have been in it for Dwell seconds. */
	FBox Room = FBox(ForceInit);
	float Dwell = 6.f;
	/** Where it is, in the owner's frame: what he must not be looking at, and where the sound is. */
	FVector Point = FVector::ZeroVector;
	/** He is at least this far from it. */
	float MinDistance = 150.f;
	/** Only once he has looked at it as it was: for a change that is nothing if he never saw it before. */
	bool bAfterSeen = false;
	/** In front of his eyes instead of behind his back: he has to see it move. */
	bool bInView = false;
	/** A sound alone: it does not matter where he looks. */
	bool bAnywhere = false;
	FString Sound;
	float Volume = 0.8f;
	/** How long it moves. */
	float Seconds = 1.f;
	/** Called as it is about to start, with his feet in the owner's frame; false if it cannot now. */
	TFunction<bool(const FVector& Feet)> Prepare;
	/** Called every frame of it, 0..1 of the way through its time. */
	TFunction<void(float A)> Move;
};

/**
 * The house's quiet horror moments, 8 to 12 (AHorrorDirectorActor): the duck, the kitchen chair, the
 * cello, the bottle, the washer's door. The room that owns the thing describes it here; the director
 * decides when, and sets it off once.
 */
UCLASS()
class UHorrorStirComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHorrorStirComponent();

	static UHorrorStirComponent* Add(AActor* Owner, FHorrorStir&& Stir);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	const FHorrorStir& Get() const { return Stir; }
	bool Start(const FVector& Feet);
	bool IsDone() const { return bStarted; }

	/** The director's: seconds he has been in the room, whether he has seen it, and for how long just now. */
	float InRoom = 0.f;
	float LookedAt = 0.f;
	bool bSeen = false;

private:
	FHorrorStir Stir;
	float Time = 0.f;
	bool bStarted = false;
};
