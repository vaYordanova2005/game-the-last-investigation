#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MansionExteriorActor.generated.h"

class AStormForestActor;
class USceneComponent;
class FRoomBuilder;
class UStaticMeshComponent;
class UMaterialInterface;
class UPrimitiveComponent;
class UMaterialInstanceDynamic;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class AStormWindowActor;

/**
 * The house from outside: a Victorian mansion of soot-dark brick with weathered stone dressings,
 * steep slate roofs with carved bargeboards on every gable, a round turret on the north-east
 * corner, tall chimneys, ivy on the corners, and on the east front a porch over a new black double
 * door that somebody has boarded up from outside.
 *
 * In the game itself seen only from a camera (the user's call, 2026-11-19): nothing out here collides, but
 * for when the house is explored (ExploreMode), and then with the pawn only. It is built round the rooms as
 * they stand, never into them:
 *
 *   West block   the stair hall, the living room and the kitchen with the library and the music
 *                room over them: X WestFace..BlockEastFace, Y NorthFace..SouthFace. Eaves at
 *                BlockEavesZ, a ridge north-south and a big gable at each end.
 *   East wing    the upstairs corridor and its rooms (Room01, the girl's room, the bathroom, the
 *                study): X BlockEastFace..EastFace, Y NorthFace..WingSouthFace. The rooms are on
 *                the first floor; under them a ground floor of shuttered windows, and through it,
 *                on the line of the corridor, the entrance passage from the front door to the hall
 *                (never entered: the door is shut). Two ranges of roof side by side, gables north
 *                and south, a cross gable over the entrance.
 *   Turret       round the north-east corner, three storeys and a conical roof.
 *
 * Every wall is one generated sheet a hand (Skin) proud of the rooms' outer faces, cut round
 * every storm window where it really is (read off the AStormWindowActors, so the two cannot
 * drift) and round the blind windows this actor adds. Everything generated has its UVs in
 * centimetres in world space, so the brick courses run on across every cut and every piece.
 *
 * Lighting: the exterior meshes are on lighting channels 0 and 1. A faint moonlight on channel 1
 * only, with no indirect, no fog and no translucency, lights the house from outside and nothing
 * indoors. The storm's own lights (channel 0) light it as they always did.
 *
 * Spawned and configured by AStormForestActor once it has worked out where the ground is.
 */
UCLASS()
class AMansionExteriorActor : public AActor
{
	GENERATED_BODY()

public:
	AMansionExteriorActor();

	/** Must be called before FinishSpawning. */
	void Configure(const AStormForestActor* InForest);

	// The house's outer wall faces, in the room frame (X east, Y south). Every room's walls are 20
	// thick about their centre lines, and these are the outsides of the outermost ones.
	static constexpr float EastFace = 410.f;
	static constexpr float NorthFace = -720.f;
	static constexpr float SouthFace = 1880.f;
	static constexpr float WestFace = -2290.f;
	static constexpr float WingSouthFace = 1085.f;
	static constexpr float BlockEastFace = -1250.f;

	/** How far the outside's brick stands proud of the rooms' outer faces. */
	static constexpr float Skin = 4.f;

	static constexpr float BlockEavesZ = 560.f;
	static constexpr float WingEavesZ = 440.f;
	static constexpr float TurretEavesZ = 800.f;
	/** The ground floor under the east wing, level with the stair hall's. */
	static constexpr float GroundFloorZ = -340.f;

	// The front door (Tools/make_exterior.py: DOOR_UNIT_W, DOOR_UNIT_H, WALL_T). It stands in the
	// east front on the corridor's line, and the same model stands in the stair hall's east wall.
	static constexpr float DoorUnitWidth = 176.f;
	static constexpr float DoorUnitHeight = 262.f;
	static constexpr float FrontDoorY = 440.f;

	/** The front door model's slots, for anybody placing it (the stair hall does). */
	static void DressFrontDoor(UStaticMeshComponent* Door, AActor* Owner);
	/** The same door standing open inwards, while the house is explored: its frame and its two leaves. At is where the shut one would stand. */
	static void BuildOpenFrontDoor(FRoomBuilder& Build, AActor* Owner, const FVector& At);

	/** Whether a point is inside the house's walls (the two blocks and the turret), in plan. */
	static bool IsInHouse(float X, float Y, float Margin = 0.f);

	/** Where he stands just inside the front door, the stairs before him: the pawn's origin, and the way he looks. */
	static void GetInsideFrontDoor(FVector& Spot, FRotator& Look);

	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

private:
	void BuildExterior();
	/** What he walks on outside (ExploreMode), and the invisible edge of it. */
	void BuildWalkedGround(UMaterialInterface* Lawn, UMaterialInterface* Gravel, UMaterialInterface* Stone);
	/** Unseen, and in nobody's way but his. */
	static void WalkOnly(UPrimitiveComponent* Part);
	/** From the box round the house, in plan. */
	static float FromHouse(const FVector2D& At);

	UPROPERTY(VisibleAnywhere, Category = "Exterior")
	TObjectPtr<USceneComponent> ExteriorRoot;

	UPROPERTY(VisibleAnywhere, Category = "Exterior")
	TObjectPtr<UDirectionalLightComponent> Moonlight;

	/** The night sky's own faint light from overhead, for the sides the moon does not reach. */
	UPROPERTY(VisibleAnywhere, Category = "Exterior")
	TObjectPtr<UDirectionalLightComponent> SkyFill;

	/**
	 * Rain for a camera outside. The windows' own rain is a band in front of each window, made for
	 * looking out through it; from outside it rained only in strips by the glass. This is rain the
	 * way the eye sees it at night: no drop is a solid thing, every one is a faint smear of light
	 * (M_RoomRain, translucent and unlit). Near the eye, single soft streaks on cards that always
	 * face it, slanted on the wind; further out, curtains of streaks panning down, standing still
	 * in the world on a grid round the eye; where a drop lands, a short soft splash. Only while the
	 * eye is outside, and never inside the walls or under the porch roof.
	 */
	void BuildRain();
	void TickRain(float DeltaTime, const FVector& Eye);

	/** Where a falling drop stops: the roof over it, the porch roof, or the ground. */
	float RainFloor(float X, float Y) const;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> RainDrops;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> RainCurtains;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> RainSplashes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> RainMaterials;
	TArray<TWeakObjectPtr<AStormWindowActor>> StormWindows;

	TArray<FVector> RainPositions;
	TArray<float> RainSpeeds;
	TArray<float> RainLengths;
	TArray<float> RainFloors;
	TArray<FTransform> RainTransforms;
	TArray<FTransform> CurtainTransforms;
	TArray<FVector> SplashPositions;
	TArray<float> SplashAges;
	TArray<FTransform> SplashTransforms;
	int32 NextSplash = 0;
	FRandomStream RainRandom = FRandomStream(19501104);
	float RainTime = 0.f;
	bool bRainPrimed = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> Materials;

	UPROPERTY(Transient)
	TObjectPtr<const AStormForestActor> Forest;
};
