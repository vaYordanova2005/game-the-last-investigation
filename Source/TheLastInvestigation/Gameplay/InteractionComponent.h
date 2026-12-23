#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractionComponent.generated.h"

class IInteractableInterface;

/**
 * Finds what E would act on, each tick: exactly what the middle of the screen is on, or else the usable
 * thing he can see nearest to it. How near the middle it has to be depends on how close he stands: at
 * arm's length anything in front of him will do, across a room he has to look at it.
 */
UCLASS(ClassGroup = (Gameplay), meta = (BlueprintSpawnableComponent))
class UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInteractionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Interacts with the currently focused target, if any. */
	void InteractWithFocusedTarget();

	/** Empty text if nothing is focused. */
	FText GetCurrentPromptText() const;

	UPROPERTY(EditAnywhere, Category = "Interaction")
	float TraceDistance = 320.f;

	/**
	 * How far off the middle of the view (degrees) a thing may be: AngleNear from NearDistance in,
	 * narrowing to AngleFar at the end of the reach. A table he stands at is in the lower part of the
	 * screen, and the middle is on the wall behind it.
	 */
	UPROPERTY(EditAnywhere, Category = "Interaction")
	float AngleNear = 30.f;

	UPROPERTY(EditAnywhere, Category = "Interaction")
	float AngleFar = 5.f;

	UPROPERTY(EditAnywhere, Category = "Interaction")
	float NearDistance = 130.f;

	/** The same up close for big things (doors, cupboard fronts), which are easy to look at. */
	UPROPERTY(EditAnywhere, Category = "Interaction")
	float AngleNearBig = 10.f;

	/** What E is on now, or null. */
	AActor* GetFocused() const { return FocusedActor.Get(); }

private:
	AActor* FindTarget(const FVector& Eye, const FVector& Look, const AActor* Current) const;

	/** True if E would do something with it: it says so, and it is not lying in a drawer that is shut. */
	bool IsUsable(const AActor* Actor) const;

	/** Everything in the house that E works on, gathered again every second. */
	TArray<TWeakObjectPtr<AActor>> Usables;
	float ScanClock = 0.f;

	TWeakObjectPtr<AActor> FocusedActor;
};
