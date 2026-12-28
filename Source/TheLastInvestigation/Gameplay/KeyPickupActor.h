#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "ExaminableInterface.h"
#include "KeyPickupActor.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UBoxComponent;

/** The keys of the puzzle chain (12-09): ADetectiveCharacter::HasKey. He carries them in the inventory. */
namespace HouseKeys
{
	/** Room01's door, on the window sill. */
	inline const FName Room(TEXT("RoomKey"));
	/** The small brass key with a note on its bow, under the letter on the library desk: Lily's music box. */
	inline const FName MusicBox(TEXT("MusicBoxKey"));
	/** In the music box: the cellar door under the stairs. */
	inline const FName Cellar(TEXT("CellarKey"));
	/** Not a key: the print he developed in the darkroom (DarkroomPrint::Code in its corner), once it is done. */
	inline const FName DevelopedPrint(TEXT("DevelopedPrint"));
	/** Not a key: the case file from the study safe. Looking at it (it goes back on the shelf) turns the living room's television on (AFinaleTVActor). */
	inline const FName CaseFile(TEXT("CaseFile"));
}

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
	/** Not while the house is explored: there is nothing to open with it, and it is looked at like the rest. */
	virtual bool IsTakeable() const override;
	virtual void OnTaken(ADetectiveCharacter* Detective) override;
	virtual FText GetItemName() const override;
	virtual FText GetItemLine() const override;
	virtual FName GetItemKey() const override { return KeyId; }

	/** Which key this is (ADetectiveCharacter::HasKey). Set before BeginPlay. */
	UPROPERTY(EditAnywhere, Category = "Key")
	FName KeyId = TEXT("RoomKey");

	/**
	 * Another key than the bedroom's: its mesh (origin on its underside, lying flat), uniform scale,
	 * and the metal's tint and roughness. Set before BeginPlay; a null mesh keeps bedroom_key.
	 */
	void SetLook(UStaticMesh* Mesh, float Scale, const FLinearColor& Metal, float Roughness);

	/**
	 * Spawns one lying at World (its underside), owned by Owner: KeyId, the prop MeshName
	 * (/Game/Meshes, null for bedroom_key) at Scale, in Metal at Roughness.
	 */
	static AKeyPickupActor* SpawnKey(AActor* Owner, FName KeyId, const FTransform& World, const TCHAR* MeshName,
		float Scale, const FLinearColor& Metal, float Roughness);

private:
	/** What the interaction trace finds: a hand's breadth round the key, invisible, blocking only Visibility. */
	UPROPERTY(VisibleAnywhere, Category = "Key")
	TObjectPtr<UBoxComponent> HitVolume;

	/** Tools/make_bedroom.py's bedroom_key, or a small box if the art pipeline has not been run. */
	UPROPERTY(VisibleAnywhere, Category = "Key")
	TObjectPtr<UStaticMeshComponent> KeyMesh;

	FLinearColor MetalTint = FLinearColor(0.30f, 0.21f, 0.08f);
	float MetalRoughness = 0.35f;
};
