#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HouseSoundActor.generated.h"

class ACharacter;
class AStormWindowActor;
class UAudioComponent;
class USoundBase;

/**
 * The house's ordinary sounds (Tools/make_house_sounds.py): the rain and the wind as they are heard
 * from inside, thunder after the lightning, his footsteps; and Play, which everything he handles
 * (doors, drawers, locks, the lantern) calls for its own. The horror moments' sounds are
 * AHorrorDirectorActor's. One of it, spawned by the game mode.
 */
UCLASS()
class AHouseSoundActor : public AActor
{
	GENERATED_BODY()

public:
	AHouseSoundActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/**
	 * Plays Name at a place in the world: /Game/Sounds/<Name>, or one of <Name>_1, _2... at random
	 * (never the same twice running), a little higher or lower each time. Does nothing before the
	 * house is up.
	 */
	static void Play(const UObject* Context, const TCHAR* Name, const FVector& At, float Volume = 1.f, float Falloff = 1200.f);
	/** The same, in his own hands: not placed anywhere. */
	static void PlayHeld(const UObject* Context, const TCHAR* Name, float Volume = 1.f);
	/** One foot of somebody running, at a place in the world, on the kind of floor Walker stands on. */
	static void PlayRunning(const ACharacter& Walker, const FVector& At, float Volume);

private:
	/** The variants of one sound, loaded when the house is, so that the first of each is not late. */
	struct FVariants
	{
		TArray<USoundBase*> Waves;
		int32 Last = INDEX_NONE;
	};
	TMap<FName, FVariants> Sounds;
	/** Keeps them. */
	UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> Loaded;

	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Rain;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Wind;

	static AHouseSoundActor* Find(const UObject* Context);
	USoundBase* Pick(const TCHAR* Name);
	UAudioComponent* StartLoop(const TCHAR* Name);
	void TickStorm(float DeltaTime);
	void TickThunder(float DeltaTime);
	void TickSteps(float DeltaTime);
	/** "step_wood", "step_stone" or "step_carpet": what is under his feet. */
	const TCHAR* FloorUnder(const ACharacter& Walker);

	/** The window the storm belongs to, and where all of them are. */
	TWeakObjectPtr<AStormWindowActor> Storm;
	TArray<FVector> Windows;
	/** Everything flat and woven that lies on a floor, in world space. */
	TArray<FBox> Rugs;
	bool bFoundHouse = false;
	void FindHouse();

	/** How the storm is heard where he stands, eased: 0..1, and the frequency it is cut off over. */
	float StormLevel = 0.f;
	float StormCutoff = 1200.f;

	int32 HeardStrike = 0;
	/** Thunder on its way: seconds left, and what it is. */
	struct FThunder
	{
		float In;
		bool bNear;
		float Volume;
	};
	TArray<FThunder> Coming;

	/** Centimetres walked since the last step. */
	float Walked = 0.f;
	bool bWasMoving = false;
};
