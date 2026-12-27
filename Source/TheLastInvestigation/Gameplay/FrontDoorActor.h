#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "FrontDoorActor.generated.h"

class UBoxComponent;

/**
 * One face of the house's front door, while the house is explored (ExploreMode): E takes him through to the
 * other, over black. The passage between the hall's door and the one in the porch is not built. Only a box to
 * aim at; the door itself is a model in the wall.
 */
UCLASS()
class AFrontDoorActor : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	AFrontDoorActor();

	/** At the middle of the door's face, HalfSize its box. To is where he then stands (the pawn's origin) and Yaw the way he looks. */
	static AFrontDoorActor* SpawnAt(AActor* Owner, const FVector& At, const FVector& HalfSize, const FVector& To, float Yaw, const FText& Prompt);

	virtual void Interact(AActor* Interactor) override;
	virtual FText GetInteractPrompt(const AActor* Interactor) const override;

private:
	void Arrive();

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<UBoxComponent> HitVolume;

	FVector Destination = FVector::ZeroVector;
	float DestinationYaw = 0.f;
	FText Words;
	bool bGoing = false;
};
