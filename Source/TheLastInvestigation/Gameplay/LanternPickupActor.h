#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "LanternPickupActor.generated.h"

class UBoxComponent;

/**
 * The lantern where the detective comes to: on the floor beside him, burning. It is the detective's
 * own lantern, set down (ADetectiveCharacter::PutLanternDown); this actor is only what the
 * interaction trace finds round it, since the trace ignores the detective himself. E picks it up.
 */
UCLASS()
class ALanternPickupActor : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	ALanternPickupActor();

	virtual void Interact(AActor* Interactor) override;
	virtual FText GetInteractPrompt(const AActor* Interactor) const override;

private:
	/** A box round the lantern standing on the floor, invisible, blocking only Visibility. */
	UPROPERTY(VisibleAnywhere, Category = "Lantern")
	TObjectPtr<UBoxComponent> HitVolume;
};
