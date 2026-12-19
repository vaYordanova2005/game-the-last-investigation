#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "DarkroomActor.h"
#include "DarkroomStationActor.generated.h"

class UBoxComponent;

/**
 * One place in the darkroom where the detective works on a print (the developing puzzle, 12-19):
 * a box of paper, the enlarger, or one of the three trays. It is only a hit volume; what pressing
 * E does and what the prompt says belong to the room (ADarkroomActor::UseStation, StationPrompt),
 * which knows where the sheet is.
 */
UCLASS()
class ADarkroomStationActor : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	ADarkroomStationActor();

	/** A station of Room's at LocalCentre in the room's frame: a box of Extent (half sizes), turned by Yaw. */
	static ADarkroomStationActor* SpawnAt(ADarkroomActor* Room, EDarkroomStation Station, int32 Slot,
		const FVector& LocalCentre, const FVector& Extent, float Yaw);

	virtual void Interact(AActor* Interactor) override;
	virtual FText GetInteractPrompt(const AActor* Interactor) const override;

	/** Once the print is done nothing here is used again: the trace goes through to the print. */
	void SetUsable(bool bUsable);

	/** The visible thing the station is (the tray, the box, the enlarger): lined like a pickup while it can be used. */
	void AddOutlinePart(UPrimitiveComponent* Part) { if (Part) { OutlineParts.Add(Part); } }
	void ShowOutline(bool bShow);

	EDarkroomStation GetStation() const { return Station; }
	int32 GetSlot() const { return Slot; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Darkroom")
	TObjectPtr<UBoxComponent> HitVolume;

	TWeakObjectPtr<ADarkroomActor> Room;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> OutlineParts;
	EDarkroomStation Station = EDarkroomStation::PaperBox;
	/** Which tray (0..2, west to east), for a tray. */
	int32 Slot = 0;
};
