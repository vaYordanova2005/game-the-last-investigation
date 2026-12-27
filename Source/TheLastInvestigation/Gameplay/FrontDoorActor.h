#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontDoorActor.generated.h"

class UMaterialInstanceDynamic;
class USpotLightComponent;

/**
 * The house's front door while the house is explored (ExploreMode), one of its two ends: the hall's, and the
 * porch's. Both stand open. The passage between them is not built: what is seen through each is a picture of
 * the other side, laid by the direction it is looked at from (M_RoomDoorView), and walking in over the sill
 * takes him to the same step of the other door, over a blink of black.
 */
UCLASS()
class AFrontDoorActor : public AActor
{
	GENERATED_BODY()

public:
	AFrontDoorActor();

	/** The way out, in the hall's east wall, and the way in, in the porch. DoorAt is the middle of the wall at the floor. */
	static void SpawnBoth(AActor* Owner, const FVector& HallDoorAt, const FVector& PorchDoorAt);

	virtual void Tick(float DeltaTime) override;

private:
	void Build(bool bFromHall, const FVector& Through);
	void Arrive();
	void Leave();

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> View;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Rain;

	/** The moon in at the open door, along the hall's floor. */
	UPROPERTY()
	TObjectPtr<USpotLightComponent> Moon;

	/** From this door to the other. */
	FVector Shift = FVector::ZeroVector;
	/** Which way out of the room he is in the door leads, along X. */
	float Way = 1.f;
	bool bGoing = false;
};
