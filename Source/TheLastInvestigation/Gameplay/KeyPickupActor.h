#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "ExaminableInterface.h"
#include "KeyPickupActor.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

/**
 * A key lying somewhere: the room key on the window sill (KeyId RoomKey, which unlocks the door),
 * or a small one in a drawer. E lifts it up to look at (ADetectiveCharacter::BeginExamine); E again
 * keeps it, and the detective holds KeyId from then on.
 *
 * The actor's origin is the middle of the key's underside: it is placed on the surface it lies on.
 */
UCLASS()
class AKeyPickupActor : public AActor, public IInteractableInterface, public IExaminableInterface
{
	GENERATED_BODY()

public:
	AKeyPickupActor();

	virtual void BeginPlay() override;
	virtual void Interact(AActor* Interactor) override;
	virtual FText GetInteractPrompt(const AActor* Interactor) const override;
	virtual bool IsTakeable() const override { return true; }
	virtual void OnTaken(ADetectiveCharacter* Detective) override;

	/** Which key this is (ADetectiveCharacter::HasKey). Set before BeginPlay. */
	UPROPERTY(EditAnywhere, Category = "Key")
	FName KeyId = TEXT("RoomKey");

private:
	/** What the interaction trace finds: a hand's breadth round the key, invisible, blocking only Visibility. */
	UPROPERTY(VisibleAnywhere, Category = "Key")
	TObjectPtr<UBoxComponent> HitVolume;

	/** Tools/make_bedroom.py's bedroom_key, or a small box if the art pipeline has not been run. */
	UPROPERTY(VisibleAnywhere, Category = "Key")
	TObjectPtr<UStaticMeshComponent> KeyMesh;
};
