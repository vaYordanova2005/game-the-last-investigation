#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InvestigationRoomActor.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class ADoorActor;
class AKeyPickupActor;
class AStormWindowActor;
class AMasterBedroomActor;
class ACorridorActor;

/**
 * The room's shell and its mood: floor, ceiling, four walls (one broken for the door, one for the
 * window), the volumetric fog, and the post process that fixes the exposure and the colour grade.
 *
 * Everything inside the shell — its white finish, the furniture, what was left in it — lives in
 * AMasterBedroomActor, and everything beyond the glass in AStormWindowActor; this actor spawns both, along with
 * the door and the key, so a level only ever needs this one actor in it.
 */
UCLASS()
class AInvestigationRoomActor : public AActor
{
	GENERATED_BODY()

public:
	AInvestigationRoomActor();

	/**
	 * Where the detective comes round, and which way he is facing when he does.
	 *
	 * He used to wake in the west corner looking down the room at the window. The corner is a
	 * bedroom now and the bed is the largest thing in the house, so waking there means waking
	 * inside it. He wakes under the window instead — on the floor, in the one part of the room
	 * the storm actually lights, which is a better place to open your eyes in any case — turned
	 * so that the locked door is in front of him. The brief is explicit that the door has to be
	 * visible from the first frame: it is the thing he is trying to reach.
	 *
	 * The bed is then behind him and to the left, just out of frame. Waking with your back to it is
	 * worth more than waking looking at it. What is straight ahead of him is the television on the
	 * far wall, with the hook in the ceiling on the same line, and the black mirror by the door to
	 * the right. The bedroom's layout (AMasterBedroomActor) leaves the spot clear.
	 */
	static FVector GetWakeLocation() { return FVector(228.f, -110.f, 100.f); }
	static FRotator GetWakeRotation() { return FRotator(-7.f, 128.f, 0.f); }

	/**
	 * Where the game actually begins (2026-12-05): on the floor a metre and a half behind the
	 * hanged man (AMasterBedroomActor::HookRestPoint, about (95, 65); he faces yaw 25, so his back
	 * is to this spot), facing him, so the first thing the detective sees as his eyes open is the
	 * body over him (ADetectiveCharacter::BeginWakeUp). Standing, he faces the TV wall past the
	 * body. GetWakeLocation/GetWakeRotation stay the frame -RoomShot offsets are measured from.
	 */
	static FVector GetFirstWakeLocation() { return FVector(158.f, -71.f, 100.f); }
	static FRotator GetFirstWakeRotation() { return FRotator(-7.f, 115.f, 0.f); }

	virtual void BeginPlay() override;

private:
	UStaticMeshComponent* AddSlab(const FString& Name, const FVector& Center, const FVector& Size);
	void BuildRoom();
	void ApplySurfaceMaterial();
	void SpawnOccupants();

	/** Every slab built by AddSlab, so they can all be retinted with one dynamic material. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Surfaces;

	/**
	 * The floor slab, kept apart from the rest because it is the one piece of the shell the player
	 * ever actually sees: the boards laid on top of it have gaps between them and gaps where a
	 * board is missing, and what shows in those gaps is this.
	 */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> FloorSlab;

	UPROPERTY(VisibleAnywhere, Category = "Room")
	TObjectPtr<USceneComponent> RoomRoot;

	UPROPERTY(VisibleAnywhere, Category = "Room")
	TObjectPtr<UExponentialHeightFogComponent> FogComponent;

	UPROPERTY(VisibleAnywhere, Category = "Room")
	TObjectPtr<UPostProcessComponent> PostProcess;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CubeMesh;

	// Roughly 8m x 6.5m with a 3m ceiling — a large, hollow old room rather than a cell, but low
	// enough overhead that the ceiling is part of the picture rather than lost in the dark.
	// Visible, not editable: the shell is built in the constructor from these defaults, so an
	// edited value would only move the bedroom away from the walls.
	UPROPERTY(VisibleAnywhere, Category = "Room|Layout")
	float RoomWidth = 800.f;

	UPROPERTY(VisibleAnywhere, Category = "Room|Layout")
	float RoomDepth = 650.f;

	UPROPERTY(VisibleAnywhere, Category = "Room|Layout")
	float RoomHeight = 305.f;

	UPROPERTY(VisibleAnywhere, Category = "Room|Layout")
	float WallThickness = 20.f;

	// Opening sizes, shared with the door, the storm and the bedroom so nothing overlaps a gap.
	//
	// The two openings are on adjacent walls and both have to be in frame at once: the detective
	// wakes in the far corner looking at a window with a locked door to the right of it, and the
	// whole room is laid out around that one view. The window was a tall domestic sash, 196 wide;
	// the master bedroom has it wide (280, six panes across), with wall still left either side of
	// it for the drapes, the lamp and the plant.
	static constexpr float DoorOpeningWidth = 106.f;
	static constexpr float DoorOpeningHeight = 208.f;
	/** How far along the door wall the opening sits, from the room's centre. */
	static constexpr float DoorOpeningCenterX = 205.f;
	/** Widened from 196 for the master bedroom (the user): a broad window on the storm, six panes across. */
	static constexpr float WindowOpeningWidth = 280.f;
	static constexpr int32 WindowPaneColumns = 6;
	static constexpr float WindowSillHeight = 82.f;
	static constexpr float WindowTopHeight = 262.f;

	UPROPERTY(Transient)
	TObjectPtr<ADoorActor> Door;

	UPROPERTY(Transient)
	TObjectPtr<AKeyPickupActor> Key;

	UPROPERTY(Transient)
	TObjectPtr<AStormWindowActor> Storm;

	UPROPERTY(Transient)
	TObjectPtr<AMasterBedroomActor> Bedroom;

	/** The upstairs corridor on the far side of the door. */
	UPROPERTY(Transient)
	TObjectPtr<ACorridorActor> Corridor;
};
